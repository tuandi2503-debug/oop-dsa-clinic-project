#ifndef CLINIC_SYSTEM_H
#define CLINIC_SYSTEM_H

// Tầng: Application / Facade (Điều phối & đồng bộ toàn bộ các module lõi của hệ thống phòng khám)
// Kết nối:
//   - PatientManager (Patient.h)          : Quản lý hồ sơ & tra cứu O(1) theo Mã BN / CCCD
//   - TimeIndex & CsvStorage (TimeIndex.h): Truy vấn khoảng thời gian O(log N + K), thống kê 8 khoa, lưu CSV
//   - IndexedQueue (IndexedQueue.h)       : Hàng đợi tiếp nhận ưu tiên + cập nhật triage đột xuất + Undo
//   - DepartmentManager (DepartmentManager.h): Hàng chờ FIFO 8 chuyên khoa & theo dõi tải khoa
//   - VisitTracker (VisitStatus.h)        : Vòng đời trạng thái (Đang đợi -> Đang khám -> Đã khám) + ca xong gần đây

#include "DepartmentManager.h"
#include "IndexedQueue.h"
#include "Patient.h"
#include "SystemClock.h"
#include "TimeIndex.h"
#include "VisitStatus.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class ClinicSystem {
public:
    explicit ClinicSystem(std::size_t recentCompletedCapacity = 15,
                          std::size_t undoLimit = 1000);

    ClinicSystem(const ClinicSystem&) = delete;
    ClinicSystem& operator=(const ClinicSystem&) = delete;

    // 1. Nạp & lưu dữ liệu CSV
    bool loadFromCsv(const std::string& filepath, std::string& errorMsg);
    bool saveToCsv(const std::string& filepath = "") const;
    const std::string& currentCsvPath() const { return csvPath_; }

    // 2. Quản lý hồ sơ bệnh nhân (PatientManager + đồng bộ các module)
    bool registerNewPatient(PatientRecord rec, std::string& errorMsg, bool autoSave = true);

    const clinic::Patient* findPatientById(const std::string& patientId) const;
    const clinic::Patient* findPatientByCccd(const std::string& cccd) const;
    bool getPatientRecord(const std::string& patientId, PatientRecord& out) const;

    bool updatePatientInfo(const std::string& patientId,
                           const std::string& fullName,
                           const std::string& newCccd,
                           const std::string& dob,
                           const std::string& address,
                           std::string& errorMsg,
                           bool autoSave = true);

    bool removePatient(const std::string& patientId, std::string& errorMsg, bool autoSave = true);

    // 3. Hàng đợi tiếp nhận ưu tiên, cập nhật triage đột xuất & Undo (IndexedQueue)
    std::vector<PatientRecord> getTopWaiting(std::size_t limit) const;

    bool updateWaitingTriage(const std::string& patientId,
                             int newLevel,
                             std::string& errorMsg,
                             bool autoSave = true);

    bool undoLastTriageUpdate(UndoRecord& undone,
                              std::string& errorMsg,
                              bool autoSave = true);

    // 4. Điều phối chuyên khoa & vòng đời khám bệnh (DepartmentManager + VisitTracker)
    bool dispatchNextFromReception(QueueEntry& dispatched,
                                   DepartmentId& targetDept,
                                   std::string& errorMsg);

    bool startNextExamInDepartment(DepartmentId deptId,
                                   std::string& patientId,
                                   std::string& errorMsg,
                                   bool autoSave = true);

    bool finishExamination(const std::string& patientId,
                           std::string& errorMsg,
                           bool autoSave = true);

    // 5. Truy cập đọc các module con để hiển thị báo cáo / thống kê
    const clinic::PatientManager& patientManager() const { return patientManager_; }
    const TimeIndex& timeIndex() const { return timeIndex_; }
    const IndexedQueue& receptionQueue() const { return receptionQueue_; }
    const DepartmentManager& departmentManager() const { return deptManager_; }
    const clinic::VisitTracker& visitTracker() const { return *visitTracker_; }
    long long currentTimestamp() const { return static_cast<long long>(clock_.now()); }

private:
    bool syncTimeIndexRecord(const PatientRecord& updated);
    void rebuildVisitTrackerFromTimeIndex();

    clinic::SystemClock clock_;
    std::size_t recentCapacity_;
    std::string csvPath_;

    clinic::PatientManager patientManager_;
    TimeIndex timeIndex_;
    IndexedQueue receptionQueue_;
    DepartmentManager deptManager_;
    std::unique_ptr<clinic::VisitTracker> visitTracker_;
};

#endif // CLINIC_SYSTEM_H