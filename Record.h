#ifndef CLINIC_RECORD_H
#define CLINIC_RECORD_H

#include <string>

namespace clinic {

// Cấu trúc ánh xạ đúng 9 cột của file CSV
struct ClinicRecord {
    std::string patient_id;     // Cột 1: Mã bệnh nhân (VD: BN000124)
    std::string full_name;      // Cột 2: Họ và tên
    std::string cccd;           // Cột 3: Số CCCD
    std::string dob;            // Cột 4: Ngày tháng năm sinh
    std::string address;        // Cột 5: Địa chỉ
    long long arrival_time;     // Cột 6: Thời điểm tiếp nhận (Unix timestamp)
    int triage_level;           // Cột 7: Mức độ khẩn cấp (1 -> 5)
    std::string department;     // Cột 8: Chuyên khoa tiếp nhận
    std::string status;         // Cột 9: Trạng thái (Đang đợi, Đang khám, Đã khám)
};

} // namespace clinic

#endif // CLINIC_RECORD_H