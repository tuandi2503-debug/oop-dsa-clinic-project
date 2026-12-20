#include "CsvLoader.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iostream>

namespace clinic {

std::vector<ClinicRecord> CsvLoader::loadFromFile(const std::string& filePath, bool hasHeader) {
    // RAII: std::ifstream tự động đóng file khi ra khỏi phạm vi hàm, kể cả khi có ngoại lệ
    std::ifstream file(filePath);
    if (!file.is_open()) {
        throw std::runtime_error("Khong the mo file CSV de doc: " + filePath);
    }

    std::vector<ClinicRecord> records;
    std::string line;
    size_t lineNumber = 0;

    if (hasHeader && std::getline(file, line)) {
        ++lineNumber;
    }

    while (std::getline(file, line)) {
        ++lineNumber;
        if (line.empty()) {
            continue;
        }

        // Loại bỏ ký tự '\r' nếu file được tạo trên Windows (CRLF)
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        std::vector<std::string> cols = parseCsvLine(line);
        if (cols.size() < 9) {
            std::cerr << "[Canh bao] Dong " << lineNumber << " thieu cot (" << cols.size() << "/9), bo qua.\n";
            continue;
        }

        try {
            ClinicRecord rec;
            rec.patient_id   = cols[0];
            rec.full_name    = cols[1];
            rec.cccd         = cols[2];
            rec.dob          = cols[3];
            rec.address      = cols[4];
            rec.arrival_time = std::stoll(cols[5]);
            rec.triage_level = std::stoi(cols[6]);
            rec.department   = cols[7];
            rec.status       = cols[8];

            records.push_back(std::move(rec));
        } catch (const std::exception& e) {
            std::cerr << "[Canh bao] Loi dinh dang so tai dong " << lineNumber << ": " << e.what() << "\n";
        }
    }

    return records;
}

bool CsvLoader::saveToFile(const std::string& filePath, const std::vector<ClinicRecord>& records, bool writeHeader) {
    std::ofstream file(filePath);
    if (!file.is_open()) {
        return false;
    }

    if (writeHeader) {
        file << "patient_id,full_name,cccd,dob,address,arrival_time,triage_level,department,status\n";
    }

    for (const auto& rec : records) {
        file << escapeCsvField(rec.patient_id) << ','
             << escapeCsvField(rec.full_name) << ','
             << escapeCsvField(rec.cccd) << ','
             << escapeCsvField(rec.dob) << ','
             << escapeCsvField(rec.address) << ','
             << rec.arrival_time << ','
             << rec.triage_level << ','
             << escapeCsvField(rec.department) << ','
             << escapeCsvField(rec.status) << '\n';
    }

    return file.good();
}

std::vector<std::string> CsvLoader::parseCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string currentField;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                currentField += '"';
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        } else if (c == ',' && !inQuotes) {
            fields.push_back(currentField);
            currentField.clear();
        } else {
            currentField += c;
        }
    }
    fields.push_back(currentField);
    return fields;
}

std::string CsvLoader::escapeCsvField(const std::string& field) {
    bool needsQuotes = (field.find(',') != std::string::npos ||
                        field.find('"') != std::string::npos ||
                        field.find('\n') != std::string::npos);
    if (!needsQuotes) {
        return field;
    }

    std::string escaped = "\"";
    for (char c : field) {
        if (c == '"') {
            escaped += "\"\"";
        } else {
            escaped += c;
        }
    }
    escaped += "\"";
    return escaped;
}

} // namespace clinic