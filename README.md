# Đồ án Tetris

Trò chơi Tetris viết bằng C++ và chạy trong cửa sổ dòng lệnh. Người chơi di chuyển các khối đang rơi để lấp đầy hàng.

## Yêu cầu công cụ

- Windows với PowerShell để biên dịch và chạy trò chơi. Mã nguồn sử dụng `conio.h` để đọc phím và lệnh `cls` để xóa màn hình.
- Trình biên dịch GCC cho Windows (MinGW-w64) có lệnh `g++` trong `PATH`. Kiểm tra bằng `g++ --version`.

## Cách biên dịch và chạy

Mở PowerShell tại thư mục gốc của dự án (`do-an-tetris`) và chạy:

```powershell
g++ -include ctime src/main.cpp -o tetris.exe
.\tetris.exe
```

Tùy chọn `-include ctime` nạp khai báo cho hàm `time()` mà mã nguồn đang sử dụng.

## Nhóm 4

| Họ và tên | Email |
| --- | --- |
| Trần Quang Trung | <26730142@ms.uit.edu.vn> |
| Nguyễn Phạm Anh Quốc | <26730126@ms.uit.edu.vn> |
| Nguyễn Tuấn Khải | <26730104@ms.uit.edu.vn> |
| Ông Kiện Mẫn | <26730113@ms.uit.edu.vn> |
| Võ Thanh Tân | <26730129@ms.uit.edu.vn> |
