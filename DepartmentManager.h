#ifndef DEPARTMENT_MANAGER_H
#define DEPARTMENT_MANAGER_H

#include <array>
#include <cstddef>
#include <deque>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

/*
 * MODULE: DepartmentManager
 * OWNER : Hung
 *
 * Responsibilities:
 *   1. Maintain the clinic's 8 departments (synchronized with CSV data).
 *   2. Receive a patient selected from the reception WaitingQueue and
 *      route that patient to the waiting line of the appropriate department.
 *   3. Report the current patient load of each department.
 */

enum class DepartmentId {
    Emergency = 0,
    Cardiology,
    GeneralMedicine,
    Pediatrics,
    ObstetricsGynecology,
    Dermatology,
    Dentistry,
    ENT
};

constexpr std::size_t departmentCount = 8;

inline constexpr std::array<DepartmentId, departmentCount>
allDepartmentIds{{
    DepartmentId::Emergency,
    DepartmentId::Cardiology,
    DepartmentId::GeneralMedicine,
    DepartmentId::Pediatrics,
    DepartmentId::ObstetricsGynecology,
    DepartmentId::Dermatology,
    DepartmentId::Dentistry,
    DepartmentId::ENT
}};

inline const char* departmentName(DepartmentId id) noexcept {
    switch (id) {
        case DepartmentId::Emergency:             return "Cấp cứu";
        case DepartmentId::Cardiology:            return "Tim mạch";
        case DepartmentId::GeneralMedicine:       return "Nội tổng quát";
        case DepartmentId::Pediatrics:            return "Nhi";
        case DepartmentId::ObstetricsGynecology:  return "Sản phụ khoa";
        case DepartmentId::Dermatology:           return "Da liễu";
        case DepartmentId::Dentistry:             return "Răng Hàm Mặt";
        case DepartmentId::ENT:                   return "Tai Mũi Họng";
    }
    return "Unknown";
}

// Anh xa chuoi ten khoa (ho tro ca tieng Viet co dau tu CSV va khong dau) -> DepartmentId
inline std::optional<DepartmentId> parseDepartmentId(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' || text[begin] == '\n')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r' || text[end - 1] == '\n')) {
        --end;
    }
    std::string_view s = text.substr(begin, end - begin);

    if (s == "Cấp cứu" || s == "Cap cuu")                return DepartmentId::Emergency;
    if (s == "Tim mạch" || s == "Tim mach")              return DepartmentId::Cardiology;
    if (s == "Nội tổng quát" || s == "Noi tong quat")    return DepartmentId::GeneralMedicine;
    if (s == "Nhi")                                      return DepartmentId::Pediatrics;
    if (s == "Sản phụ khoa" || s == "San phu khoa")      return DepartmentId::ObstetricsGynecology;
    if (s == "Da liễu" || s == "Da lieu")                return DepartmentId::Dermatology;
    if (s == "Răng Hàm Mặt" || s == "Rang Ham Mat")      return DepartmentId::Dentistry;
    if (s == "Tai Mũi Họng" || s == "Tai Mui Hong")      return DepartmentId::ENT;
    return std::nullopt;
}

class Department {
public:
    explicit Department(DepartmentId id)
        : id_(id) {
        if (!isValidId(id)) {
            throw std::invalid_argument("DepartmentId khong hop le");
        }
    }

    DepartmentId id() const noexcept {
        return id_;
    }

    const char* name() const noexcept {
        return departmentName(id_);
    }

    std::size_t load() const noexcept {
        return assignedPatients_.size();
    }

    std::size_t waitingCount() const noexcept {
        return waitingPatients_.size();
    }

    bool hasPatient(const std::string& patientId) const {
        return assignedPatients_.find(patientId) != assignedPatients_.end();
    }

private:
    friend class DepartmentManager;

    static bool isValidId(DepartmentId id) noexcept {
        const auto value = static_cast<int>(id);
        return value >= 0 && value < static_cast<int>(departmentCount);
    }

    DepartmentId id_;
    std::deque<std::string> waitingPatients_;
    std::unordered_set<std::string> assignedPatients_;

    bool assign(const std::string& patientId) {
        const auto inserted = assignedPatients_.insert(patientId);
        if (!inserted.second) {
            return false;
        }

        try {
            waitingPatients_.push_back(patientId);
        } catch (...) {
            assignedPatients_.erase(inserted.first);
            throw;
        }
        return true;
    }

    bool removeWaitingPatient(const std::string& patientId) {
        for (auto it = waitingPatients_.begin();
             it != waitingPatients_.end(); ++it) {
            if (*it == patientId) {
                waitingPatients_.erase(it);
                return true;
            }
        }
        return false;
    }
};

class DepartmentManager {
public:
    struct DepartmentStats {
        DepartmentId id;
        std::string name;
        std::size_t waitingCount;
        std::size_t totalLoad;
    };

    DepartmentManager()
        : departments_{{
              Department(DepartmentId::Emergency),
              Department(DepartmentId::Cardiology),
              Department(DepartmentId::GeneralMedicine),
              Department(DepartmentId::Pediatrics),
              Department(DepartmentId::ObstetricsGynecology),
              Department(DepartmentId::Dermatology),
              Department(DepartmentId::Dentistry),
              Department(DepartmentId::ENT)
          }} {}

    DepartmentManager(const DepartmentManager&) = delete;
    DepartmentManager& operator=(const DepartmentManager&) = delete;
    DepartmentManager(DepartmentManager&&) = default;
    DepartmentManager& operator=(DepartmentManager&&) = default;
    ~DepartmentManager() = default;

    bool transferFromReception(const std::string& patientId,
                               DepartmentId targetDepartment) {
        if (patientId.empty() || !Department::isValidId(targetDepartment)) {
            return false;
        }

        if (patientDepartment_.find(patientId) != patientDepartment_.end()) {
            return false;
        }

        const auto indexResult = patientDepartment_.emplace(
            patientId, targetDepartment);

        if (!indexResult.second) {
            return false;
        }

        try {
            const bool assigned = getDepartment(targetDepartment).assign(patientId);
            if (!assigned) {
                patientDepartment_.erase(indexResult.first);
                return false;
            }
        } catch (...) {
            patientDepartment_.erase(indexResult.first);
            throw;
        }

        return true;
    }

    bool takeNextForExamination(DepartmentId id, std::string& patientId) {
        if (!Department::isValidId(id)) {
            return false;
        }

        Department& department = getDepartment(id);
        if (department.waitingPatients_.empty()) {
            return false;
        }

        patientId = std::move(department.waitingPatients_.front());
        department.waitingPatients_.pop_front();
        return true;
    }

    bool releasePatient(const std::string& patientId) {
        const auto found = patientDepartment_.find(patientId);
        if (found == patientDepartment_.end()) {
            return false;
        }

        Department& department = getDepartment(found->second);
        department.removeWaitingPatient(patientId);
        department.assignedPatients_.erase(patientId);
        patientDepartment_.erase(found);
        return true;
    }

    bool isAssigned(const std::string& patientId) const {
        return patientDepartment_.find(patientId) != patientDepartment_.end();
    }

    bool departmentOf(const std::string& patientId,
                      DepartmentId& result) const {
        const auto found = patientDepartment_.find(patientId);
        if (found == patientDepartment_.end()) {
            return false;
        }
        result = found->second;
        return true;
    }

    std::size_t departmentLoad(DepartmentId id) const {
        return getDepartment(id).load();
    }

    std::size_t departmentWaitingCount(DepartmentId id) const {
        return getDepartment(id).waitingCount();
    }

    std::array<DepartmentStats, departmentCount> statistics() const {
        std::array<DepartmentStats, departmentCount> result{};

        for (std::size_t i = 0; i < departmentCount; ++i) {
            const Department& department = departments_[i];
            result[i] = DepartmentStats{
                department.id(),
                department.name(),
                department.waitingCount(),
                department.load()
            };
        }
        return result;
    }

    std::size_t totalLoad() const noexcept {
        return patientDepartment_.size();
    }

private:
    std::array<Department, departmentCount> departments_;
    std::unordered_map<std::string, DepartmentId> patientDepartment_;

    Department& getDepartment(DepartmentId id) {
        if (!Department::isValidId(id)) {
            throw std::invalid_argument("DepartmentId khong hop le");
        }
        return departments_[static_cast<std::size_t>(id)];
    }

    const Department& getDepartment(DepartmentId id) const {
        if (!Department::isValidId(id)) {
            throw std::invalid_argument("DepartmentId khong hop le");
        }
        return departments_[static_cast<std::size_t>(id)];
    }
};

#endif // DEPARTMENT_MANAGER_H