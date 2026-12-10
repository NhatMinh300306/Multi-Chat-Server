# mchat: Multi-client TCP Chat Server in C (Linux)

> File này dùng để (1) làm README cho repo và (2) cung cấp đầy đủ ngữ cảnh cho AI/người khác hỗ trợ project. Đọc hết trước khi viết code hoặc đề xuất thay đổi.

## 1. Bối cảnh

- **Tác giả:** sinh viên năm 3 ngành Điện tử Viễn thông (ET-E4), Đại học Bách Khoa Hà Nội. Định hướng: mạng máy tính, 5G core, SDN.
- **Mục đích:** project system programming để đưa vào CV apply **intern Viettel High Tech (mảng 5G)**. Mục tiêu là chứng minh hiểu hệ điều hành Linux, đa tiến trình, đa luồng, socket, IPC, quản lý bộ nhớ. Project **không** yêu cầu liên quan trực tiếp đến 5G.
- **Ràng buộc thời gian:** tác giả vừa đi học vừa ôn thi, chỉ có khoảng **1 đến 1,5 giờ mỗi buổi, khoảng 4 buổi mỗi tuần**; tuần thi có thể tạm dừng. Vì vậy phạm vi đã được **cắt gọn**, và project chia thành 3 mốc (v0.1, v0.2, v1.0) mà dừng ở mốc nào cũng là một sản phẩm hoàn chỉnh.
- **Ngôn ngữ và môi trường:** C (chuẩn C11), Linux (Ubuntu), `gcc`, `make`, POSIX API. Không dùng framework hay thư viện ngoài (trừ `pthread`, `rt`).

## 2. Project làm gì

Một **chat server nhiều client** chạy trong terminal. Client chỉ cần `nc localhost 9000` (không phải viết client riêng). Server nhận tin từ một người rồi chuyển cho những người khác.

### Chức năng chat (phạm vi đã chốt)

| Lệnh | Ý nghĩa |
|---|---|
| `/nick <tên>` | Đặt nickname (không được trùng) |
| `/msg <tên> <nội dung>` | Nhắn riêng cho một người |
| `/list` | Liệt kê người đang online |
| `/quit` | Thoát |
| (gõ text thường) | Broadcast tới tất cả người khác (không gửi lại cho người gửi) |

Giao thức là **text theo dòng** (kết thúc bằng `\n`). Server trả về dạng `[nick] nội dung` cho tin thường, `[nick -> bạn] nội dung` cho tin riêng, `* thông báo` cho thông báo hệ thống.

### Đã cắt khỏi phạm vi (đừng thêm lại nếu không được yêu cầu)

Room/phòng chat, lịch sử tin nhắn, memory pool, admin CLI, client riêng, `rwlock`, nhiều tài liệu/test phụ.

## 3. Kiến trúc theo từng mốc

### v0.1: thread-per-connection

- Mỗi kết nối một thread (`pthread_create` + `pthread_detach`).
- Danh sách client dùng chung, bảo vệ bằng `pthread_mutex_t`.
- Framing theo `\n`: đọc đủ một dòng mới xử lý.
- Signal: `SIGINT` chỉ đặt cờ `volatile sig_atomic_t`, tắt êm; `SIGPIPE` bỏ qua, dùng `send(..., MSG_NOSIGNAL)`.
- Kiểm tra bằng ThreadSanitizer và Valgrind.

### v0.2: epoll + thread pool + producer-consumer

- Socket **non-blocking**, một thread dùng `epoll` (có thể thử edge-triggered, phải đọc tới `EAGAIN`).
- Mỗi client có buffer đọc riêng để xử lý tin bị cắt hoặc dính nhau (TCP là byte stream).
- **Producer-consumer:** thread epoll (producer) đẩy tin hoàn chỉnh vào **bounded queue**; **thread pool** (consumer, khoảng 4 thread) lấy ra xử lý lệnh và broadcast.
- Bounded queue cài bằng `mutex` + condition variable (có thể viết thêm bản POSIX semaphore để so sánh).
- Mỗi client có **hàng đợi gửi riêng**; khi `send` ghi dở thì bật `EPOLLOUT`. Hàng đợi có giới hạn: client quá chậm thì bị ngắt (back-pressure) để không làm nghẽn người khác.
- Có `loadgen.c` mở N kết nối giả lập để đo RAM, CPU, tin/giây, độ trễ p50/p99.

### v1.0: đa process

- **Master process** (`chatd`): `fork` server và logger, `waitpid` trong xử lý `SIGCHLD`, tự khởi động lại process con khi crash; `SIGTERM` tắt êm cả hệ thống.
- **Logger process** (`chatd-logger`): server ghi log vào **ring buffer trong shared memory** (`shm_open` + `mmap`, `MAP_SHARED`); logger đọc ra ghi file. Đồng bộ bằng **POSIX semaphore dùng chung giữa các process** (`sem_init` với `pshared=1`): một semaphore đếm chỗ trống, một đếm số dòng log đang chờ, cộng một khóa bảo vệ con trỏ ghi. Server không bao giờ phải chờ ghi đĩa.

```
 nc client ─┐
 nc client ─┼─TCP─► chatd-server ── epoll thread ─► bounded queue ─► thread pool
 nc client ─┘            │
                         │ ghi log vào ring buffer (shared memory + semaphore)
                         ▼
                   chatd-logger ──► file log

 chatd (master): fork + waitpid, tự dựng lại server/logger khi crash
```

## 4. Vùng nhớ dùng chung và đồng bộ

**Giữa các thread (cùng process):**

| Dữ liệu | Bảo vệ bằng |
|---|---|
| Danh sách client, bảng nickname | `mutex` |
| Bounded queue epoll → worker | `mutex` + condvar (hoặc semaphore) |
| Hàng đợi gửi của từng client | `mutex` riêng cho mỗi client |
| Bộ đếm thống kê | `atomic` (`stdatomic.h`) |

**Giữa các process:** ring buffer log trong shared memory, đồng bộ bằng process-shared semaphore.

**Nguyên tắc bắt buộc:**
- Giữ khóa **càng ngắn càng tốt**; không gọi `send`/I/O chậm khi đang giữ khóa.
- Quy định **thứ tự lấy khóa cố định** và ghi rõ trong comment đầu file để tránh deadlock.
- Vòng đời client: không `free` khi thread khác còn giữ con trỏ (dùng reference count nếu cần).
- Signal handler chỉ đặt cờ `sig_atomic_t`, không `printf`, không lock mutex.
- Mọi đoạn code đa luồng phải chạy sạch với `-fsanitize=thread` và `-fsanitize=address`.

## 5. Cấu trúc thư mục (bản gọn)

```
mchat/
├── Makefile
├── README.md
├── include/
│   ├── common.h        # hằng số, macro, struct client, struct dùng chung
│   ├── bqueue.h        # bounded queue + thread pool
│   └── shm_log.h       # ring buffer log + semaphore
└── src/
    ├── server.c        # main, epoll, nhận/gửi, xử lý lệnh
    ├── bqueue.c        # bounded queue, thread pool
    ├── shm_log.c       # shared memory + semaphore (server và logger dùng chung)
    ├── logger.c        # process ghi log
    ├── master.c        # fork server + logger, SIGCHLD
    └── loadgen.c       # giả lập tải để benchmark
```

Nguyên tắc: **thêm file khi cần, không tạo sẵn file rỗng.** Giai đoạn A chỉ cần `Makefile`, `common.h`, `server.c`. Hàm đặt tên có tiền tố module (`bqueue_push`, `shm_log_write`). Header có include guard.

Build: `make` (có thể `make SAN=thread` hoặc `make SAN=address` để bật sanitizer). Flag chính: `-Wall -Wextra -g -Iinclude -pthread`, liên kết `-lrt`.

## 6. Timeline: 15 buổi (mỗi buổi 1 đến 1,5 giờ)

Không gắn với ngày cố định; lỡ buổi nào thì làm bù, tuần thi có thể nghỉ. Dự kiến khoảng 4 tuần nếu làm 4 buổi mỗi tuần.

### Giai đoạn A: Chat cơ bản (v0.1), 5 buổi

| Buổi | Việc | Tiêu chí xong |
|---|---|---|
| 1 | Repo, Makefile, echo server một client | `nc` gõ gì server trả lại đó |
| 2 | Mỗi client một thread, danh sách client + mutex | 3 terminal `nc` cùng lúc, không crash |
| 3 | Nickname, broadcast, framing theo `\n` | Tin của A hiện ở B, C kèm tên |
| 4 | `/msg`, `/list`, `/quit`, `SIGINT`, `SIGPIPE` | Ctrl+C thoát sạch; client rút đột ngột không làm server chết |
| 5 | Test 20 client, TSan/Valgrind, README v1, tag `v0.1` | Không còn cảnh báo sanitizer |

### Giai đoạn B: epoll + thread pool (v0.2), 5 buổi

| Buổi | Việc | Tiêu chí xong |
|---|---|---|
| 6 | Non-blocking + epoll, một thread | Chat chạy lại được bằng epoll |
| 7 | Buffer đọc dở, tách tin hoàn chỉnh | Tin dài, dính nhau, bị cắt đều đúng |
| 8 | Bounded queue (mutex + condvar), thread pool | Throughput ổn định, tắt êm không treo thread |
| 9 | Hàng đợi gửi mỗi client, `EPOLLOUT`, back-pressure | Client không đọc dữ liệu cũng không làm nghẽn người khác |
| 10 | `loadgen.c`, đo 100/500/1000 kết nối, tag `v0.2` | Có bảng số liệu RAM, throughput, độ trễ |

### Giai đoạn C: đa process (v1.0), 5 buổi

| Buổi | Việc | Tiêu chí xong |
|---|---|---|
| 11 | `logger.c` + shared memory + semaphore | Log đầy đủ khi chạy tải, server không chậm đi |
| 12 | `master.c`: fork, `SIGCHLD`, tự dựng lại | `kill -9` server thì master dựng lại, không có zombie |
| 13 | Chạy ASan/TSan/Valgrind toàn hệ thống, sửa lỗi | Sạch ở mọi kịch bản |
| 14 | Benchmark so v0.1 với v0.2, vẽ biểu đồ đơn giản (Python) | Có biểu đồ RAM, throughput, p50/p99 |
| 15 | README hoàn chỉnh, cập nhật CV, tag `v1.0` | Repo sẵn sàng gửi kèm CV |

### Quy tắc cắt phạm vi khi trễ

- Dừng ở `v0.1`: ghi CV "multi-threaded TCP chat server, mutex, signal handling".
- Dừng ở `v0.2`: thêm "epoll, thread pool, producer-consumer, có benchmark". **Mức này đã đủ tốt cho intern.**
- Dừng ở `v1.0`: thêm "multi-process, shared memory, semaphore, tự phục hồi".
- Nếu phải bỏ bớt trong giai đoạn C: bỏ master (buổi 12) trước, giữ logger (buổi 11) vì nó dùng shared memory và semaphore.

## 7. Kết quả cần có để đưa vào CV

- Bảng benchmark do **chính tác giả đo** (số kết nối tối đa, RAM, CPU, tin/giây, độ trễ p50/p99), so sánh v0.1 và v0.2.
- Ghi vào CV **chỉ những gì đã làm xong và giải thích được**; số liệu phải là số đo thật.
- Demo ngắn (GIF) gồm cảnh `kill -9` server rồi master tự dựng lại (nếu làm tới v1.0).

## 8. Hướng dẫn cho AI hỗ trợ project này

- Trả lời bằng **tiếng Việt**, giữ nguyên thuật ngữ kỹ thuật tiếng Anh; giải thích thuật ngữ khi dùng lần đầu.
- Tác giả là sinh viên đang học, nên **giải thích vì sao** (ví dụ vì sao dùng `EPOLLET`, vì sao signal handler chỉ đặt cờ) chứ đừng chỉ đưa code, để tác giả trả lời được khi phỏng vấn.
- Viết code **chạy được, ngắn gọn, có comment** nêu rõ khóa nào bảo vệ dữ liệu nào và thứ tự lấy khóa.
- Đi theo **timeline ở mục 6**; mỗi lần chỉ làm một buổi, không viết trước phần của buổi sau.
- **Không thêm tính năng ngoài phạm vi** (mục 2) và không đề xuất kiến trúc phức tạp hơn nếu không được hỏi.
- Luôn nhắc kiểm tra bằng TSan/ASan/Valgrind sau khi viết code đa luồng; chỉ ra các cạm bẫy (race condition, deadlock, use-after-free, `SIGPIPE`, partial send).
- Không bịa số liệu benchmark; chỉ hướng dẫn cách đo.

## 9. Câu hỏi phỏng vấn cần chuẩn bị

- Vì sao `epoll` nhanh hơn `select`/`poll`? Level-triggered khác edge-triggered thế nào?
- Producer-consumer dùng mutex + condition variable ra sao? Khi nào xảy ra deadlock và tránh thế nào?
- Vì sao signal handler chỉ nên đặt cờ? `SIGPIPE` xảy ra khi nào?
- Zombie process là gì? `SIGCHLD` và `waitpid` xử lý thế nào?
- Partial `send` xử lý ra sao? Vì sao TCP cần framing?
- Shared memory giữa process khác gì dùng chung bộ nhớ giữa thread? Vì sao cần process-shared semaphore?
