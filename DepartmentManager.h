#ifndef DEPARTMENT_MANAGER_H
#define DEPARTMENT_MANAGER_H

#include <array>
#include <cstddef>
#include <deque>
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
 *   1. Maintain the clinic's department list.
 *   2. Receive a patient selected from the reception WaitingQueue and
 *      route that patient to the waiting line of the appropriate department.
 *   3. Report the current patient load of each department.
 *
 * IMPORTANT INTEGRATION CONTRACT:
 *   WaitingQueue (owned by another module) is responsible for choosing the
 *   next patient according to triage_level and arrival_time.
 *   The caller removes/selects that patient from WaitingQueue, then calls:
 *
 *       manager.transferFromReception(patientId, departmentId);
 *
 *   VisitStatus (owned by another module) is responsible for the visit status.
 *   This class does NOT duplicate triage ordering or visit-status management.
 *
 * INVARIANTS:
 *   - The manager always contains exactly the six departments below.
 *   - A non-empty patient ID can be assigned to at most one department.
 *   - Every assigned patient is counted in exactly one department's load.
 *   - A patient waiting for examination is present in that department's FIFO.
 *   - Taking a patient from the department queue does not reduce department
 *     load; load is reduced only when releasePatient() is called.
 *   - Invalid requests return false and leave the previous state unchanged.
 */

enum class DepartmentId {
    Emergency = 0,
    Cardiology,
    GeneralMedicine,
    Pediatrics,
    ObstetricsGynecology,
    Dermatology
};

/*
 * DepartmentId is a small value object: it has value semantics and can be
 * compared directly. The enum prevents arbitrary/invalid department values
 * from entering the public API.
 */
constexpr std::size_t departmentCount = 6;

inline constexpr std::array<DepartmentId, departmentCount>
allDepartmentIds{{
    DepartmentId::Emergency,
    DepartmentId::Cardiology,
    DepartmentId::GeneralMedicine,
    DepartmentId::Pediatrics,
    DepartmentId::ObstetricsGynecology,
    DepartmentId::Dermatology
}};

inline const char* departmentName(DepartmentId id) noexcept {
    switch (id) {
        case DepartmentId::Emergency:             return "Cap cuu";
        case DepartmentId::Cardiology:            return "Tim mach";
        case DepartmentId::GeneralMedicine:       return "Noi tong quat";
        case DepartmentId::Pediatrics:            return "Nhi";
        case DepartmentId::ObstetricsGynecology:  return "San phu khoa";
        case DepartmentId::Dermatology:           return "Da lieu";
    }
    return "Unknown";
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

    // Composition: a Department owns its own patient queue and membership set.
    DepartmentId id_;
    std::deque<std::string> waitingPatients_;
    std::unordered_set<std::string> assignedPatients_;

    /*
     * Adds a patient with the strong exception guarantee:
     * if queue insertion fails, membership insertion is rolled back.
     */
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
              Department(DepartmentId::Dermatology)
          }} {}

    DepartmentManager(const DepartmentManager&) = delete;
    DepartmentManager& operator=(const DepartmentManager&) = delete;
    DepartmentManager(DepartmentManager&&) = default;
    DepartmentManager& operator=(DepartmentManager&&) = default;
    ~DepartmentManager() = default; // Rule of Zero: no manual resource handling.

    /*
     * Called after WaitingQueue has selected/removed the next patient.
     * The department is supplied from the patient's department field.
     *
     * Returns false for an empty ID, invalid department, or duplicate active
     * assignment. A failed request does not change department load.
     */
    bool transferFromReception(const std::string& patientId,
                               DepartmentId targetDepartment) {
        if (patientId.empty() || !Department::isValidId(targetDepartment)) {
            return false;
        }

        if (patientDepartment_.find(patientId) != patientDepartment_.end()) {
            return false;
        }

        // Insert ownership/index first; roll it back if Department assignment
        // fails. This keeps the cross-object invariant consistent.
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

    /*
     * Removes the next patient from the department's FIFO for the examination
     * room. The patient remains assigned to the department, so load is
     * unchanged. VisitStatus should be updated by its owning module/caller.
     */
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

    /*
     * Releases a patient from the department after the clinic workflow says
     * that the patient is no longer part of the department's current load.
     * This does not set visit status; VisitStatus remains the source of truth
     * for visit lifecycle.
     */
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
    // Non-owning index: maps a patient ID to the department that accounts for it.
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
