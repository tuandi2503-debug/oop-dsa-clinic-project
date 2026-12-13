#include "DepartmentManager.h"

#include <cassert>
#include <iostream>
#include <string>

int main() {
    DepartmentManager manager;

    // Constructor establishes the six valid departments.
    assert(manager.statistics().size() == departmentCount);
    assert(manager.totalLoad() == 0);

    // Valid transfer from reception queue to the selected clinic department.
    assert(manager.transferFromReception("BN001", DepartmentId::Cardiology));
    assert(manager.transferFromReception("BN002", DepartmentId::Cardiology));
    assert(manager.transferFromReception("BN003", DepartmentId::Pediatrics));

    assert(manager.departmentLoad(DepartmentId::Cardiology) == 2);
    assert(manager.departmentWaitingCount(DepartmentId::Cardiology) == 2);
    assert(manager.totalLoad() == 3);

    // Invalid operations are rejected without changing state.
    assert(!manager.transferFromReception("", DepartmentId::Cardiology));
    assert(!manager.transferFromReception("BN001", DepartmentId::Pediatrics));
    assert(manager.departmentLoad(DepartmentId::Cardiology) == 2);
    assert(manager.departmentLoad(DepartmentId::Pediatrics) == 1);

    // FIFO behavior: next patient is the first patient assigned.
    std::string nextPatient;
    assert(manager.takeNextForExamination(DepartmentId::Cardiology, nextPatient));
    assert(nextPatient == "BN001");

    // Taking a patient to the examination room does not change department load.
    assert(manager.departmentWaitingCount(DepartmentId::Cardiology) == 1);
    assert(manager.departmentLoad(DepartmentId::Cardiology) == 2);

    // Releasing a patient decreases the department load exactly once.
    assert(manager.releasePatient("BN001"));
    assert(!manager.releasePatient("BN001"));
    assert(manager.departmentLoad(DepartmentId::Cardiology) == 1);
    assert(manager.totalLoad() == 2);

    // Statistics report each department's waiting count and total load.
    const auto stats = manager.statistics();
    assert(stats[static_cast<std::size_t>(DepartmentId::Cardiology)].waitingCount == 1);
    assert(stats[static_cast<std::size_t>(DepartmentId::Cardiology)].totalLoad == 1);
    assert(stats[static_cast<std::size_t>(DepartmentId::Pediatrics)].totalLoad == 1);

    std::cout << "All DepartmentManager tests passed.\n";
    return 0;
}
