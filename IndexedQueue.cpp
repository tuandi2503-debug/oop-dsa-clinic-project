// =====================================================================
//  IndexedQueue.cpp  -  Cai dat cho IndexedQueue.h
// =====================================================================
#include "IndexedQueue.h"

#include <algorithm>
#include <climits>
#include <stdexcept>

// =====================================================================
// 1. CHUYEN DOI THOI GIAN
// =====================================================================
namespace iq_detail {

static inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
static inline bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Doc day chu so tu vi tri p. Toi da maxDigits chu so.
static bool readNum(const std::string& s, size_t& p, int maxDigits,
                    int& val, int& digits) {
    val = 0;
    digits = 0;
    while (p < s.size() && isDigit(s[p])) {
        if (digits >= maxDigits) return false;
        val = val * 10 + (s[p] - '0');
        ++digits;
        ++p;
    }
    return digits > 0;
}

static int daysInMonth(int year, int month) {
    static const int d[12] = {31, 28, 31, 30, 31, 30,
                              31, 31, 30, 31, 30, 31};
    bool leap = (year % 400 == 0) || (year % 4 == 0 && year % 100 != 0);
    if (month == 2 && leap) return 29;
    return d[month - 1];
}

}  // namespace iq_detail

long long parseArrivalTime(const std::string& str) {
    using namespace iq_detail;

    // Cat khoang trang hai dau
    size_t b = 0, e = str.size();
    while (b < e && isSpace(str[b])) ++b;
    while (e > b && isSpace(str[e - 1])) --e;
    if (b == e) return -1;
    const std::string t = str.substr(b, e - b);

    size_t p = 0;
    int a = 0, m = 0, c = 0, da = 0, dm = 0, dc = 0;

    if (!readNum(t, p, 4, a, da)) return -1;
    if (p >= t.size() || (t[p] != '-' && t[p] != '/')) return -1;
    const char sep = t[p++];
    if (!readNum(t, p, 2, m, dm)) return -1;
    if (p >= t.size() || t[p] != sep) return -1;
    ++p;
    if (!readNum(t, p, 4, c, dc)) return -1;

    int year = 0, month = 0, day = 0;
    if (da == 4 && dc <= 2) {          // YYYY-MM-DD
        year = a; month = m; day = c;
    } else if (dc == 4 && da <= 2) {   // DD-MM-YYYY
        day = a; month = m; year = c;
    } else {
        return -1;
    }

    int hour = 0, minute = 0, second = 0;

    if (p < t.size()) {
        if (t[p] == 'T' || t[p] == 't') {
            ++p;
        } else if (isSpace(t[p])) {
            while (p < t.size() && isSpace(t[p])) ++p;
        } else {
            return -1;
        }

        int d = 0;
        if (!readNum(t, p, 2, hour, d)) return -1;
        if (p >= t.size() || t[p] != ':') return -1;
        ++p;
        if (!readNum(t, p, 2, minute, d)) return -1;

        if (p < t.size() && t[p] == ':') {
            ++p;
            if (!readNum(t, p, 2, second, d)) return -1;
            if (p < t.size() && (t[p] == '.' || t[p] == ',')) {
                ++p;
                int frac = 0;
                while (p < t.size() && isDigit(t[p])) { ++p; ++frac; }
                if (frac == 0) return -1;
            }
        }
        if (p != t.size()) return -1;
    }

    if (year < 1 || month < 1 || month > 12) return -1;
    if (day < 1 || day > daysInMonth(year, month)) return -1;
    if (hour > 23 || minute > 59 || second > 59) return -1;

    return static_cast<long long>(year) * 10000000000LL +
           static_cast<long long>(month) * 100000000LL +
           static_cast<long long>(day) * 1000000LL +
           static_cast<long long>(hour) * 10000LL +
           static_cast<long long>(minute) * 100LL +
           static_cast<long long>(second);
}

// =====================================================================
// 4. UNDO STACK
// =====================================================================
UndoStack::UndoStack(size_t maxSize)
    : data_(0), cap_(0), head_(0), size_(0), maxSize_(maxSize) {}

UndoStack::~UndoStack() { delete[] data_; }

void UndoStack::grow() {
    size_t ncap = cap_ * 2;
    if (ncap < cap_ || ncap > maxSize_) ncap = maxSize_;
    UndoRecord* nd = new UndoRecord[ncap];
    for (size_t k = 0; k < size_; ++k) nd[k] = data_[slot(k)];
    delete[] data_;
    data_ = nd;
    cap_ = ncap;
    head_ = 0;
}

void UndoStack::push(const UndoRecord& r) {
    if (maxSize_ == 0) return;

    if (cap_ == 0) {
        size_t c = maxSize_ < 16 ? maxSize_ : 16;
        data_ = new UndoRecord[c];
        cap_ = c;
    }

    if (size_ == maxSize_) {          // day: bo thao tac cu nhat
        head_ = (head_ + 1) % cap_;
        --size_;
    } else if (size_ == cap_) {
        grow();
    }

    data_[slot(size_)] = r;
    ++size_;
}

bool UndoStack::pop(UndoRecord& out) {
    if (size_ == 0) return false;
    out = data_[slot(size_ - 1)];
    --size_;
    return true;
}

void UndoStack::clear() {
    size_ = 0;
    head_ = 0;
}

// =====================================================================
// 5. INDEXED PRIORITY QUEUE
// =====================================================================

// ---------------------------------------------------------------------
// Bang bam (private)
// ---------------------------------------------------------------------
size_t IndexedQueue::hashStr(const std::string& s) {
    unsigned long long h = 1469598103934665603ULL;  // FNV-1a 64-bit
    for (size_t i = 0; i < s.size(); ++i) {
        h ^= static_cast<unsigned char>(s[i]);
        h *= 1099511628211ULL;
    }
    return static_cast<size_t>(h);
}

IndexedQueue::Node* IndexedQueue::findNode(const std::string& k) const {
    for (Node* p = buckets_[hashStr(k) % bucketCnt_]; p; p = p->next)
        if (p->key == k) return p;
    return 0;
}

void IndexedQueue::rehash() {
    size_t nb = bucketCnt_ * 2 + 1;
    if (nb < bucketCnt_) throw std::length_error("IndexedQueue: hash overflow");
    Node** nbk = new Node*[nb];
    for (size_t i = 0; i < nb; ++i) nbk[i] = 0;
    for (size_t i = 0; i < bucketCnt_; ++i) {
        Node* p = buckets_[i];
        while (p) {
            Node* nx = p->next;
            size_t bi = hashStr(p->key) % nb;
            p->next = nbk[bi];
            nbk[bi] = p;
            p = nx;
        }
    }
    delete[] buckets_;
    buckets_ = nbk;
    bucketCnt_ = nb;
}

void IndexedQueue::mapSet(const std::string& k, size_t v) {
    Node* n = findNode(k);
    if (n) { n->val = v; return; }
    if (mapSize_ >= bucketCnt_ * 2) rehash();
    size_t bi = hashStr(k) % bucketCnt_;
    buckets_[bi] = new Node(k, v, buckets_[bi]);
    ++mapSize_;
}

void IndexedQueue::mapErase(const std::string& k) {
    size_t bi = hashStr(k) % bucketCnt_;
    Node* prev = 0;
    for (Node* p = buckets_[bi]; p; prev = p, p = p->next) {
        if (p->key == k) {
            if (prev) prev->next = p->next;
            else buckets_[bi] = p->next;
            delete p;
            --mapSize_;
            return;
        }
    }
}

void IndexedQueue::mapClear() {
    for (size_t i = 0; i < bucketCnt_; ++i) {
        Node* p = buckets_[i];
        while (p) { Node* nx = p->next; delete p; p = nx; }
        buckets_[i] = 0;
    }
    mapSize_ = 0;
}

// ---------------------------------------------------------------------
// Heap (private)
// ---------------------------------------------------------------------
bool IndexedQueue::before(const QueueEntry& a, const QueueEntry& b) {
    if (a.triageLevel != b.triageLevel) return a.triageLevel < b.triageLevel;
    if (a.arrivalTime != b.arrivalTime) return a.arrivalTime < b.arrivalTime;
    return a.seq < b.seq;
}

void IndexedQueue::place(size_t i, const QueueEntry& e) {
    heap_[i] = e;
    mapSet(e.patientId, i);
}

void IndexedQueue::siftUp(size_t i) {
    QueueEntry e = heap_[i];
    while (i > 0) {
        size_t par = (i - 1) / 2;
        if (!before(e, heap_[par])) break;
        place(i, heap_[par]);
        i = par;
    }
    place(i, e);
}

void IndexedQueue::siftDown(size_t i) {
    QueueEntry e = heap_[i];
    for (;;) {
        size_t l = 2 * i + 1;
        if (l >= size_) break;
        size_t r = l + 1;
        size_t c = l;
        if (r < size_ && before(heap_[r], heap_[l])) c = r;
        if (!before(heap_[c], e)) break;
        place(i, heap_[c]);
        i = c;
    }
    place(i, e);
}

void IndexedQueue::growHeap() {
    size_t ncap = cap_ * 2;
    if (ncap < cap_) throw std::length_error("IndexedQueue: heap overflow");
    QueueEntry* nh = new QueueEntry[ncap];
    try {
        for (size_t i = 0; i < size_; ++i) nh[i] = heap_[i];
    } catch (...) {
        delete[] nh;
        throw;
    }
    delete[] heap_;
    heap_ = nh;
    cap_ = ncap;
}

void IndexedQueue::removeAt(size_t i) {
    mapErase(heap_[i].patientId);
    --size_;
    if (i == size_) {
        heap_[size_] = QueueEntry();  // giai phong chuoi
        return;
    }
    QueueEntry last = heap_[size_];
    heap_[size_] = QueueEntry();
    place(i, last);
    if (i > 0 && before(heap_[i], heap_[(i - 1) / 2])) siftUp(i);
    else siftDown(i);
}

void IndexedQueue::applyTriageAt(size_t i, int level) {
    int old = heap_[i].triageLevel;
    if (old == level) return;
    heap_[i].triageLevel = level;
    if (level < old) siftUp(i);
    else siftDown(i);
}

// ---------------------------------------------------------------------
// Khoi tao / huy
// ---------------------------------------------------------------------
IndexedQueue::IndexedQueue(size_t initialCap, size_t undoLimit)
    : buckets_(0),
      bucketCnt_(2053),
      mapSize_(0),
      heap_(0),
      cap_(initialCap < 16 ? 16 : initialCap),
      size_(0),
      nextSeq_(0),
      undo_(undoLimit) {
    buckets_ = new Node*[bucketCnt_];
    for (size_t i = 0; i < bucketCnt_; ++i) buckets_[i] = 0;
    try {
        heap_ = new QueueEntry[cap_];
    } catch (...) {
        delete[] buckets_;
        throw;
    }
}

IndexedQueue::~IndexedQueue() {
    mapClear();
    delete[] buckets_;
    delete[] heap_;
}

// ---------------------------------------------------------------------
// Them benh nhan
// ---------------------------------------------------------------------
bool IndexedQueue::push(const std::string& patientId, int triageLevel,
                        long long arrivalTime) {
    if (patientId.empty()) return false;
    if (triageLevel < 1 || triageLevel > 5) return false;
    if (arrivalTime < 0) return false;
    if (findNode(patientId)) return false;
    if (nextSeq_ == LLONG_MAX) return false;

    if (size_ == cap_) growHeap();

    QueueEntry e;
    e.patientId = patientId;
    e.triageLevel = triageLevel;
    e.arrivalTime = arrivalTime;
    e.seq = nextSeq_;

    mapSet(patientId, size_);  // co the nem bad_alloc: chua doi trang thai khac
    heap_[size_] = e;
    ++size_;
    ++nextSeq_;
    siftUp(size_ - 1);
    return true;
}

bool IndexedQueue::pushTimeStr(const std::string& patientId, int triageLevel,
                               const std::string& arrivalTimeStr) {
    return push(patientId, triageLevel, parseArrivalTime(arrivalTimeStr));
}

// ---------------------------------------------------------------------
// Truy van
// ---------------------------------------------------------------------
bool IndexedQueue::contains(const std::string& id) const {
    return findNode(id) != 0;
}

const QueueEntry* IndexedQueue::top() const {
    return size_ > 0 ? &heap_[0] : 0;
}

int IndexedQueue::getTriage(const std::string& id) const {
    Node* n = findNode(id);
    return n ? heap_[n->val].triageLevel : -1;
}

bool IndexedQueue::getEntry(const std::string& id, QueueEntry& out) const {
    Node* n = findNode(id);
    if (!n) return false;
    out = heap_[n->val];
    return true;
}

// ---------------------------------------------------------------------
// Lay ra / xoa
// ---------------------------------------------------------------------
bool IndexedQueue::pop(QueueEntry& out) {
    if (size_ == 0) return false;
    out = heap_[0];
    removeAt(0);
    return true;
}

bool IndexedQueue::remove(const std::string& id) {
    Node* n = findNode(id);
    if (!n) return false;
    removeAt(n->val);
    return true;
}

void IndexedQueue::clear() {
    mapClear();
    for (size_t i = 0; i < size_; ++i) heap_[i] = QueueEntry();
    size_ = 0;
    undo_.clear();
}

// ---------------------------------------------------------------------
// Cap nhat dot xuat + Undo
// ---------------------------------------------------------------------
bool IndexedQueue::updateTriage(const std::string& id, int newLevel) {
    if (newLevel < 1 || newLevel > 5) return false;
    Node* n = findNode(id);
    if (!n) return false;
    size_t i = n->val;
    int old = heap_[i].triageLevel;
    if (old == newLevel) return false;

    UndoRecord r;
    r.patientId = id;
    r.seq = heap_[i].seq;
    r.oldTriage = old;
    r.newTriage = newLevel;
    undo_.push(r);               // co the nem -> chua doi heap

    applyTriageAt(i, newLevel);  // khong nem
    return true;
}

bool IndexedQueue::undo(UndoRecord* done) {
    UndoRecord r;
    while (undo_.pop(r)) {
        Node* n = findNode(r.patientId);
        if (!n) continue;
        size_t i = n->val;
        if (heap_[i].seq != r.seq) continue;
        applyTriageAt(i, r.oldTriage);
        if (done) *done = r;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------
// Tien ich
// ---------------------------------------------------------------------
const QueueEntry& IndexedQueue::at(size_t i) const {
    if (i >= size_) throw std::out_of_range("IndexedQueue::at - invalid index");
    return heap_[i];
}

size_t IndexedQueue::copySorted(QueueEntry* out, size_t maxCount) const {
    if (!out || maxCount == 0 || size_ == 0) return 0;
    QueueEntry* tmp = new QueueEntry[size_];
    size_t n = 0;
    try {
        for (size_t i = 0; i < size_; ++i) tmp[i] = heap_[i];
        std::sort(tmp, tmp + size_, &IndexedQueue::before);
        n = size_ < maxCount ? size_ : maxCount;
        for (size_t i = 0; i < n; ++i) out[i] = tmp[i];
    } catch (...) {
        delete[] tmp;
        throw;
    }
    delete[] tmp;
    return n;
}

bool IndexedQueue::isValid() const {
    if (mapSize_ != size_) return false;
    for (size_t i = 0; i < size_; ++i) {
        if (i > 0 && before(heap_[i], heap_[(i - 1) / 2])) return false;
        Node* n = findNode(heap_[i].patientId);
        if (!n || n->val != i) return false;
    }
    return true;
}
