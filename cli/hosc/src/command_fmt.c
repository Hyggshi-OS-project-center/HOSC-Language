#include "hosc_cli.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* read_text(const char* path, size_t* out_len) {
    FILE* file;
    long size;
    char* data;
    size_t got;
    if (out_len) *out_len = 0;
    file = fopen(path, "rb");
    if (!file || fseek(file, 0, SEEK_END) != 0) { if (file) fclose(file); return NULL; }
    size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return NULL; }
    data = (char*)malloc((size_t)size + 1);
    if (!data) { fclose(file); return NULL; }
    got = fread(data, 1, (size_t)size, file);
    fclose(file);
    if (got != (size_t)size) { free(data); return NULL; }
    data[got] = '\0';
    if (out_len) *out_len = got;
    return data;
}

static char* format_text(const char* input, size_t len, size_t* out_len) {
    char* output;
    size_t i = 0, used = 0, capacity;
    int indent = 0, in_block_comment = 0, in_raw_string = 0;
    if (len > ((size_t)-1 - 32) / 8) return NULL;
    capacity = len * 8 + 32;
    output = (char*)malloc(capacity);
    if (!output) return NULL;

    while (i < len) {
        size_t line_end = i, content_start, content_end, j;
        int preserve_line = in_raw_string || in_block_comment;
        int line_comment = 0, quote = 0, escaped = 0, leading_closes = 0;
        while (line_end < len && input[line_end] != '\n' && input[line_end] != '\r') ++line_end;
        content_start = i;
        if (!preserve_line) {
            while (content_start < line_end && (input[content_start] == ' ' || input[content_start] == '\t')) ++content_start;
        }
        content_end = line_end;
        if (!preserve_line) {
            while (content_end > content_start && (input[content_end - 1] == ' ' || input[content_end - 1] == '\t')) --content_end;
        }

        if (!in_raw_string && !in_block_comment) {
            for (j = content_start; j < content_end && input[j] == '}'; ++j) ++leading_closes;
        }

        indent -= leading_closes;
        if (indent < 0) indent = 0;
        if (content_start < content_end && !preserve_line) {
            int spaces = indent * 4;
            while (spaces-- > 0) output[used++] = ' ';
        }
        for (j = content_start; j < content_end; ++j) {
            char ch = input[j];
            char next = j + 1 < content_end ? input[j + 1] : '\0';
            output[used++] = ch;
            if (in_raw_string) {
                if (ch == '`' && (j == content_start || input[j - 1] != '\\')) in_raw_string = 0;
                continue;
            }
            if (in_block_comment) {
                if (ch == '*' && next == '/') { output[used++] = next; ++j; in_block_comment = 0; }
                continue;
            }
            if (line_comment) continue;
            if (quote) {
                if (escaped) escaped = 0;
                else if (ch == '\\') escaped = 1;
                else if (ch == quote) quote = 0;
                continue;
            }
            if (ch == '/' && next == '/') { output[used++] = next; ++j; line_comment = 1; continue; }
            if (ch == '/' && next == '*') { output[used++] = next; ++j; in_block_comment = 1; continue; }
            if (ch == '"') { quote = ch; continue; }
            if (ch == '`') { in_raw_string = 1; continue; }
            if (ch == '{') ++indent;
            else if (ch == '}' && j >= content_start + (size_t)leading_closes && indent > 0) --indent;
        }
        if (line_end < len) {
            output[used++] = '\n';
            if (input[line_end] == '\r' && line_end + 1 < len && input[line_end + 1] == '\n') ++line_end;
            i = line_end + 1;
        } else {
            i = line_end;
        }
    }
    if (used == 0 || output[used - 1] != '\n') output[used++] = '\n';
    output[used] = '\0';
    if (out_len) *out_len = used;
    return output;
}

int hosc_cli_command_fmt(const char* path) {
    return hosc_cli_command_fmt_ex(path, NULL, 0);
}

int hosc_cli_command_fmt_ex(const char* path, const char* output_path, int check_only) {
    char* input = NULL;
    char* formatted = NULL;
    size_t input_len = 0, formatted_len = 0;
    const char* destination = output_path && output_path[0] ? output_path : path;
    int changed;
    FILE* file;
    input = read_text(path, &input_len);
    if (!input) { fprintf(stderr, "failed to read %s\n", path); return 1; }
    formatted = format_text(input, input_len, &formatted_len);
    if (!formatted) { free(input); fputs("failed to format source\n", stderr); return 1; }
    changed = input_len != formatted_len || memcmp(input, formatted, input_len < formatted_len ? input_len : formatted_len) != 0;
    if (check_only) {
        free(input); free(formatted);
        if (changed) { fprintf(stderr, "formatting required: %s\n", path); return 1; }
        return 0;
    }
    file = fopen(destination, "wb");
    if (!file || fwrite(formatted, 1, formatted_len, file) != formatted_len) {
        if (file) fclose(file);
        free(input); free(formatted);
        fprintf(stderr, "failed to write %s\n", destination);
        return 1;
    }
    fclose(file);
    free(input); free(formatted);
    printf("formatted: %s\n", destination);
    return 0;
}
