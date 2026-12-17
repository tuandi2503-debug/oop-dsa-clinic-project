#include "DepartmentManager.h"

#include <cassert>
#include <iostream>
#include <string>

int main() {
    DepartmentManager manager;

    // Constructor establishes the eight valid departments.
    assert(manager.statistics().size() == 8);
    assert(manager.statistics().size() == departmentCount);
    assert(manager.totalLoad() == 0);

    // Verify parseDepartmentId for accented (CSV) and unaccented names.
    assert(parseDepartmentId("Cấp cứu") == DepartmentId::Emergency);
    assert(parseDepartmentId("Cap cuu") == DepartmentId::Emergency);
    assert(parseDepartmentId("Răng Hàm Mặt") == DepartmentId::Dentistry);
    assert(parseDepartmentId("Tai Mũi Họng") == DepartmentId::ENT);
    assert(!parseDepartmentId("Khoa khong ton tai").has_value());

    // Valid transfer from reception queue to clinic departments (including Dentistry & ENT).
    assert(manager.transferFromReception("BN001", DepartmentId::Cardiology));
    assert(manager.transferFromReception("BN002", DepartmentId::Cardiology));
    assert(manager.transferFromReception("BN003", DepartmentId::Pediatrics));
    assert(manager.transferFromReception("BN004", DepartmentId::Dentistry));
    assert(manager.transferFromReception("BN005", DepartmentId::ENT));

    assert(manager.departmentLoad(DepartmentId::Cardiology) == 2);
    assert(manager.departmentWaitingCount(DepartmentId::Cardiology) == 2);
    assert(manager.departmentLoad(DepartmentId::Dentistry) == 1);
    assert(manager.departmentLoad(DepartmentId::ENT) == 1);
    assert(manager.totalLoad() == 5);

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
    assert(manager.totalLoad() == 4);

    // Statistics report each department's waiting count, total load, and accented name.
    const auto stats = manager.statistics();
    assert(stats[static_cast<std::size_t>(DepartmentId::Cardiology)].name == "Tim mạch");
    assert(stats[static_cast<std::size_t>(DepartmentId::Cardiology)].waitingCount == 1);
    assert(stats[static_cast<std::size_t>(DepartmentId::Cardiology)].totalLoad == 1);
    assert(stats[static_cast<std::size_t>(DepartmentId::Dentistry)].name == "Răng Hàm Mặt");
    assert(stats[static_cast<std::size_t>(DepartmentId::Dentistry)].totalLoad == 1);
    assert(stats[static_cast<std::size_t>(DepartmentId::ENT)].name == "Tai Mũi Họng");
    assert(stats[static_cast<std::size_t>(DepartmentId::ENT)].totalLoad == 1);

    std::cout << "All DepartmentManager tests passed (8 departments).\n";
    return 0;
}