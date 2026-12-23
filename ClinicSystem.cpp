#include "ClinicSystem.h"
#include "WaitingQueue.h"

#include <algorithm>
#include <exception>
#include <utility>

ClinicSystem::ClinicSystem(std::size_t recentCompletedCapacity, std::size_t undoLimit)
    : clock_(),
      recentCapacity_(recentCompletedCapacity > 0 ? recentCompletedCapacity : 15),
      receptionQueue_(1024, undoLimit),
      deptManager_(),
      visitTracker_(std::make_unique<clinic::VisitTracker>(clock_, recentCapacity_)) {}

bool ClinicSystem::loadFromCsv(const std::string& filepath, std::string& errorMsg) {
    SimpleArray<PatientRecord> raw;
    if (!CsvStorage::loadFromCsv(filepath, raw)) {
        errorMsg = "Không mở được file CSV: " + filepath;
        return false;
    }

    // Dựng lại toàn bộ các module trên RAM từ dữ liệu CSV
    patientManager_.clear();
    patientManager_.reserve(static_cast<std::size_t>(raw.size()) + 16);
    receptionQueue_.clear();
    deptManager_ = DepartmentManager();
    visitTracker_ = std::make_unique<clinic::VisitTracker>(clock_, recentCapacity_);

    SimpleArray<PatientRecord> validRecords;
    validRecords.reserve(raw.size());

    for (int i = 0; i < raw.size(); ++i) {
        PatientRecord rec = raw[i];
        if (rec.patient_id.empty()) continue;

        auto deptOpt = parseDepartmentId(rec.department);
        if (!deptOpt.has_value()) continue;
        rec.department = departmentName(*deptOpt);

        auto statusOpt = clinic::parseVisitStatus(rec.status);
        clinic::VisitStatus visitStatus = statusOpt.value_or(clinic::VisitStatus::Waiting);
        rec.status = clinic::toLabel(visitStatus);

        if (rec.triage_level < 1) rec.triage_level = 1;
        if (rec.triage_level > 5) rec.triage_level = 5;

        clinic::Patient patient(rec.patient_id, rec.full_name, rec.cccd, rec.dob, rec.address);
        if (!patientManager_.addPatient(patient)) {
            continue; // Bỏ qua nếu trùng patient_id hoặc cccd
        }

        try {
            visitTracker_->restoreVisit(
                clinic::VisitLifecycle::restore(rec.patient_id, rec.department, visitStatus)
            );
        } catch (const std::exception&) {
            patientManager_.removePatient(rec.patient_id);
            continue;
        }

        if (visitStatus == clinic::VisitStatus::Waiting) {
            receptionQueue_.push(rec.patient_id, rec.triage_level, rec.arrival_time);
        } else if (visitStatus == clinic::VisitStatus::InExam) {
            // Bệnh nhân đang khám sẵn trong phòng: tính vào totalLoad của khoa, không nằm ở hàng chờ sảnh khoa
            if (deptManager_.transferFromReception(rec.patient_id, *deptOpt)) {
                std::string movedOut;
                deptManager_.takeNextForExamination(*deptOpt, movedOut);
            }
        }

        validRecords.push_back(rec);
    }

    timeIndex_.buildFromRecords(validRecords);
    csvPath_ = filepath;
    return true;
}

bool ClinicSystem::saveToCsv(const std::string& filepath) const {
    const std::string target = filepath.empty() ? csvPath_ : filepath;
    if (target.empty()) return false;
    return CsvStorage::saveToCsv(target, timeIndex_.getAllRecords());
}

bool ClinicSystem::registerNewPatient(PatientRecord rec, std::string& errorMsg, bool autoSave) {
    if (rec.patient_id.empty()) {
        errorMsg = "Mã bệnh nhân không được để trống.";
        return false;
    }
    if (rec.full_name.empty()) {
        errorMsg = "Họ tên bệnh nhân không được để trống.";
        return false;
    }
    if (rec.triage_level < 1 || rec.triage_level > 5) {
        errorMsg = "Mức ưu tiên (triage) phải nằm trong khoảng 1..5.";
        return false;
    }

    auto deptOpt = parseDepartmentId(rec.department);
    if (!deptOpt.has_value()) {
        errorMsg = "Chuyên khoa không hợp lệ: " + rec.department;
        return false;
    }
    rec.department = departmentName(*deptOpt);
    rec.status = clinic::toLabel(clinic::VisitStatus::Waiting);
    if (rec.arrival_time <= 0) {
        rec.arrival_time = currentTimestamp();
    }

    if (patientManager_.containsId(rec.patient_id)) {
        errorMsg = "Mã bệnh nhân đã tồn tại: " + rec.patient_id;
        return false;
    }
    if (!rec.cccd.empty() && patientManager_.containsCccd(rec.cccd)) {
        errorMsg = "Số CCCD đã tồn tại trong hệ thống: " + rec.cccd;
        return false;
    }

    clinic::Patient patient(rec.patient_id, rec.full_name, rec.cccd, rec.dob, rec.address);
    if (!patientManager_.addPatient(patient)) {
        errorMsg = "Không thể thêm bệnh nhân vào PatientManager.";
        return false;
    }

    if (!timeIndex_.addRecord(rec)) {
        patientManager_.removePatient(rec.patient_id);
        errorMsg = "Không thể thêm bản ghi vào TimeIndex.";
        return false;
    }

    try {
        visitTracker_->registerVisit(rec.patient_id, rec.department);
    } catch (const std::exception& ex) {
        timeIndex_.removeRecord(rec.patient_id);
        patientManager_.removePatient(rec.patient_id);
        errorMsg = std::string("Lỗi đăng ký lượt khám: ") + ex.what();
        return false;
    }

    if (!receptionQueue_.push(rec.patient_id, rec.triage_level, rec.arrival_time)) {
        timeIndex_.removeRecord(rec.patient_id);
        patientManager_.removePatient(rec.patient_id);
        rebuildVisitTrackerFromTimeIndex();
        errorMsg = "Không thể đưa bệnh nhân vào hàng đợi ưu tiên.";
        return false;
    }

    if (autoSave && !csvPath_.empty()) {
        saveToCsv(csvPath_);
    }
    return true;
}

const clinic::Patient* ClinicSystem::findPatientById(const std::string& patientId) const {
    return patientManager_.findById(patientId);
}

const clinic::Patient* ClinicSystem::findPatientByCccd(const std::string& cccd) const {
    return patientManager_.findByCccd(cccd);
}

bool ClinicSystem::getPatientRecord(const std::string& patientId, PatientRecord& out) const {
    const auto& all = timeIndex_.getAllRecords();
    for (int i = 0; i < all.size(); ++i) {
        if (all[i].patient_id == patientId) {
            out = all[i];
            return true;
        }
    }
    return false;
}

bool ClinicSystem::syncTimeIndexRecord(const PatientRecord& updated) {
    if (!timeIndex_.removeRecord(updated.patient_id)) {
        return false;
    }
    return timeIndex_.addRecord(updated);
}

void ClinicSystem::rebuildVisitTrackerFromTimeIndex() {
    visitTracker_ = std::make_unique<clinic::VisitTracker>(clock_, recentCapacity_);
    const auto& all = timeIndex_.getAllRecords();
    for (int i = 0; i < all.size(); ++i) {
        const auto st = clinic::parseVisitStatus(all[i].status).value_or(clinic::VisitStatus::Waiting);
        visitTracker_->restoreVisit(
            clinic::VisitLifecycle::restore(all[i].patient_id, all[i].department, st)
        );
    }
}

bool ClinicSystem::updatePatientInfo(const std::string& patientId,
                                     const std::string& fullName,
                                     const std::string& newCccd,
                                     const std::string& dob,
                                     const std::string& address,
                                     std::string& errorMsg,
                                     bool autoSave) {
    if (!patientManager_.containsId(patientId)) {
        errorMsg = "Không tìm thấy bệnh nhân có mã: " + patientId;
        return false;
    }
    if (!patientManager_.updatePatient(patientId, fullName, newCccd, dob, address)) {
        errorMsg = "Cập nhật thất bại (số CCCD mới có thể đã bị trùng với bệnh nhân khác).";
        return false;
    }

    PatientRecord rec;
    if (getPatientRecord(patientId, rec)) {
        rec.full_name = fullName;
        rec.cccd = newCccd;
        rec.dob = dob;
        rec.address = address;
        syncTimeIndexRecord(rec);
    }

    if (autoSave && !csvPath_.empty()) {
        saveToCsv(csvPath_);
    }
    return true;
}

bool ClinicSystem::removePatient(const std::string& patientId, std::string& errorMsg, bool autoSave) {
    if (!patientManager_.containsId(patientId)) {
        errorMsg = "Không tìm thấy bệnh nhân có mã: " + patientId;
        return false;
    }

    receptionQueue_.remove(patientId);
    deptManager_.releasePatient(patientId);
    patientManager_.removePatient(patientId);
    timeIndex_.removeRecord(patientId);
    rebuildVisitTrackerFromTimeIndex();

    if (autoSave && !csvPath_.empty()) {
        saveToCsv(csvPath_);
    }
    return true;
}

std::vector<PatientRecord> ClinicSystem::getTopWaiting(std::size_t limit) const {
    std::vector<PatientRecord> result;
    if (limit == 0 || receptionQueue_.empty()) return result;

    // Dựng Min-Heap bằng thuật toán Floyd O(N) rồi chỉ rút top k: O(N + k log N)
    // (thay cho copySorted dùng std::sort O(N log N))
    const std::size_t n = receptionQueue_.size();
    std::vector<WaitingEntry> wEntries;
    wEntries.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        const QueueEntry& qe = receptionQueue_.at(i);
        WaitingEntry we;
        we.patient_id = qe.patientId;
        we.triage_level = qe.triageLevel;
        we.arrival_time = qe.arrivalTime;
        we.sequence = static_cast<uint64_t>(qe.seq);
        wEntries.push_back(std::move(we));
    }

    WaitingQueue wq(n);
    wq.buildHeap(wEntries, true); // giữ nguyên seq gốc để đảm bảo đúng thứ tự FIFO
    // Rút trực tiếp bằng extractMin() trên wq tạm (tránh copy heap thêm 1 lần như getTopK)
    const std::size_t count = std::min(limit, wq.size());
    result.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const WaitingEntry entry = wq.extractMin();
        PatientRecord rec;
        if (getPatientRecord(entry.patient_id, rec)) {
            rec.triage_level = entry.triage_level;
            result.push_back(std::move(rec));
        } else {
            PatientRecord fallback;
            fallback.patient_id = entry.patient_id;
            fallback.triage_level = entry.triage_level;
            fallback.arrival_time = entry.arrival_time;
            fallback.status = clinic::toLabel(clinic::VisitStatus::Waiting);
            result.push_back(std::move(fallback));
        }
    }
    return result;
}

bool ClinicSystem::updateWaitingTriage(const std::string& patientId,
                                       int newLevel,
                                       std::string& errorMsg,
                                       bool autoSave) {
    if (newLevel < 1 || newLevel > 5) {
        errorMsg = "Mức ưu tiên (triage) phải nằm trong khoảng 1..5.";
        return false;
    }
    if (!receptionQueue_.contains(patientId)) {
        errorMsg = "Bệnh nhân không nằm trong hàng đợi tiếp nhận (có thể đã điều phối hoặc đã khám).";
        return false;
    }
    if (!receptionQueue_.updateTriage(patientId, newLevel)) {
        errorMsg = "Mức ưu tiên mới giống mức hiện tại nên không thay đổi.";
        return false;
    }

    PatientRecord rec;
    if (getPatientRecord(patientId, rec)) {
        rec.triage_level = newLevel;
        syncTimeIndexRecord(rec);
    }

    if (autoSave && !csvPath_.empty()) {
        saveToCsv(csvPath_);
    }
    return true;
}

bool ClinicSystem::undoLastTriageUpdate(UndoRecord& undone,
                                        std::string& errorMsg,
                                        bool autoSave) {
    if (!receptionQueue_.undo(&undone)) {
        errorMsg = "Không còn thao tác cập nhật triage hợp lệ nào để hoàn tác.";
        return false;
    }

    PatientRecord rec;
    if (getPatientRecord(undone.patientId, rec)) {
        rec.triage_level = undone.oldTriage;
        syncTimeIndexRecord(rec);
    }

    if (autoSave && !csvPath_.empty()) {
        saveToCsv(csvPath_);
    }
    return true;
}

bool ClinicSystem::dispatchNextFromReception(QueueEntry& dispatched,
                                             DepartmentId& targetDept,
                                             std::string& errorMsg) {
    if (!receptionQueue_.pop(dispatched)) {
        errorMsg = "Hàng đợi tiếp nhận hiện đang trống.";
        return false;
    }

    const clinic::VisitLifecycle* visit = visitTracker_->find(dispatched.patientId);
    if (!visit) {
        errorMsg = "Không tìm thấy hồ sơ lượt khám của bệnh nhân: " + dispatched.patientId;
        return false;
    }

    auto deptOpt = parseDepartmentId(visit->department());
    if (!deptOpt.has_value()) {
        receptionQueue_.push(dispatched.patientId, dispatched.triageLevel, dispatched.arrivalTime);
        errorMsg = "Chuyên khoa không hợp lệ: " + visit->department();
        return false;
    }

    targetDept = *deptOpt;
    if (!deptManager_.transferFromReception(dispatched.patientId, targetDept)) {
        receptionQueue_.push(dispatched.patientId, dispatched.triageLevel, dispatched.arrivalTime);
        errorMsg = "Không thể chuyển bệnh nhân sang chuyên khoa (có thể đã được phân khoa).";
        return false;
    }

    return true;
}

bool ClinicSystem::startNextExamInDepartment(DepartmentId deptId,
                                             std::string& patientId,
                                             std::string& errorMsg,
                                             bool autoSave) {
    if (!deptManager_.takeNextForExamination(deptId, patientId)) {
        errorMsg = std::string("Hàng chờ tại khoa ") + departmentName(deptId) +
                   " đang trống. Hãy điều phối bệnh nhân từ hàng đợi tiếp nhận trước.";
        return false;
    }

    try {
        visitTracker_->startExam(patientId);
    } catch (const std::exception& ex) {
        deptManager_.releasePatient(patientId);
        errorMsg = std::string("Không thể bắt đầu khám: ") + ex.what();
        return false;
    }

    timeIndex_.updateStatus(patientId, clinic::toLabel(clinic::VisitStatus::InExam));

    if (autoSave && !csvPath_.empty()) {
        saveToCsv(csvPath_);
    }
    return true;
}

bool ClinicSystem::finishExamination(const std::string& patientId,
                                     std::string& errorMsg,
                                     bool autoSave) {
    try {
        visitTracker_->finishExam(patientId);
    } catch (const std::exception& ex) {
        errorMsg = std::string("Không thể hoàn tất khám: ") + ex.what();
        return false;
    }

    deptManager_.releasePatient(patientId);
    timeIndex_.updateStatus(patientId, clinic::toLabel(clinic::VisitStatus::Done));

    if (autoSave && !csvPath_.empty()) {
        saveToCsv(csvPath_);
    }
    return true;
}