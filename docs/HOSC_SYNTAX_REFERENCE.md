# Cú pháp HOSC

Tài liệu cho bộ biên dịch HBC (`compiler/`) và máy ảo HVM (`vm/`).

## 1. Chương trình

```hosc
package main

func main() {
    print("Xin chào, HOSC")
}
```

```bash
hosc check file.hosc    # kiểm tra lỗi
hosc run file.hosc      # biên dịch và chạy
```

- `func main()` là bắt buộc. `package` nên có ở đầu file.
- Chỉ viết `func`, `import`, `package` ở cấp ngoài cùng. Lệnh khác đặt ở đó **không được chạy** (không có cảnh báo).
- Dấu `;` là tùy chọn.

## 2. Từ vựng

Chú thích: `// một dòng` và `/* nhiều dòng */`.

Tên gồm chữ, số, `_`, không bắt đầu bằng số, phân biệt hoa thường.

Từ khóa:

```
package import func return let var const if else while for
break continue switch case default print prints window text true false
```

## 3. Kiểu dữ liệu

| Kiểu | Ví dụ | Ghi chú |
|---|---|---|
| int | `42` | Hằng viết trong mã tối đa 2147483647; khi tính toán là 64-bit |
| float | `3.14`, `1e3` | `print` hiện 6 chữ số thập phân |
| string | `"a\nb"` | Thoát ký tự: `\n \r \t \" \\` |
| raw string | `` `nhiều dòng` `` | Không xử lý thoát, trừ `` \` `` |
| bool | `true`, `false` | |
| array | `[1, "a", [2]]` | Xem mục Mảng |
| nil | | Kết quả của hàm không trả giá trị; không có từ khóa `nil` |

Trong điều kiện, chỉ `false` và `nil` là sai. `0` và `""` là **đúng**.

## 4. Biến

```hosc
var count = 0       // thay đổi được
let name = "HOSC"   // không đổi được
const MAX = 10      // không đổi được
count = count + 1
```

Phải khởi tạo khi khai báo. Khối `{ }` tạo phạm vi mới, biến bên trong có thể che biến ngoài.

## 5. Toán tử (ưu tiên từ cao xuống thấp)

| Toán tử | Ý nghĩa |
|---|---|
| `( )` | Nhóm |
| `-x`, `!x` | Đổi dấu, phủ định |
| `*` `/` `%` | Nhân, chia, chia lấy dư |
| `+` `-` | Cộng, trừ |
| `<` `<=` `>` `>=` | So sánh số |
| `==` `!=` | Bằng, khác (chuỗi so theo nội dung) |
| `&&` | Và (đoản mạch) |
| `\|\|` | Hoặc (đoản mạch) |

- int với int cho int (`-7 / 2` là `-3`). Có một float thì kết quả là float.
- `%` chỉ dùng cho int. Chia cho 0 là lỗi lúc chạy.
- `==` giữa int và float luôn là `false` (`1 == 1.0`).
- `+` nối chuỗi với chuỗi hoặc số: `"v=" + 1.5`. Nối chuỗi với bool là lỗi.
- Không có `+=`, `-=`, `++`, `--`.

## 6. Mảng

```hosc
var a = [10, 20, 30]
a[0] = 5
push(a, 40)          // thêm vào cuối
let last = pop(a)    // lấy phần tử cuối
for (var i = 0; i < len(a); i = i + 1) {
    print(a[i])
}
var grid = [[1, 2], [3, 4]]
grid[1][0] = 9
print(grid)          // [[1, 2], [9, 4]]
```

- Chỉ số là int, bắt đầu từ 0. Ngoài phạm vi là lỗi lúc chạy.
- Mảng chứa được nhiều kiểu. Gán hoặc truyền vào hàm **không sao chép**: cả hai cùng trỏ một mảng, kể cả khi khai báo bằng `let`/`const`.
- `==` so sánh có phải cùng một mảng, không so nội dung.
- `[` dùng làm chỉ số phải nằm cùng dòng với biểu thức đứng trước.
- Chuỗi chưa truy cập được theo chỉ số.

## 7. In ra

```hosc
print("tổng = " + 10)
print (2 + 3) * 4        // 20
prints[`
  /\_/\
 ( o.o )
`]
```

## 8. Rẽ nhánh

```hosc
if n < 0 {
    print("âm")
} else if n == 0 {
    print("không")
} else {
    print("dương")
}
```

Điều kiện không cần ngoặc, thân bắt buộc có `{ }`.

```hosc
switch (day) {
    case 1:
        print("Một")
    case 2:
        print("Hai")
        break          // tùy chọn
    default:
        print("Khác")
}
```

`switch` bắt buộc có ngoặc. **Không rơi xuống** case kế tiếp. `break` thoát khỏi `switch`, không thoát vòng lặp bao ngoài.

## 9. Vòng lặp

```hosc
while i < 10 {
    i = i + 1
}

for (var k = 0; k < 5; k = k + 1) {
    if k == 1 { continue }
    if k == 4 { break }
    print(k)
}

for i < 20 {           // chỉ có điều kiện
    i = i + 1
}
```

Dạng ba phần có thể bỏ trống từng phần: `for (;;) { ... }`.

## 10. Hàm

```hosc
func fact(n) {
    if n <= 1 { return 1 }
    return n * fact(n - 1)
}
```

Không khai báo kiểu. Số đối số phải đúng. Gọi được hàm định nghĩa phía sau, gọi đệ quy được. Mỗi hàm tối đa 256 biến cục bộ (tính cả tham số).

## 11. Import

```hosc
import "utils.hosc"    // đường dẫn tính từ file đang import
import lib.math        // tương đương lib/math.hosc
```

Mỗi module chỉ được nạp một lần. Các module dùng chung một không gian tên.

## 12. Hàm dựng sẵn (HVM)

| Hàm | Ghi chú |
|---|---|
| `print(x)` | In một giá trị |
| `len(x)` | Số phần tử của mảng, hoặc số ký tự Unicode của chuỗi |
| `push(a, x)` | Thêm `x` vào cuối mảng |
| `pop(a)` | Bỏ và trả phần tử cuối; lỗi nếu mảng rỗng |
| `audio.play("a.mp3")` | Phát và đợi đến hết; trả `true`/`false` |
| `audio.play({ src: "a.mp3" })` | Dạng cấu hình; chỉ `src` có tác dụng |

`browser.open` và `text.create` qua được `check` nhưng HVM mặc định không chạy được. `window.create` hiện không phân tích cú pháp được vì `window` là từ khóa.

## 13. Script giao diện (framework)

File có `window(`, `text(`, `loop(`, `on_click(`, `on_key(`… phải chạy bằng `framework/bin/hosc_framework`, không chạy bằng `hosc` (lỗi H003). Đây là **bộ thông dịch riêng**, không đảm bảo hỗ trợ mọi cú pháp ở trên. Xem `framework/examples/`.

## 14. Mã lỗi thường gặp

| Mã | Nghĩa |
|---|---|
| H000 | Không mở được file hoặc import |
| H001 | Thiếu `func main()` |
| H002 / H104 | Sai cú pháp / từ khóa |
| H003 | Script framework |
| H101 | Literal lỗi (chuỗi chưa đóng, số quá lớn) |
| H201 | Biến chưa khai báo |
| H202 | Khai báo trùng |
| H203 | Gán lại hằng |
| H204 | Sai kiểu toán hạng |
| H205 / H206 | Hàm không tồn tại / sai số đối số |
| H207 | `break`/`continue` đặt sai chỗ |
| H900 | Lỗi nội bộ khi sinh mã |

## 15. Chưa có

Map, struct/class, closure, hàm lồng nhau, biến toàn cục, khai báo kiểu, nhập dữ liệu từ bàn phím.
