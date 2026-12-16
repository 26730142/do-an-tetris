# Tài liệu kỹ thuật – Đồ án Tetris (Nhóm 4)

Tài liệu này mô tả kiến trúc, vai trò từng module, luật chơi, hệ thống thẻ và những kỹ năng nhóm đã thu nhận. Hướng dẫn biên dịch và phím điều khiển nằm trong [README](../README.md).

## 1. Tổng quan

Game Tetris chạy trong cửa sổ dòng lệnh (macOS và Windows), viết bằng C++11, không dùng thư viện đồ họa hay thư viện ngoài. Ngoài Tetris cơ bản, game có **hệ thống thẻ hiệu ứng**: cứ xóa đủ 3 hàng, game tạm dừng và đưa ra 3 thẻ để người chơi chọn 1. Mỗi thẻ "được một mất một", nên người chơi phải đọc kỹ trước khi chọn.

Tính năng chính:

- Túi xáo 7 loại khối, xoay sát tường, thả nhanh, bóng vị trí rơi, khối kế tiếp, giữ khối.
- Điểm, cấp độ, tạm dừng, chơi lại.
- 8 thẻ chính (Thường, Hiếm, Sử thi) và 2 thẻ dự phòng, có luật xung đột giữa các thẻ.
- 6 kết hợp thẻ (synergy) ẩn, 2 thành tựu, kỷ lục và bảng xếp hạng top 10.
- Lưu tiến độ cục bộ vào `local-state.json`.

## 2. Kiến trúc và vai trò từng module

Toàn bộ mã nguồn nằm trong `src/`. Chỉ `main.cpp` là file `.cpp`, các module còn lại là header (hàm đánh dấu `inline`), nên chỉ cần một lệnh biên dịch.

```
main.cpp ──► render.h ──► game.h ──► cards.h
                │            ├─────► config.h
                │            └─────► progress.h
                └────────► terminal.h
```

| Module | Vai trò | Thành phần chính |
| --- | --- | --- |
| `main.cpp` | Khởi tạo terminal và game, chạy vòng lặp chính | `main()` |
| `config.h` | Hằng số cấu hình chỉnh trước khi biên dịch | `rowsPerOffer` (3), `pieceTypes` (7) |
| `game.h` | Luật chơi và toàn bộ trạng thái một ván | lớp `Game` |
| `cards.h` | Danh mục thẻ, luật xung đột, rút thẻ, quản lý hiệu ứng đang chạy | `enum Card`, `CardInfo`, `conflicts()`, `EffectManager` |
| `render.h` | Vẽ màn hình: sân chơi, bảng thông tin, màn chọn thẻ, bảng xếp hạng | `Game::draw()` |
| `terminal.h` | Thiết lập terminal, đọc phím không chặn, xóa màn hình | `Terminal`, `readKey()`, `clearScreen()` |
| `progress.h` | Đọc, ghi tiến độ, kỷ lục và lịch sử điểm | `Progress`, `load()`, `save()` |

### 2.1 `main.cpp`
Tạo đối tượng `Terminal` (RAII: tự khôi phục terminal khi thoát), gọi `game.start()` rồi lặp:

1. `readKey()` lấy phím (không chặn); `q` thì thoát.
2. Tính thời gian đã trôi qua (`std::chrono::steady_clock`) và gọi `game.update(key, elapsed, refreshDue)`.
3. Nếu `update` báo cần vẽ lại thì gọi `game.draw()`. Màn hình cũng được làm mới mỗi 200 ms.
4. Ngủ 10 ms để không chiếm CPU.

### 2.2 `game.h` – lớp `Game`
Giữ toàn bộ trạng thái: sân chơi `char board[20][15]`, khối đang rơi (`x, y, b, rotation`), khối kế tiếp, khối đang giữ, túi khối, điểm, cấp, danh sách thẻ đang được đề nghị (`offer`), `EffectManager`, `Progress`.

Sân chơi là mảng 20×15 gồm cả tường, vùng chơi thực là **13 cột × 18 hàng**. Các hàm chính:

| Hàm | Việc làm |
| --- | --- |
| `update()` | Máy trạng thái của game: xử lý phím, thời gian, rơi khối theo từng trạng thái |
| `canMove()` | Kiểm tra va chạm với tường và khối đã đặt |
| `tryRotate()` | Xoay 90°, nếu va chạm thì thử dịch ngang theo thứ tự 0, −1, +1, −2, +2 |
| `drawFromBag()` | Túi 7 khối xáo Fisher–Yates, mỗi loại ra đúng một lần mỗi túi |
| `lockPiece()` | Đặt khối vào sân, xóa hàng đầy, cộng điểm, tính cấp và mở lượt chọn thẻ |
| `clearFullRows()` / `deleteRow()` | Duyệt từ dưới lên, xóa hàng đầy và dồn các hàng phía trên xuống |
| `holdPiece()` | Giữ hoặc đổi khối; thường chỉ một lần mỗi khối |
| `pickCard()` | Áp dụng hiệu ứng tức thì của thẻ được chọn |
| `checkSynergies()` | Phát hiện kết hợp thẻ, ghi nhận khám phá |
| `addGarbage()` | Thêm hàng rác (có 1 ô trống ngẫu nhiên) cho thẻ "Dọn dẹp" |

### 2.3 `cards.h` – thẻ và hiệu ứng
- `enum Card` liệt kê 10 thẻ cộng giá trị `Skip` (bỏ qua).
- `CardInfo` mô tả mỗi thẻ: tên, tier, nhóm độc quyền (`Speed`, `Vision`), thời hạn (giây; 0 là tức thì, −1 là cả ván) và mô tả hiệu ứng. Danh mục là một bảng tĩnh, tra theo `enum`.
- `conflicts(a, b)` trả về `true` nếu hai thẻ cùng nhóm độc quyền, hoặc thuộc một trong hai cặp cấm: *Giữ khối vô hạn + Hít vào thở ra* và *Mù mờ + Đảo chiều*.
- `EffectManager` giữ thời gian còn lại của từng thẻ:
  - `pick()` kích hoạt thẻ; `tick(ms)` trừ thời gian và báo khi có thẻ hết hạn; `active()` kiểm tra thẻ đang chạy.
  - `offer()` rút 3 thẻ (xem mục 5.2).
  - `scorePercent()` và `speedPercent()` tổng hợp hệ số điểm và tốc độ từ các thẻ đang chạy.

### 2.4 `render.h`
`Game::draw()` sao chép sân chơi vào một mảng hiển thị, vẽ **bóng** (ký tự `.`) ở vị trí khối sẽ rơi xuống, rồi in bảng thông tin bên phải: điểm, kỷ lục, cấp, tiến độ nhận thẻ, khối kế tiếp, khối đang giữ, hướng dẫn phím. Ở màn chọn thẻ, nó in 3 thẻ kèm tier, thời hạn và hiệu ứng. Ở Game Over, nó in top 10 điểm cao bằng `std::partial_sort_copy`. Các thẻ đang hiệu lực kèm thời gian còn lại được liệt kê ở cuối màn hình.

### 2.5 `terminal.h`
Tách riêng phần phụ thuộc hệ điều hành bằng `#ifdef _WIN32`, nhưng cả hai nhánh đều trả về cùng một mã phím từ `readKey()`:

| | Windows | macOS / Linux |
| --- | --- | --- |
| Chuẩn bị terminal | Đặt code page UTF-8 | `termios`: tắt chế độ dòng và tắt echo |
| Đọc phím không chặn | `_kbhit()` + `_getch()` | `poll()` + `read()` |
| Phím mũi tên | Mã mở rộng 75/77/80/72 | Chuỗi `ESC [ A/B/C/D` |
| Xóa màn hình | `cls` | Chuỗi ANSI `\033[H\033[J` |

Phím mũi tên được quy về `a`, `d`, `x`, `w` nên `Game` không cần biết hệ điều hành. Lớp `Terminal` có destructor khôi phục cấu hình cũ khi thoát.

### 2.6 `progress.h`
Lưu `highScore`, `lifetimeRows`, `discoveries` (bit mask 6 synergy), `achievements` (bit mask thành tựu) và `scoreHistory` vào `local-state.json` ở thư mục đang chạy game. Nhóm tự viết bộ đọc JSON đơn giản, có kiểm tra định dạng; nếu file hỏng hoặc thiếu trường thì bỏ qua và dùng giá trị mặc định. Khi ghi, game ghi ra file tạm rồi đổi tên (`rename` / `MoveFileEx`), nên file cũ không bị hỏng nếu game bị tắt giữa chừng.

## 3. Luồng chạy của game

Trạng thái xác định trong `Game::update()`:

| Trạng thái | Điều kiện | Hành vi |
| --- | --- | --- |
| Game Over | `gameOver` | Chỉ nhận `r` (chơi lại). Điểm ván được thêm vào lịch sử và lưu file |
| Chọn thẻ | `offer` không rỗng | Nhận `1`–`3`, `0`, `r` (rút lại một lần mỗi ván). Đồng hồ hiệu ứng **không chạy** |
| Tạm dừng | `paused` | Không cập nhật gì ngoài phím `p` |
| Đang chơi | còn lại | Tính tốc độ rơi, xử lý phím, khóa khối, xóa hàng, trừ thời gian thẻ |

Một lượt khóa khối: đặt khối vào sân → xóa hàng đầy → cộng điểm → nếu đủ mốc thì tăng cấp và rút thẻ (game chờ người chơi chọn) → sinh khối kế tiếp. Nếu khối mới không còn chỗ xuất hiện, game kết thúc.

## 4. Luật chơi và công thức

- **Điểm mỗi lần xóa hàng** = `{0, 100, 300, 500, 800}[số hàng] × cấp × scorePercent / 100`.
- **Mốc nhận thẻ:** cứ `rowsPerOffer` (3) hàng xóa tự nhiên thì tăng 1 cấp và mở lượt chọn thẻ. Hàng bị xóa bởi hiệu ứng thẻ không được tính.
- **Tốc độ rơi (ms)** = `max(80, 500 − 45 × (cấp − 1)) × 100 / speedPercent`.
- **Hệ số điểm** cộng dồn: `100 + 100·[Nhân đôi] + 50·[Mù mờ] − (50 hoặc 25)·[Hít vào thở ra]`. Hệ số cộng chứ không nhân để tránh điểm bùng nổ khi chồng thẻ.
- **Hệ số tốc độ:** `100 + 30·[Tham lam] − 40·[Hít vào thở ra] − 10·[Ổn định]`.

## 5. Hệ thống thẻ

### 5.1 Danh mục

| Thẻ | Tier | Thời hạn | Được | Mất |
| --- | --- | --- | --- | --- |
| Tham lam | Thường | Cả ván | Mỗi lượt xóa hàng, xóa thêm 1 hàng có khối | Tốc độ rơi +30% |
| Hít vào thở ra | Thường | 20 giây | Tốc độ rơi −40% | Điểm xóa hàng −50% |
| Dọn dẹp | Thường | Tức thì | Xóa 3 hàng dưới cùng | +2 hàng rác |
| Mù mờ | Thường | 40 giây | Điểm +50% | Ẩn bóng khối |
| Nhân đôi | Hiếm | 30 giây | Điểm xóa hàng ×2 | Ẩn khối kế tiếp |
| Giữ khối vô hạn | Hiếm | Cả ván | Đổi khối giữ không giới hạn | Mất cột ngoài cùng bên phải |
| Đảo chiều | Hiếm | 25 giây | Khi xoay được nâng khối lên thêm | Đảo phím trái/phải |
| Cược lớn | Sử thi | Tức thì | +500 điểm | Giảm 1 cấp (không xuất hiện ở cấp 1) |
| Nghỉ ngơi | Dự phòng | Tức thì | +100 điểm | Không |
| Ổn định | Dự phòng | 15 giây | Tốc độ rơi −10% | Không |

### 5.2 Thuật toán rút thẻ (`EffectManager::offer`)

1. **Lọc ứng viên:** bỏ thẻ đang hiệu lực và bỏ mọi thẻ **xung đột** với thẻ đang hiệu lực. Có thể coi mỗi thẻ là một đỉnh, mỗi cặp bị cấm là một cạnh; rút thẻ là loại các đỉnh kề với thẻ đang có rồi mới chọn ngẫu nhiên.
2. **Chọn tier theo trọng số** Thường 60 / Hiếm 30 / Sử thi 10. Tier nào hết ứng viên thì trọng số bị loại, tức chia lại cho các tier còn lại (`std::discrete_distribution`).
3. **Chọn ngẫu nhiên một thẻ trong tier** đó, rồi bỏ thẻ khỏi danh sách để không trùng.
4. Lặp đến khi đủ 3 thẻ. Nếu thiếu, **bù thẻ dự phòng** (*Nghỉ ngơi*, *Ổn định*), và cuối cùng bù ô *Bỏ qua*.

Thẻ dự phòng không nằm trong pool thường nên không làm loãng trải nghiệm, chỉ xuất hiện khi hết thẻ hợp lệ. Ba thẻ đề nghị không cần hợp nhau vì người chơi chỉ chọn một.

### 5.3 Kết hợp thẻ (synergy) ẩn
Game không báo trước; khi người chơi vô tình ghép đúng cặp thì có thông báo và được lưu lại.

| Synergy | Điều kiện | Hiệu ứng |
| --- | --- | --- |
| Cơn sốt vàng | Tham lam + Nhân đôi | Xóa từ 3 hàng trở lên: +200 điểm |
| Máy ủi | Chọn Dọn dẹp khi có Tham lam | Xóa 4 hàng dưới, chỉ còn 1 hàng rác |
| Trực giác | Giữ khối vô hạn + Mù mờ | Bóng hiện lại 1 giây sau mỗi lần giữ khối |
| Thiền định | Hít vào thở ra + Mù mờ | Mức phạt điểm giảm từ −50% còn −25% |
| Tay đa năng | Đảo chiều + Giữ khối vô hạn | Khối lấy ra từ giữ khối được nâng thêm khi xoay |
| All in | Cược lớn + Nhân đôi | Phần thưởng của Cược lớn thành +1000 |

### 5.4 Thành tựu
- *Tetris while blind:* xóa 4 hàng cùng lúc khi đang có thẻ Mù mờ.
- *Giữ Tham lam 60 giây từ cấp 5 trở lên.*
- Khám phá đủ 6 synergy (có thông báo riêng).

## 6. Dữ liệu lưu trữ (`local-state.json`)

```json
{
  "highScore": 4200,
  "lifetimeRows": 87,
  "discoveries": 5,
  "achievements": 1,
  "scoreHistory": [1200, 4200, 900]
}
```

`discoveries` và `achievements` là bit mask (mỗi bit một synergy / thành tựu). File được tạo tại thư mục chạy game và nằm trong `.gitignore`.

## 7. Từ ý tưởng đến cài đặt

Hệ thống thẻ được thiết kế trong tài liệu ý tưởng trước khi code. Đối chiếu:

| Ý tưởng | Cài đặt |
| --- | --- |
| Thẻ "được một mất một", 3 tier, rút 60/30/10 | `Tier`, `tierWeights` trong `cards.h` |
| Tag độc quyền SPEED và VISION | `Tag`, `exclusiveTags` |
| Cặp bị cấm | `conflicts()` |
| Loại thẻ đang có và thẻ kề trước khi random | `EffectManager::offer()` |
| Hệ số điểm cộng, không nhân | `scorePercent()` |
| Thẻ dự phòng khi hết thẻ | `Rest`, `Steady` |
| 6 synergy ẩn | `checkSynergies()`, `discover()` |
| Thành tựu, kỷ lục, "còn thiếu X điểm để phá kỷ lục" | `achieve()`, `previousBest`, `render.h` |
| Đổi 3 thẻ một lần mỗi ván | `rerollUsed` |
| Lưu tiến độ ra file | `progress.h` |

**Các điểm khác với ý tưởng ban đầu** (điều chỉnh khi cài đặt):

- *Giữ khối vô hạn* làm mất một cột bên phải; *Đảo chiều* cho phép nâng khối khi xoay (cách hiện thực hóa "khối dễ xoay hơn").
- *Tay đa năng* (Đảo chiều + Giữ khối vô hạn): ý tưởng là phím giữ khối không bị đảo; bản cài đặt cho khối lấy ra từ giữ khối được nâng thêm khi xoay.
- *Cược lớn* giảm 1 cấp (game không có hệ thống mạng).
- Tiến độ lưu ở `local-state.json`; cơ chế mở khóa thẻ theo tiến độ chưa làm, thay bằng khám phá synergy và thành tựu.
- Thẻ được cài đặt bằng `enum` và bảng dữ liệu, chưa tách thành các lớp con của `Card`.

## 8. Hạn chế và hướng phát triển

**Hạn chế**

- Thêm một thẻ mới phải sửa nhiều chỗ: `enum Card`, bảng `catalog`, `pickCard()`, `scorePercent()` / `speedPercent()`, và đôi khi `update()` hay `render.h`. Thứ tự trong bảng `catalog` phải khớp thứ tự `enum`.
- Chưa có kiểm thử tự động; CI mới chỉ kiểm tra biên dịch với `-Wall -Wextra -pedantic`.
- Trên Windows, xóa màn hình bằng `cls` có thể nhấp nháy.
- Giao diện đang trộn tiếng Anh và tiếng Việt; hằng số cân bằng nằm rải rác ở `cards.h` và `game.h`, chỉ hai hằng số ở `config.h`.
- Chưa đo lường cân bằng bằng số liệu, việc điều chỉnh dựa vào chơi thử.

**Hướng phát triển**

- Mỗi thẻ là một lớp con của `Card` với `onPick()`, `onTick()`, `onExpire()`; `EffectManager` chỉ gọi các hàm này, nên thêm thẻ chỉ cần thêm một lớp và đăng ký vào pool, không sửa vòng lặp game.
- Gom mọi hằng số cân bằng vào một file; ghi log điểm trung bình, thời gian sống, tỉ lệ thua theo từng thẻ để chỉnh cân bằng bằng dữ liệu.
- Mở khóa thẻ dần theo tiến độ, thẻ nguyền rủa, thử thách hằng ngày dùng ngày làm seed.
- Thêm kiểm thử tự động cho `conflicts()`, `offer()` và xóa hàng.

## 9. Kỹ năng nhóm đã thu nhận

**Lập trình C++**
- Tổ chức dự án nhiều module bằng header, `#pragma once`, `inline`, `constexpr`, `static_assert`.
- Dùng thư viện chuẩn: `<chrono>` (đo thời gian), `<random>` (`mt19937`, `discrete_distribution`), `<algorithm>`, `<vector>`, `<array>`, lambda.
- Quản lý tài nguyên bằng RAII (`Terminal` tự khôi phục terminal).

**Lập trình terminal đa nền tảng**
- Đọc phím không chặn, xử lý chuỗi phím mũi tên trên macOS (`termios`, `poll`) và Windows (`conio.h`), tách bằng `#ifdef`.
- Xuất UTF-8 và chuỗi ANSI để hiển thị tiếng Việt và xóa màn hình.

**Thiết kế game và thuật toán**
- Vòng lặp game theo thời gian thực, máy trạng thái, kiểm tra va chạm, xoay khối có dịch chỗ, túi xáo ngẫu nhiên.
- Thiết kế và cân bằng hệ thống thẻ: tier và xác suất, đồ thị xung đột, hệ số cộng, synergy.

**Dữ liệu và độ tin cậy**
- Đọc/ghi JSON tự viết, kiểm tra dữ liệu đầu vào; ghi file an toàn bằng file tạm và đổi tên.

**Làm việc nhóm và kỹ thuật phần mềm**
- Git flow: mỗi tính năng một nhánh, Pull Request, review chéo và Approve, cấm push trực tiếp lên `main`.
- GitHub Actions kiểm tra biên dịch tự động cho mỗi PR.
- Viết tài liệu đặc tả trước khi code, quản lý công việc bằng Trello, kiểm thử thủ công trên macOS và phản hồi lại cho nhóm.
