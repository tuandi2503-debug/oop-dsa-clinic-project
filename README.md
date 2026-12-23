# 🏥 Clinic Management System (`oop-dsa-clinic-project`)

Hệ thống Quản lý Hàng đợi Bệnh nhân và Hồ sơ Khám bệnh được xây dựng bằng **C++ hiện đại**, kết hợp chặt chẽ giữa **Lập trình Hướng đối tượng (OOP)** và **Cấu trúc dữ liệu & Giải thuật (DSA)** (Đồ án Nhóm 04 — Học phần `OOPR230279`).

---

## ✨ Tính năng chính

* **Quản lý hồ sơ bệnh nhân (`PatientManager`):**
  * Lưu trữ tập trung bản gốc duy nhất bằng `std::vector<std::unique_ptr<Patient>>` (đảm bảo **RAII** và cố định địa chỉ đối tượng trên Heap).
  * Tra cứu tức thì trung bình $O(1)$ theo **Mã bệnh nhân (`BN...`)** và **CCCD** (12 chữ số, hỗ trợ bệnh nhi để trống `""`) thông qua bảng băm tự cài đặt (**Separate Chaining**).
  * Tách riêng hàm kiểm tra hợp lệ (`static bool isValidPatientId()`, `isValidCccd()`), không chặn luồng khi nạp dữ liệu hàng loạt từ CSV.
* **Quản lý hàng đợi ưu tiên (`WaitingQueue` & `IndexedQueue`):**
  * Xếp hàng theo mức độ ưu tiên (`triage_level` từ 1 → 5) và thời gian đến (`arrival_time`) bằng **Binary Min-Heap**.
  * Hỗ trợ cập nhật mức ưu tiên đột xuất **`updateTriage()`** với độ phức tạp $O(\log n)$ bằng bảng băm vị trí.
  * Tích hợp **`UndoStack`** (mảng vòng tròn kèm số thứ tự lượt chờ **`seq`**) giúp hoàn tác chính xác, tránh hoàn tác nhầm lượt chờ cũ khi bệnh nhân tái khám.
* **Chỉ mục thời gian & Thống kê (`TimeIndex`):**
  * Lưu trữ trên mảng động tự quản lý **`SimpleArray<T>`** (*Rule of Three*).
  * Sắp xếp ổn định bằng **`MergeSort`** theo `(arrival_time, patient_id)` và lọc bệnh nhân theo khoảng thời gian bằng tìm kiếm nhị phân ($O(\log n)$).
* **Điều phối, Chuyên khoa & Đa hình:**
  * Quản lý tải của **8 chuyên khoa** (`DepartmentManager`) và vòng đời lượt khám một chiều: `Đang đợi → Đang khám → Đã khám` (`VisitStatus`).
  * Hỗ trợ mở rộng chính sách ưu tiên qua interface **`ITriagePolicy`** (*Strategy Pattern / Open-Closed Principle*).
  * Tách phụ thuộc thời gian qua interface **`IClock`** (`SystemClock` khi chạy thật, `FakeClock` khi chạy unit test).
* **Đa giao diện & Dữ liệu CSV:**
  * Giao diện **Console** (`main.cpp`), giao diện **Web cục bộ** (`web_server.cpp` dùng `httplib.h` + `web/`).
  * Hỗ trợ nạp/lưu dữ liệu chuẩn CSV 9 cột (`patients_demo_100.csv`, `patients_10k.csv`, `patients_100k.csv`).

---

## 🏗️ Kiến trúc 3 tầng

```text
┌───────────────────────────────────────────────────────────┐
│  Presentation Layer                                       │
│  • Console UI (main.cpp)                                  │
│  • Local Web Server (web_server.cpp + httplib.h + web/)   │
└─────────────────────────────┬─────────────────────────────┘
                              ▼
┌───────────────────────────────────────────────────────────┐
│  Domain Core (Điều phối qua Facade: ClinicSystem)         │
│  • Patient / PatientManager / CustomHashTable             │
│  • WaitingQueue (Baseline) / IndexedQueue + UndoStack     │
│  • TimeIndex / SimpleArray                                │
│  • DepartmentManager / VisitStatus                        │
│  • Interfaces: IClock, ITriagePolicy                      │
└─────────────────────────────┬─────────────────────────────┘
                              ▼
┌───────────────────────────────────────────────────────────┐
│  Infrastructure Layer                                     │
│  • CsvLoader (Đọc/ghi CSV 9 cột)                          │
└───────────────────────────────────────────────────────────┘
