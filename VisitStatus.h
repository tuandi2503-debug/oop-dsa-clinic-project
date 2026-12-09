#ifndef CLINIC_VISIT_STATUS_H
#define CLINIC_VISIT_STATUS_H

// Module: Vòng đời trạng thái lượt khám và danh sách bệnh nhân đã khám xong gần đây.
// Tầng: Domain Core. Không include file, đồng hồ hệ thống hay thư viện ngoài.
// Thời gian đi vào qua IClock (bản thật nằm ở SystemClock.h, bản giả nằm trong test).

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace clinic {

using Timestamp = std::int64_t; // giây kể từ epoch

// ---------------------------------------------------------------------------
// Phụ thuộc thay thế được: đồng hồ.
// ---------------------------------------------------------------------------
class IClock {
public:
    IClock() = default;
    IClock(const IClock&) = delete;            // interface đa hình: cấm sao chép (tránh slicing)
    IClock& operator=(const IClock&) = delete;
    virtual ~IClock() = default;
    virtual Timestamp now() const = 0;
};

// ---------------------------------------------------------------------------
// Trạng thái và quy tắc chuyển trạng thái (dữ liệu, không phải cây kế thừa).
// ---------------------------------------------------------------------------
enum class VisitStatus { Waiting, InExam, Done }; // Đang đợi, Đang khám, Đã khám

// Số trạng thái. Thêm trạng thái mới: đặt nó trước Done hoặc sau Done rồi sửa hằng số này.
constexpr std::size_t kVisitStatusCount = static_cast<std::size_t>(VisitStatus::Done) + 1;

// Bảng chuyển hợp lệ duy nhất của hệ thống: Waiting -> InExam -> Done.
constexpr bool canTransition(VisitStatus from, VisitStatus to) noexcept {
    return (from == VisitStatus::Waiting && to == VisitStatus::InExam) ||
           (from == VisitStatus::InExam && to == VisitStatus::Done);
}

inline const char* toLabel(VisitStatus status) noexcept {
    switch (status) {
        case VisitStatus::Waiting: return "Đang đợi";
        case VisitStatus::InExam:  return "Đang khám";
        case VisitStatus::Done:    return "Đã khám";
    }
    return "?";
}

// Chuyển chữ (từ cột status của CSV) thành trạng thái; không nhận ra thì trả nullopt.
inline std::optional<VisitStatus> parseVisitStatus(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' || text[begin] == '\n')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r' || text[end - 1] == '\n')) {
        --end;
    }
    std::string key;
    for (std::size_t i = begin; i < end; ++i) {
        const char c = text[i];
        key.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c); // chỉ hạ chữ ASCII
    }
    if (key == "Đang đợi" || key == "đang đợi" || key == "waiting") return VisitStatus::Waiting;
    if (key == "Đang khám" || key == "đang khám" || key == "in_exam" || key == "in exam") return VisitStatus::InExam;
    if (key == "Đã khám" || key == "đã khám" || key == "done") return VisitStatus::Done;
    return std::nullopt;
}

class IllegalTransition : public std::logic_error {
public:
    IllegalTransition(VisitStatus from, VisitStatus to)
        : std::logic_error(std::string("illegal transition: ") + toLabel(from) + " -> " + toLabel(to)) {}
};

class UnknownVisit : public std::out_of_range {
public:
    explicit UnknownVisit(const std::string& patientId)
        : std::out_of_range("unknown visit: " + patientId) {}
};

// ---------------------------------------------------------------------------
// VisitLifecycle: một lượt khám và trạng thái của nó (entity, định danh = patientId).
// Invariant:
//   I1. patientId và department không rỗng.
//   I2. status chỉ đi Waiting -> InExam -> Done, không lùi, không nhảy cóc.
//   I3. startedAt chỉ có giá trị khi status != Waiting; finishedAt chỉ có khi status == Done.
//   I4. Nếu có cả hai mốc thời gian thì finishedAt >= startedAt.
//   I5. Done là trạng thái cuối: không thao tác nào đổi được nữa.
// Mọi thao tác bị từ chối đều không làm đổi đối tượng (bảo đảm mạnh).
// Rule of zero: không tự viết hàm đặc biệt.
// ---------------------------------------------------------------------------
class VisitLifecycle {
public:
    VisitLifecycle(std::string patientId, std::string department)
        : patientId_(std::move(patientId)), department_(std::move(department)) {
        if (patientId_.empty()) throw std::invalid_argument("patient id must not be empty");
        if (department_.empty()) throw std::invalid_argument("department must not be empty");
    }

    // Dựng lại lượt khám đã có trạng thái (ví dụ nạp từ CSV). Vẫn phải thỏa I1 đến I4.
    static VisitLifecycle restore(std::string patientId, std::string department, VisitStatus status,
                                  std::optional<Timestamp> startedAt = std::nullopt,
                                  std::optional<Timestamp> finishedAt = std::nullopt) {
        VisitLifecycle visit(std::move(patientId), std::move(department));
        if (startedAt && status == VisitStatus::Waiting) {
            throw std::invalid_argument("a waiting visit cannot have a start time");
        }
        if (finishedAt && status != VisitStatus::Done) {
            throw std::invalid_argument("only a done visit can have a finish time");
        }
        if (startedAt && finishedAt && *finishedAt < *startedAt) {
            throw std::invalid_argument("finish time must not precede start time");
        }
        visit.status_ = status;
        visit.startedAt_ = startedAt;
        visit.finishedAt_ = finishedAt;
        return visit;
    }

    void startExam(Timestamp now) {
        if (!canTransition(status_, VisitStatus::InExam)) throw IllegalTransition(status_, VisitStatus::InExam);
        status_ = VisitStatus::InExam;
        startedAt_ = now;
    }

    void finish(Timestamp now) {
        if (!canTransition(status_, VisitStatus::Done)) throw IllegalTransition(status_, VisitStatus::Done);
        if (startedAt_ && now < *startedAt_) throw std::invalid_argument("time must not go backwards");
        status_ = VisitStatus::Done;
        finishedAt_ = now;
    }

    const std::string& patientId() const { return patientId_; }
    const std::string& department() const { return department_; }
    VisitStatus status() const { return status_; }
    std::optional<Timestamp> startedAt() const { return startedAt_; }
    std::optional<Timestamp> finishedAt() const { return finishedAt_; }

private:
    std::string patientId_;
    std::string department_;
    VisitStatus status_ = VisitStatus::Waiting;
    std::optional<Timestamp> startedAt_;
    std::optional<Timestamp> finishedAt_;
};

// ---------------------------------------------------------------------------
// CompletedVisit: ảnh chụp (value object) của một lượt khám đã xong.
// Invariant: patientId và department không rỗng; bất biến sau khi tạo.
// Hai CompletedVisit bằng nhau khi cả ba trường bằng nhau.
// ---------------------------------------------------------------------------
class CompletedVisit {
public:
    CompletedVisit(std::string patientId, std::string department, Timestamp finishedAt)
        : patientId_(std::move(patientId)), department_(std::move(department)), finishedAt_(finishedAt) {
        if (patientId_.empty()) throw std::invalid_argument("patient id must not be empty");
        if (department_.empty()) throw std::invalid_argument("department must not be empty");
    }

    const std::string& patientId() const { return patientId_; }
    const std::string& department() const { return department_; }
    Timestamp finishedAt() const { return finishedAt_; }

    friend bool operator==(const CompletedVisit& a, const CompletedVisit& b) {
        return a.patientId_ == b.patientId_ && a.department_ == b.department_ && a.finishedAt_ == b.finishedAt_;
    }
    friend bool operator!=(const CompletedVisit& a, const CompletedVisit& b) { return !(a == b); }

private:
    std::string patientId_;
    std::string department_;
    Timestamp finishedAt_;
};

// ---------------------------------------------------------------------------
// RecentCompletedList: các lượt khám xong gần nhất, mới nhất đứng đầu.
// Invariant: capacity > 0; size() <= capacity(); thứ tự từ mới đến cũ theo thứ tự add.
// Chỉ giữ bản chụp theo giá trị, không giữ con trỏ đến đối tượng của module khác.
// ---------------------------------------------------------------------------
class RecentCompletedList {
public:
    explicit RecentCompletedList(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("capacity must be positive");
    }

    void add(CompletedVisit visit) {
        items_.push_front(std::move(visit)); // nếu ném, danh sách không đổi
        if (items_.size() > capacity_) items_.pop_back();
    }

    // Trả bản sao tối đa `limit` phần tử, mới nhất trước.
    std::vector<CompletedVisit> latest(std::size_t limit) const {
        const std::size_t n = limit < items_.size() ? limit : items_.size();
        return std::vector<CompletedVisit>(items_.begin(), items_.begin() + static_cast<std::ptrdiff_t>(n));
    }

    std::size_t size() const { return items_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return items_.empty(); }

private:
    std::size_t capacity_;
    std::deque<CompletedVisit> items_;
};

// ---------------------------------------------------------------------------
// VisitTracker: điểm vào duy nhất của module (domain core), điều phối các lượt khám.
// Invariant:
//   T1. Mỗi patientId có tối đa một lượt khám trong tracker.
//   T2. Bộ đếm theo trạng thái luôn khớp: waiting + inExam + done == tổng số lượt.
//   T3. Danh sách gần đây chỉ chứa lượt đã Done, và size() <= min(capacity, số lượt Done).
//   T4. Mọi thao tác bị từ chối không làm đổi trạng thái nào của tracker.
// Sở hữu: tracker sở hữu các VisitLifecycle và danh sách gần đây (thành viên giá trị);
//         clock_ chỉ được mượn (phải sống lâu hơn tracker); Patient thuộc module khác,
//         tracker chỉ giữ patientId (giá trị), không giữ con trỏ.
// Rule of zero. Có thể sao chép (tạo bản chụp độc lập, vẫn dùng chung đồng hồ);
// không gán được vì có thành viên tham chiếu.
// ---------------------------------------------------------------------------
class VisitTracker {
public:
    explicit VisitTracker(const IClock& clock, std::size_t recentCapacity = 10)
        : clock_(clock), recent_(recentCapacity) {}

    void registerVisit(const std::string& patientId, const std::string& department) {
        VisitLifecycle visit(patientId, department); // kiểm tra I1 trước khi chạm vào trạng thái
        insertNew(std::move(visit));
    }

    void restoreVisit(VisitLifecycle visit) { insertNew(std::move(visit)); }

    void startExam(const std::string& patientId) {
        auto it = findOrThrow(patientId);
        VisitLifecycle updated = it->second; // làm trên bản nháp rồi mới thay
        updated.startExam(clock_.now());
        commit(it, std::move(updated));
    }

    void finishExam(const std::string& patientId) {
        auto it = findOrThrow(patientId);
        VisitLifecycle updated = it->second;
        const Timestamp now = clock_.now();
        updated.finish(now);
        CompletedVisit completed(updated.patientId(), updated.department(), now);
        recent_.add(std::move(completed)); // bước cuối có thể ném; commit không ném
        commit(it, std::move(updated));
    }

    std::optional<VisitStatus> statusOf(const std::string& patientId) const {
        auto it = visits_.find(patientId);
        if (it == visits_.end()) return std::nullopt;
        return it->second.status();
    }

    // Cho mượn để đọc; nullptr nếu không có. Con trỏ hợp lệ đến khi tracker bị hủy.
    const VisitLifecycle* find(const std::string& patientId) const {
        auto it = visits_.find(patientId);
        return it == visits_.end() ? nullptr : &it->second;
    }

    std::size_t count(VisitStatus status) const { return counts_.at(index(status)); }
    std::size_t total() const { return visits_.size(); }
    std::vector<CompletedVisit> recentCompleted(std::size_t limit) const { return recent_.latest(limit); }

private:
    using Map = std::unordered_map<std::string, VisitLifecycle>;

    static std::size_t index(VisitStatus status) {
        assert(static_cast<std::size_t>(status) < kVisitStatusCount); // quên sửa kVisitStatusCount sẽ dừng ngay ở đây
        return static_cast<std::size_t>(status);
    }

    Map::iterator findOrThrow(const std::string& patientId) {
        auto it = visits_.find(patientId);
        if (it == visits_.end()) throw UnknownVisit(patientId);
        return it;
    }

    void insertNew(VisitLifecycle visit) {
        const std::string id = visit.patientId();
        if (visits_.count(id) != 0) throw std::invalid_argument("visit already exists: " + id);
        const VisitStatus status = visit.status();
        visits_.emplace(id, std::move(visit)); // nếu ném, chưa có gì đổi
        ++counts_.at(index(status));
        assertInvariants();
    }

    // Bước cuối của mọi thao tác chuyển trạng thái; không ném (move của VisitLifecycle là noexcept).
    void commit(Map::iterator it, VisitLifecycle&& updated) noexcept {
        --counts_.at(index(it->second.status()));
        ++counts_.at(index(updated.status()));
        it->second = std::move(updated);
        assertInvariants();
    }

    bool keepsPromise() const {
        std::size_t sum = 0;
        for (std::size_t c : counts_) sum += c;
        return sum == visits_.size() && recent_.size() <= recent_.capacity() &&
               recent_.size() <= counts_.at(index(VisitStatus::Done));
    }

    void assertInvariants() const { assert(keepsPromise()); }

    const IClock& clock_;
    Map visits_;
    std::array<std::size_t, kVisitStatusCount> counts_{};
    RecentCompletedList recent_;
};

} // namespace clinic

#endif
