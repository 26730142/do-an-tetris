# Đồ án Tetris

Trò chơi Tetris viết bằng C++ và chạy trong cửa sổ dòng lệnh. Người chơi di chuyển các khối đang rơi để lấp đầy hàng.

## Yêu cầu công cụ

- Trình biên dịch hỗ trợ **C++11 trở lên**.
- **macOS** — Terminal và Apple Clang. Nếu cần cài Command Line Tools, chạy `xcode-select --install`.
- **Windows** — PowerShell và GCC cho Windows (MinGW-w64). Kiểm tra trình biên dịch bằng `g++ --version`.

## Cách biên dịch và chạy

Mở Terminal hoặc PowerShell tại thư mục gốc của dự án (`do-an-tetris`).

### macOS

```sh
clang++ src/main.cpp -o tetris
./tetris
```

### Windows

```powershell
g++ src/main.cpp -o tetris.exe
.\tetris.exe
```

Trong cửa sổ chạy game:

- **←** hoặc `a`: sang trái.
- **→** hoặc `d`: sang phải.
- **↓** hoặc `x`: hạ khối một ô.
- **↑** hoặc `w`: xoay khối theo chiều kim đồng hồ.
- `Space`: thả khối xuống ngay lập tức.
- `p`: tạm dừng / chơi tiếp.
- `r`: chơi lại khi đã thua (Game Over).
- `q`: thoát game.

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
