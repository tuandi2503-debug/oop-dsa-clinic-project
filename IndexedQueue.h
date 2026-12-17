// =====================================================================
//  IndexedQueue.h  -  Phu trach: Thi Kim Hau
//
//  Indexed Priority Queue (min-heap + bang bam vi tri) de cap nhat dot
//  xuat triage_level cua benh nhan dang cho, kem Undo Stack hoan tac.
//
//  File nay CHI chua khai bao. Phan cai dat nam trong IndexedQueue.cpp.
//
//  THU TU UU TIEN (phan tu "before" dung truoc):
//     1) triage_level nho hon (1 = Cap cuu toi khan ... 5 = Khong khan)
//     2) arrival_time som hon
//     3) seq nho hon (vao hang doi truoc)   -> thu tu toan phan, khong hoa
//
//  DO PHUC TAP
//     push / pop / remove / updateTriage / undo : O(log n)
//     contains / top / getTriage / getEntry     : O(1) trung binh
//     UndoStack push / pop (vong tron)          : O(1)
//
//  DAC DIEM
//   - Chi dung std::string (+ <algorithm> cho copySorted), khong dung
//     container STL -> dong bo voi CustomHashTable cua nhom.
//   - Ma nguon tuong thich C++11 tro len, khong con rac bo nho khi throw.
//   - UndoRecord luu them `seq` nen benh nhan da roi hang doi roi quay
//     lai cung patient_id se KHONG bi hoan tac nham.
//   - Khong dung assert trong thu vien; ham tra ve bool / ket qua ro rang.
//
//  BIEN DICH:
//     g++ -std=c++11 -Wall -Wextra main.cpp IndexedQueue.cpp -o app
//  BIEN DICH TEST:
//     g++ -std=c++11 -Wall -Wextra test_IndexedQueue.cpp IndexedQueue.cpp -o test
// =====================================================================
#ifndef INDEXED_QUEUE_H
#define INDEXED_QUEUE_H

#include <cstddef>
#include <string>

// =====================================================================
// 1. CHUYEN DOI THOI GIAN  ->  so nguyen YYYYMMDDHHMMSS (so sanh duoc)
//
// Chap nhan (khong phan biet 1 hay 2 chu so cho thang/ngay/gio/phut/giay):
//   YYYY-MM-DD                      (gio mac dinh 00:00:00)
//   YYYY-MM-DD HH:MM[:SS[.fff]]     hoac dau 'T' thay cho khoang trang
//   YYYY/MM/DD ...
//   DD/MM/YYYY ... , DD-MM-YYYY ... (nam o cuoi, 4 chu so)
// Tu choi (tra -1): sai dinh dang, thang/ngay/gio/phut/giay khong hop le,
// nam nhuan khong dung (vd 2025-02-29).
// =====================================================================
long long parseArrivalTime(const std::string& str);

// =====================================================================
// 2. QUEUE ENTRY
// =====================================================================
struct QueueEntry {
    std::string patientId;
    int triageLevel;        // 1..5
    long long arrivalTime;  // YYYYMMDDHHMMSS (xem parseArrivalTime)
    long long seq;          // thu tu vao hang doi (phan biet / pha hoa)

    QueueEntry() : triageLevel(5), arrivalTime(0), seq(0) {}
};

// =====================================================================
// 3. UNDO RECORD
// =====================================================================
struct UndoRecord {
    std::string patientId;
    long long seq;   // seq cua luot cho luc cap nhat (chong hoan tac nham)
    int oldTriage;
    int newTriage;

    UndoRecord() : seq(0), oldTriage(5), newTriage(5) {}
};

// =====================================================================
// 4. UNDO STACK  (bo dem vong tron, push/pop O(1), tu dong bo cu nhat)
// =====================================================================
class UndoStack {
private:
    UndoRecord* data_;
    size_t cap_;      // so o da cap phat
    size_t head_;     // vi tri phan tu cu nhat
    size_t size_;     // so phan tu hien co
    size_t maxSize_;  // gioi han toi da (0 = khong luu gi)

    UndoStack(const UndoStack&);
    UndoStack& operator=(const UndoStack&);

    size_t slot(size_t k) const { return (head_ + k) % cap_; }
    void grow();

public:
    explicit UndoStack(size_t maxSize = 1000);
    ~UndoStack();

    void push(const UndoRecord& r);
    bool pop(UndoRecord& out);

    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }
    size_t limit() const { return maxSize_; }

    void clear();
};

// =====================================================================
// 5. INDEXED PRIORITY QUEUE
// =====================================================================
class IndexedQueue {
private:
    // ---------- Bang bam: patientId -> vi tri trong heap ----------
    struct Node {
        std::string key;
        size_t val;
        Node* next;
        Node(const std::string& k, size_t v, Node* n)
            : key(k), val(v), next(n) {}
    };

    Node** buckets_;
    size_t bucketCnt_;
    size_t mapSize_;

    // ---------- Heap ----------
    QueueEntry* heap_;
    size_t cap_;
    size_t size_;
    long long nextSeq_;

    UndoStack undo_;

    IndexedQueue(const IndexedQueue&);
    IndexedQueue& operator=(const IndexedQueue&);

    // ----- hash -----
    static size_t hashStr(const std::string& s);
    Node* findNode(const std::string& k) const;
    void rehash();
    void mapSet(const std::string& k, size_t v);
    void mapErase(const std::string& k);
    void mapClear();

    // ----- heap -----
    static bool before(const QueueEntry& a, const QueueEntry& b);
    void place(size_t i, const QueueEntry& e);
    void siftUp(size_t i);
    void siftDown(size_t i);
    void growHeap();
    void removeAt(size_t i);
    // Doi triage tai vi tri i (khong ghi undo, khong the nem ngoai le)
    void applyTriageAt(size_t i, int level);

public:
    // ------------------------------------------------------------
    // Khoi tao / huy
    // ------------------------------------------------------------
    explicit IndexedQueue(size_t initialCap = 1024, size_t undoLimit = 1000);
    ~IndexedQueue();

    // ------------------------------------------------------------
    // Them benh nhan.
    // Tra false neu: id rong, id da ton tai, triage ngoai 1..5,
    // arrivalTime < 0 (thoi gian sai).
    // ------------------------------------------------------------
    bool push(const std::string& patientId, int triageLevel,
              long long arrivalTime);

    // Them benh nhan voi arrival_time dang chuoi (doc thang tu CSV).
    bool pushTimeStr(const std::string& patientId, int triageLevel,
                     const std::string& arrivalTimeStr);

    // ------------------------------------------------------------
    // Truy van
    // ------------------------------------------------------------
    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }
    bool contains(const std::string& id) const;

    // Benh nhan uu tien cao nhat (khong xoa). nullptr neu rong.
    // Con tro chi hop le den lan thay doi hang doi ke tiep.
    const QueueEntry* top() const;

    // Triage hien tai, -1 neu khong co trong hang doi.
    int getTriage(const std::string& id) const;

    // Lay ban sao thong tin 1 benh nhan dang cho.
    bool getEntry(const std::string& id, QueueEntry& out) const;

    // ------------------------------------------------------------
    // Lay ra / xoa
    // ------------------------------------------------------------
    bool pop(QueueEntry& out);
    bool remove(const std::string& id);
    void clear();

    // ------------------------------------------------------------
    // Cap nhat dot xuat + Undo
    // ------------------------------------------------------------
    // Doi triage (benh nhan tro nang/do hon). Giu nguyen arrival_time goc.
    // Tra false neu: khong co benh nhan, triage ngoai 1..5, hoac khong doi.
    bool updateTriage(const std::string& id, int newLevel);

    // Hoan tac thao tac cap nhat gan nhat con hieu luc.
    // Ban ghi cua benh nhan da roi hang doi (hoac da vao lai voi luot
    // khac) bi bo qua. Tra true neu hoan tac duoc; thong tin vao `done`.
    bool undo(UndoRecord* done = 0);

    bool canUndo() const { return !undo_.empty(); }
    size_t undoCount() const { return undo_.size(); }
    void clearUndo() { undo_.clear(); }

    // ------------------------------------------------------------
    // Tien ich
    // ------------------------------------------------------------
    // Truy cap theo mang heap (KHONG theo thu tu uu tien). Nem out_of_range.
    const QueueEntry& at(size_t i) const;

    // Chep toi da maxCount benh nhan DA SAP theo thu tu uu tien vao out[]
    // (khong thay doi hang doi). Tra ve so phan tu da chep. O(n log n).
    size_t copySorted(QueueEntry* out, size_t maxCount) const;

    // Kiem tra tinh toan ven noi bo (heap + bang vi tri). Dung de debug/test.
    bool isValid() const;
};

#endif  // INDEXED_QUEUE_H
