#pragma once
#include <string>

struct PatientRecord {
    std::string patient_id;     // "BN" + 6 chu so (luu chu hoa)
    std::string full_name;
    std::string cccd;           // 12 chu so
    std::string dob;            // YYYY-MM-DD (1900-2026)
    std::string address;
    long long arrival_time = 0; // Unix timestamp (giay, UTC+7)
    int triage_level = 5;       // 1 (Nguy kich) -> 5 (Nhe)
    std::string department;     // 1 trong 8 khoa chuan
    std::string status;         // Đang đợi / Đang khám / Đã khám
};

struct DepartmentStats {
    std::string department;
    int total = 0, waiting = 0, in_progress = 0, completed = 0, critical = 0;
    double percent = 0.0;
};

// Mang dong tu cai dat
template <typename T>
class SimpleArray {
    T* data = nullptr;
    int len = 0, cap = 0;

    void grow(int newCap) {
        T* next = new T[newCap];
        for (int i = 0; i < len; ++i) next[i] = data[i];
        delete[] data;
        data = next;
        cap = newCap;
    }

public:
    SimpleArray() = default;
    ~SimpleArray() { delete[] data; }

    SimpleArray(const SimpleArray& o) {
        if (o.len == 0) return;
        cap = len = o.len;
        data = new T[cap];
        for (int i = 0; i < len; ++i) data[i] = o.data[i];
    }

    SimpleArray& operator=(const SimpleArray& o) {
        if (this == &o) return *this;
        T* next = o.len > 0 ? new T[o.len] : nullptr;
        for (int i = 0; i < o.len; ++i) next[i] = o.data[i];
        delete[] data;
        data = next;
        len = cap = o.len;
        return *this;
    }

    void push_back(const T& x) {
        if (len == cap) grow(cap == 0 ? 8 : cap * 2);
        data[len++] = x;
    }

    void erase(int idx) {
        if (idx < 0 || idx >= len) return;
        for (int i = idx; i + 1 < len; ++i) data[i] = data[i + 1];
        --len;
    }

    void clear() { len = 0; }
    int size() const { return len; }
    bool empty() const { return len == 0; }
    T& operator[](int i) { return data[i]; }
    const T& operator[](int i) const { return data[i]; }
};

// Danh sach benh nhan sap xep theo (arrival_time, patient_id)
class TimeIndex {
    SimpleArray<PatientRecord> records;

    static bool isBefore(const PatientRecord& a, const PatientRecord& b);
    static void mergeSort(SimpleArray<PatientRecord>& arr, PatientRecord* tmp, int l, int r);
    int findById(const std::string& id) const;

public:
    static std::string toUpperId(const std::string& id);
    static int deptCount();
    static const char* deptName(int index); // index: 0..7
    static bool normalizeDept(const std::string& in, std::string& out);
    static bool normalizeStatus(const std::string& in, std::string& out);

    static bool isSafeText(const std::string& s);
    static bool isValidCccd(const std::string& s);
    static bool validateId(const std::string& id, std::string& err);
    // Nhap ngay bang so va dau cach (vd: "28 5 1999" hoac "1999 5 28")
    static bool parseDate(const std::string& in, const char* label,
                          std::string& outIso, long long& outTs, std::string& err);
    static bool validateRecord(const PatientRecord& r, std::string& err);

    bool existsById(const std::string& id) const { return findById(id) != -1; }
    bool existsByCccd(const std::string& cccd) const;
    bool getStatus(const std::string& id, std::string& outStatus) const;

    void buildFromRecords(const SimpleArray<PatientRecord>& list);
    const SimpleArray<PatientRecord>& getAllRecords() const { return records; }
    SimpleArray<DepartmentStats> getAllDepartmentStats() const;

    bool addRecord(const PatientRecord& rec, std::string& err);
    bool updateStatus(const std::string& id, const std::string& newStatus, bool& changed, std::string& err);
    bool removeRecord(const std::string& id, std::string& err);

    int size() const { return records.size(); }
    bool empty() const { return records.empty(); }
};

// Doc/ghi file CSV
class CsvStorage {
public:
    static bool loadFromCsv(const std::string& path, SimpleArray<PatientRecord>& out);
    static bool saveToCsv(const std::string& path, const SimpleArray<PatientRecord>& list);
};
