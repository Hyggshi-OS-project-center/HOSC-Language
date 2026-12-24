/*
 * http.get and http.post on libcurl. A request suspends only the calling task;
 * the scheduler drives the transfer while other tasks run.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hvm_api.h"

#ifdef HOSC_HAS_CURL
#include <curl/curl.h>

#define MAX_BODY (16u * 1024u * 1024u)

typedef struct {
    CURLM* multi;
    CURL* easy;
    struct curl_slist* headers;
    char* body;
    size_t length, capacity;
    CURLcode result;
    bool done;
    char error[CURL_ERROR_SIZE];
} Request;

static size_t receive(char* data, size_t size, size_t count, void* context) {
    Request* r = (Request*)context;
    size_t n = size * count;
    if (n > MAX_BODY - r->length) return 0; /* aborts the transfer */
    if (r->length + n + 1 > r->capacity) {
        size_t capacity = (r->length + n + 1) * 2;
        char* body = (char*)realloc(r->body, capacity);
        if (!body) return 0;
        r->body = body;
        r->capacity = capacity;
    }
    memcpy(r->body + r->length, data, n);
    r->length += n;
    return n;
}

static void destroy(void* state) {
    Request* r = (Request*)state;
    if (r->easy) {
        if (r->multi) curl_multi_remove_handle(r->multi, r->easy);
        curl_easy_cleanup(r->easy);
    }
    if (r->multi) curl_multi_cleanup(r->multi);
    curl_slist_free_all(r->headers);
    free(r->body);
    free(r);
}

static bool ready(void* state) {
    Request* r = (Request*)state;
    CURLMsg* message;
    int running = 0, left = 0;
    if (r->done) return true;
    if (curl_multi_perform(r->multi, &running) != CURLM_OK) {
        r->result = CURLE_RECV_ERROR;
        return r->done = true;
    }
    while ((message = curl_multi_info_read(r->multi, &left)) != NULL) {
        if (message->msg == CURLMSG_DONE) {
            r->result = message->data.result;
            r->done = true;
        }
    }
    return r->done;
}

/* Adds key: value to the map that sits on the stack. */
static bool set(HVM* vm, HArrayObject* map, const char* key, HValue value) {
    HStringObject* name;
    HValue name_value;
    bool ok;
    *vm->stack_top++ = value; /* keep it alive while the key is allocated */
    name = hvm_string_new(vm, key, (uint32_t)strlen(key));
    if (name) name_value = hvm_value_object((HObject*)name);
    ok = name && hvm_map_put(vm, map, &name_value, &value);
    --vm->stack_top;
    return ok;
}

static bool finish(HVM* vm, void* state, HValue* out) {
    Request* r = (Request*)state;
    HArrayObject* map;
    HStringObject* body;
    long status = 0;
    bool ok;
    if (r->result != CURLE_OK) {
        char message[256];
        snprintf(message, sizeof(message), "http: %.200s", r->error[0] ? r->error : curl_easy_strerror(r->result));
        hvm_set_error(vm, message);
        return false;
    }
    if (r->length && memchr(r->body, '\0', r->length)) {
        hvm_set_error(vm, "http: binary responses are not supported");
        return false;
    }
    if (vm->stack_top + 3 > vm->stack + HVM_STACK_MAX) {
        hvm_set_error(vm, "stack overflow");
        return false;
    }
    curl_easy_getinfo(r->easy, CURLINFO_RESPONSE_CODE, &status);
    map = hvm_map_new(vm);
    if (!map) { hvm_set_error(vm, "out of memory"); return false; }
    *vm->stack_top++ = hvm_value_object((HObject*)map);
    ok = set(vm, map, "status", hvm_value_int(status));
    body = ok ? hvm_string_new(vm, r->body ? r->body : "", (uint32_t)r->length) : NULL;
    ok = body && set(vm, map, "body", hvm_value_object((HObject*)body));
    --vm->stack_top;
    if (!ok) { hvm_set_error(vm, "out of memory"); return false; }
    *out = hvm_value_object((HObject*)map);
    return true;
}

static const char* text(HValue v) {
    if (v.tag != HVAL_OBJ || !v.as.object || v.as.object->kind != HOBJ_STRING) return NULL;
    return ((HStringObject*)v.as.object)->chars;
}

static bool start(HVM* vm, const char* url, const char* post, const char* type, HValue* out) {
    static bool initialised;
    Request* r;
    if (!initialised) initialised = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    r = (Request*)calloc(1, sizeof(Request));
    if (r) {
        r->multi = curl_multi_init();
        r->easy = curl_easy_init();
    }
    if (!initialised || !r || !r->multi || !r->easy) {
        if (r) destroy(r);
        hvm_set_error(vm, "http: cannot start a request");
        return false;
    }
    curl_easy_setopt(r->easy, CURLOPT_URL, url);
    /* Only web addresses: never file:// or other local protocols. */
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(r->easy, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(r->easy, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(r->easy, CURLOPT_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
    curl_easy_setopt(r->easy, CURLOPT_REDIR_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
#endif
    curl_easy_setopt(r->easy, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(r->easy, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(r->easy, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(r->easy, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(r->easy, CURLOPT_USERAGENT, "HOSC/1.0");
    curl_easy_setopt(r->easy, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(r->easy, CURLOPT_WRITEDATA, r);
    curl_easy_setopt(r->easy, CURLOPT_ERRORBUFFER, r->error);
    if (post) {
        char header[256];
        snprintf(header, sizeof(header), "Content-Type: %s", type);
        r->headers = curl_slist_append(NULL, header);
        curl_easy_setopt(r->easy, CURLOPT_HTTPHEADER, r->headers);
        curl_easy_setopt(r->easy, CURLOPT_COPYPOSTFIELDS, post);
    }
    if (curl_multi_add_handle(r->multi, r->easy) != CURLM_OK) {
        destroy(r);
        hvm_set_error(vm, "http: cannot start a request");
        return false;
    }
    vm->task.pending.ready = ready;
    vm->task.pending.finish = finish;
    vm->task.pending.cancel = destroy;
    vm->task.pending.state = r;
    vm->switch_requested = true;
    *out = hvm_value_nil(); /* replaced by the response when the task resumes */
    return true;
}

bool lib_http_get(HVM* vm, int argc, const HValue* argv, HValue* out) {
    (void)argc;
    if (!text(argv[0])) { hvm_set_error(vm, "http.get: the url must be a string"); return false; }
    return start(vm, text(argv[0]), NULL, NULL, out);
}

bool lib_http_post(HVM* vm, int argc, const HValue* argv, HValue* out) {
    const char* type = text(argv[2]);
    (void)argc;
    if (!text(argv[0]) || !text(argv[1]) || !type || strpbrk(type, "\r\n")) {
        hvm_set_error(vm, "http.post(url, body, content_type): expected three strings");
        return false;
    }
    return start(vm, text(argv[0]), text(argv[1]), type, out);
}

#else /* built without libcurl */

static bool unavailable(HVM* vm) {
    hvm_set_error(vm, "http: this build does not include libcurl");
    return false;
}

bool lib_http_get(HVM* vm, int argc, const HValue* argv, HValue* out) {
    (void)argc; (void)argv; (void)out;
    return unavailable(vm);
}

bool lib_http_post(HVM* vm, int argc, const HValue* argv, HValue* out) {
    (void)argc; (void)argv; (void)out;
    return unavailable(vm);
}

#endif
