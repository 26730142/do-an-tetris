# Đồ án Tetris

Trò chơi Tetris viết bằng C++ và chạy trong cửa sổ dòng lệnh. Người chơi di chuyển các khối đang rơi để lấp đầy hàng.

## Tính năng bổ sung

Các tính năng được bổ sung chính:

- Hỗ trợ terminal macOS, phím mũi tên và hướng dẫn phím ngay trong game.
- Túi xáo 7 loại khối, xoay sát tường, thả nhanh, bóng vị trí rơi, xem khối kế tiếp và giữ khối.
- Tạm dừng, chơi tiếp và bắt đầu ván mới từ màn hình Game Over.
- Tính điểm và tăng cấp, chọn thẻ hiệu ứng với giao diện tiếng Việt, theo dõi tiến độ nhận thẻ, khám phá kết hợp thẻ và mở khóa thành tựu.
- Lưu tiến độ và lịch sử điểm cục bộ, hiển thị bảng xếp hạng 10 điểm cao nhất.

## Cấu trúc mã nguồn

| Tệp trong `src/` | Vai trò |
| --- | --- |
| `main.cpp` | Khởi tạo và chạy vòng lặp chính |
| `game.h`, `config.h` | Luật chơi, trạng thái ván và cấu hình |
| `cards.h` | Danh mục, rút thẻ và quản lý hiệu ứng |
| `render.h`, `terminal.h` | Hiển thị, nhập phím và thiết lập terminal |
| `progress.h` | Đọc và ghi tiến độ, kỷ lục và lịch sử điểm |

## Yêu cầu công cụ

- Trình biên dịch hỗ trợ **C++11 trở lên**.
- **macOS** — Terminal và Apple Clang. Nếu cần cài Command Line Tools, chạy `xcode-select --install`.
- **Windows** — PowerShell và GCC cho Windows (MinGW-w64). Kiểm tra trình biên dịch bằng `g++ --version`.

## Cách biên dịch và chạy

Mở Terminal hoặc PowerShell tại thư mục gốc của dự án (`do-an-tetris`).

### macOS

```sh
clang++ -std=c++11 src/main.cpp -o tetris
./tetris
```

### Windows

```powershell
g++ -std=c++11 src/main.cpp -o tetris.exe
.\tetris.exe
```

Trong cửa sổ chạy game:

- **←** hoặc `a`: sang trái.
- **→** hoặc `d`: sang phải.
- **↓** hoặc `x`: hạ khối một ô.
- **↑** hoặc `w`: xoay khối theo chiều kim đồng hồ.
- `Space`: thả khối xuống ngay lập tức.
- `c`: cất hoặc đổi khối đang rơi. Thông thường dùng một lần trước khi khóa khối.
- `p`: tạm dừng / chơi tiếp.
- `r`: chơi lại khi đã thua (Game Over).
- `q`: thoát game.

## Thẻ và điểm

Hai hằng số trong [`src/config.h`](src/config.h) có thể chỉnh trước khi biên dịch:

- `rowsPerOffer` mặc định là 3. Khi chạm mốc, game tăng một cấp và mở lượt chọn thẻ.
- `pieceTypes` mặc định là 7. Túi dùng số loại đầu tiên trong danh mục `I, O, T, S, Z, J, L` ở `src/game.h`. Ví dụ, đặt 4 để chỉ dùng `I, O, T, S`.

Ở màn chọn thẻ, bấm `1`–`3` để chọn, `0` để bỏ qua, hoặc `r` để rút lại một lần mỗi ván. Hàng do hiệu ứng thẻ xóa không tính vào mốc nhận thẻ.

Mỗi ô ưu tiên rút theo trọng số Thường 60, Hiếm 30 và Sử thi 10. Khi một tier hết ứng viên, game chỉ dùng trọng số của các tier còn lại. Game loại thẻ trùng hoặc xung đột với thẻ đang hiệu lực, rồi bổ sung thẻ dự phòng nếu thiếu. Đồng hồ hiệu ứng chỉ chạy khi đang chơi.

Kỷ lục, tổng hàng đã xóa và tiến độ khám phá được lưu trong `local-state.json` tại thư mục chạy game.
Điểm của mỗi ván kết thúc được lưu vào lịch sử trong cùng tệp. Màn hình Game Over hiển thị 10 điểm cao nhất, theo thứ tự từ cao xuống thấp.

## Quy ước làm việc với Git

1. Tạo một nhánh riêng từ `main` cho mỗi tính năng hoặc lỗi cần sửa. Trước tiên, cập nhật nhánh `main` trên máy.

   ```sh
   git checkout main
   git pull --ff-only origin main
   ```

   Sau đó, chọn một trong hai lệnh sau và thay `<feature-name>` hoặc `<bug-name>` bằng tên mô tả ngắn, ví dụ `terminal-controls` hoặc `keyboard-input`.

   ```sh
   git checkout -b "feat/<feature-name>"
   git checkout -b "fix-bug/<bug-name>"
   ```
2. Khi thay đổi sẵn sàng để review, đẩy nhánh lên GitHub và mở Pull Request (PR) vào `main`.
3. Trong mục **Reviewers** của PR, chọn ít nhất một thành viên khác trong nhóm. Chỉ merge vào `main` sau khi có ít nhất một lượt **Approve**.

## Nhóm 4

| Họ và tên | Email |
| --- | --- |
| Trần Quang Trung | <26730142@ms.uit.edu.vn> |
| Nguyễn Phạm Anh Quốc | <26730126@ms.uit.edu.vn> |
| Nguyễn Tuấn Khải | <26730104@ms.uit.edu.vn> |
| Ông Kiện Mẫn | <26730113@ms.uit.edu.vn> |
| Võ Thanh Tân | <26730129@ms.uit.edu.vn> |
