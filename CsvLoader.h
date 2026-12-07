#ifndef CLINIC_CSV_LOADER_H
#define CLINIC_CSV_LOADER_H

#include "Record.h"
#include <string>
#include <vector>

namespace clinic {

class CsvLoader {
public:
    // Nạp danh sách bản ghi từ file CSV (bỏ qua dòng tiêu đề nếu có)
    // Trả về danh sách ClinicRecord đã phân tách đủ 9 cột
    static std::vector<ClinicRecord> loadFromFile(const std::string& filePath, bool hasHeader = true);

    // Ghi toàn bộ danh sách bản ghi ra file CSV (ghi đè an toàn)
    static bool saveToFile(const std::string& filePath, const std::vector<ClinicRecord>& records, bool writeHeader = true);

private:
    // Hàm tiện ích tách 1 dòng CSV theo dấu phẩy (hỗ trợ trường có dấu ngoặc kép)
    static std::vector<std::string> parseCsvLine(const std::string& line);

    // Hàm tiện ích định dạng chuỗi khi ghi ra CSV (bọc ngoặc kép nếu chứa dấu phẩy)
    static std::string escapeCsvField(const std::string& field);
};

} // namespace clinic

#endif // CLINIC_CSV_LOADER_H