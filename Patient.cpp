#include "Patient.h"
#include <cctype>
// Vì ở file Patient.h, ta đã sử dụng template class CustomHashTable, 
//nên không cần triển khai lại các phương thức của nó ở đây. 
//Chỉ cần triển khai các phương thức của class Patient và PatientManager.
namespace clinic {

Patient::Patient(std::string patientId,
                 std::string fullName,
                 std::string cccd,
                 std::string dob,
                 std::string address)
    : patientId_(std::move(patientId)),
      fullName_(std::move(fullName)),
      cccd_(std::move(cccd)),
      dob_(std::move(dob)),
      address_(std::move(address)) {}

void Patient::setFullName(std::string fullName) {
    fullName_ = std::move(fullName);
}

void Patient::setCccd(std::string cccd) {
    cccd_ = std::move(cccd);
}

void Patient::setDob(std::string dob) {
    dob_ = std::move(dob);
}

void Patient::setAddress(std::string address) {
    address_ = std::move(address);
}

void Patient::print(std::ostream& os) const {
    os << "Patient[ID=" << patientId_
       << ", Name=" << fullName_
       << ", CCCD=" << (cccd_.empty() ? "(none)" : cccd_)
       << ", DOB=" << dob_
       << ", Address=" << address_ << "]";
}

// =================================================
// Triển khai các phương thức của class PatientManager
// =================================================

//Hàm này dự đoán số lượng bệnh nhân sẽ thêm vào với số lượng lớn
//Không có hàm này vẫn chạy được nhưng khi đo benchmark sẽ thấy tốc độ chậm hơn do phải resize vector và bảng băm nhiều lần.
//Tuy nhiên tốc độ trung bình vẫn là O(1) cho các thao tác thêm, tìm kiếm, xóa.
void PatientManager::reserve(std::size_t expectedCount) {
    patients_.reserve(expectedCount);
    idIndex_.reserve(expectedCount);
    cccdIndex_.reserve(expectedCount);
}

bool PatientManager::addPatient(const Patient& patient) {
    const std::string& id = patient.getPatientId();
    const std::string& cccd = patient.getCccd();

    if (!isValidPatientId(id) || idIndex_.contains(id)) {
        return false;
    }
    if (!isValidCccd(cccd) || (!cccd.empty() && cccdIndex_.contains(cccd))) {
        return false;
    }

    auto ptr = std::make_unique<Patient>(patient);
    Patient* raw = ptr.get();
    patients_.push_back(std::move(ptr));

    idIndex_.insert(id, raw);
    if (!cccd.empty()) {
        cccdIndex_.insert(cccd, raw);
    }
    return true;
}

Patient* PatientManager::findById(const std::string& patientId) {
    Patient** found = idIndex_.find(patientId);
    return found ? *found : nullptr;
}

const Patient* PatientManager::findById(const std::string& patientId) const {
    Patient* const* found = idIndex_.find(patientId);
    return found ? *found : nullptr;
}

Patient* PatientManager::findByCccd(const std::string& cccd) {
    if (cccd.empty()) return nullptr;
    Patient** found = cccdIndex_.find(cccd);
    return found ? *found : nullptr;
}

const Patient* PatientManager::findByCccd(const std::string& cccd) const {
    if (cccd.empty()) return nullptr;
    Patient* const* found = cccdIndex_.find(cccd);
    return found ? *found : nullptr;
}

bool PatientManager::containsId(const std::string& patientId) const {
    return idIndex_.contains(patientId);
}

bool PatientManager::containsCccd(const std::string& cccd) const {
    return !cccd.empty() && cccdIndex_.contains(cccd);
}

bool PatientManager::updatePatient(const std::string& patientId,
                                   const std::string& fullName,
                                   const std::string& newCccd,
                                   const std::string& dob,
                                   const std::string& address) {
    Patient* target = findById(patientId);
    if (!target) return false;
    if (fullName.empty()) return false;
    if (!isValidCccd(newCccd)) return false;
    const std::string& oldCccd = target->getCccd();
    if (newCccd != oldCccd && !newCccd.empty() && cccdIndex_.contains(newCccd)) {
        return false;
    }

    if (newCccd != oldCccd) {
        if (!oldCccd.empty()) cccdIndex_.remove(oldCccd);
        if (!newCccd.empty()) cccdIndex_.insert(newCccd, target);
        target->setCccd(newCccd);
    }

    target->setFullName(fullName);
    target->setDob(dob);
    target->setAddress(address);
    return true;
}

bool PatientManager::removePatient(const std::string& patientId) {
    Patient* target = findById(patientId);
    if (!target) return false;

    if (!target->getCccd().empty()) {
        cccdIndex_.remove(target->getCccd());
    }
    idIndex_.remove(patientId);

    for (std::size_t i = 0; i < patients_.size(); ++i) {
        if (patients_[i].get() == target) {
            patients_[i] = std::move(patients_.back());
            patients_.pop_back();
            break;
        }
    }
    return true;
}

bool PatientManager::isValidPatientId(const std::string& id) {
    // Phải bắt đầu bằng "BN" và theo sau là ít nhất 1 chữ số (ví dụ: BN001)
    if (id.size() < 3 || id[0] != 'B' || id[1] != 'N') return false;
    for (size_t i = 2; i < id.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(id[i]))) return false;
    }
    return true;
}

bool PatientManager::isValidCccd(const std::string& cccd) {
    // Cho phép rỗng (bệnh nhi chưa có CCCD)
    if (cccd.empty()) return true;
    // Nếu có nhập thì phải đúng 12 chữ số
    if (cccd.size() != 12) return false;
    for (char c : cccd) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

void PatientManager::clear() {
    idIndex_.clear();
    cccdIndex_.clear();
    patients_.clear();
}

}  // namespace clinic
