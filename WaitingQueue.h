#ifndef WAITING_QUEUE_H
#define WAITING_QUEUE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Bản ghi tối giản phục vụ hàng đợi ưu tiên (đồng bộ theo các cột trong CSV)
struct WaitingEntry
{
    std::string patient_id;
    std::string full_name;
    int triage_level = 5;     // 1 = Cấp cứu tối khẩn -> 5 = Không khẩn
    std::string arrival_time; // Định dạng chuẩn "YYYY-MM-DD HH:MM:SS"
    std::string department;   // Hỗ trợ điều chuyển sang phòng khám
    uint64_t sequence = 0;    // Số thứ tự nội bộ đảm bảo FIFO khi trùng cả triage & arrival_time
};

class WaitingQueue
{
public:
    explicit WaitingQueue(size_t initial_capacity = 0);

    // Thao tác cốt lõi của Binary Heap (Min-Heap)
    void push(const WaitingEntry &entry);
    void push(WaitingEntry &&entry);
    const WaitingEntry &top() const;
    void pop();
    WaitingEntry extractMin();

    // Xây dựng heap hàng loạt bằng thuật toán Floyd O(n) — tối ưu khi đọc 10k/100k dòng CSV
    void buildHeap(const std::vector<WaitingEntry> &entries);

    // Quản lý trạng thái & bộ nhớ
    bool isEmpty() const;
    size_t size() const;
    void clear();
    void reserve(size_t capacity);

    // Tiện ích hiển thị, thống kê & kiểm thử cho menu console / benchmark
    std::vector<WaitingEntry> getTopK(size_t k) const;
    std::array<size_t, 6> countByTriageLevel() const; // Chỉ số 1..5 tương ứng mức triage
    void printTop(size_t limit = 10) const;
    bool isValidHeap() const;

    static std::string triageLevelToString(int triage_level);

private:
    std::vector<WaitingEntry> heap_;
    uint64_t next_sequence_ = 0;

    static size_t parent(size_t index);
    static size_t leftChild(size_t index);
    static size_t rightChild(size_t index);
    static int normalizeTriageLevel(int triage_level);

    // Trả về true nếu bệnh nhân a có độ ưu tiên cao hơn bệnh nhân b
    static bool hasHigherPriority(const WaitingEntry &a, const WaitingEntry &b);

    void siftUp(size_t index);
    void siftDown(size_t index);
};

#endif // WAITING_QUEUE_H