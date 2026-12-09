#pragma once

#include <string>

// ============================================================================
// 1. THONG TIN 1 BENH NHAN (9 cot giong trong file CSV)
// ============================================================================
struct PatientRecord {
    std::string patient_id;   // Ma benh nhan (vd: BN001)
    std::string full_name;    // Ho va ten
    std::string cccd;         // So CCCD
    std::string dob;          // Ngay sinh (YYYY-MM-DD)
    std::string address;      // Dia chi
    long long arrival_time = 0; // Thoi diem den kham (tinh bang giay - Unix time)
    int triage_level = 5;     // Muc uu tien: 1 (Nguy kich) -> 5 (Nhe)
    std::string department;   // Ten chuyen khoa
    std::string status;       // Trang thai: Dang doi / Dang kham / Da kham
};

// ============================================================================
// 2. KET QUA THONG KE CUA 1 CHUYEN KHOA
// ============================================================================
struct DepartmentStats {
    std::string department;   // Ten chuyen khoa
    int total = 0;            // Tong so benh nhan
    int waiting = 0;          // So ca Dang doi
    int in_progress = 0;      // So ca Dang kham
    int completed = 0;        // So ca Da kham
    int critical = 0;         // So ca khan cap (muc 1 hoac 2)
    double percent = 0.0;     // Ty le phan tram (%)
};

// ============================================================================
// 3. MANG DONG TU CAI DAT (Giong vector, tu mo rong khi day)
//    Luu y: Lop dung template bat buoc phai viet trong file .h
// ============================================================================
template <typename T>
class SimpleArray {
private:
    T* data = nullptr; // Con tro luu mang du lieu
    int len = 0;       // So phan tu dang co
    int cap = 0;       // Suc chua toi da hien tai

    // Tang kich thuoc mang khi bi day
    void grow(int newCap) {
        T* newData = new T[newCap];
        for (int i = 0; i < len; ++i) {
            newData[i] = data[i];
        }
        delete[] data;
        data = newData;
        cap = newCap;
    }

public:
    SimpleArray() = default;
    ~SimpleArray() { delete[] data; }

    // Sao chep mang an toan khi truyen hoac tra ve tu ham
    SimpleArray(const SimpleArray& other) {
        if (other.len > 0) {
            cap = len = other.len;
            data = new T[cap];
            for (int i = 0; i < len; ++i) data[i] = other.data[i];
        }
    }

    SimpleArray& operator=(const SimpleArray& other) {
        if (this == &other) return *this;
        delete[] data;
        data = nullptr;
        len = cap = 0;
        if (other.len > 0) {
            cap = len = other.len;
            data = new T[cap];
            for (int i = 0; i < len; ++i) data[i] = other.data[i];
        }
        return *this;
    }

    // Them 1 phan tu vao cuoi mang
    void push_back(const T& item) {
        if (len == cap) grow(cap == 0 ? 8 : cap * 2);
        data[len++] = item;
    }

    // Xoa 1 phan tu tai vi tri idx
    void erase(int idx) {
        if (idx < 0 || idx >= len) return;
        for (int i = idx; i + 1 < len; ++i) data[i] = data[i + 1];
        --len;
    }

    void clear() { len = 0; }
    int size() const { return len; }
    bool empty() const { return len == 0; }

    T& operator[](int idx) { return data[idx]; }
    const T& operator[](int idx) const { return data[idx]; }
};

// ============================================================================
// 4. LOP TIMEINDEX (Chi khai bao ten ham, code chi tiet nam o TimeIndex.cpp)
// ============================================================================
class TimeIndex {
private:
    SimpleArray<PatientRecord> records; // Danh sach benh nhan (luon sap xep tang dan)
    std::string csvPath;                // Ten file CSV dang lam viec

    // Cac ham ho tro noi bo
    static bool isBefore(const PatientRecord& a, const PatientRecord& b);
    static void mergeSort(SimpleArray<PatientRecord>& arr, PatientRecord* temp, int left, int right);
    static void addToStat(DepartmentStats& st, const PatientRecord& rec);

public:
    // A. Tim kiem nhi phan va tra cuu theo khoang thoi gian
    int lowerBound(long long target) const;
    int upperBound(long long target) const;
    SimpleArray<PatientRecord> queryByTimeRange(long long startTime, long long endTime) const;
    int countInRange(long long startTime, long long endTime) const;

    // B. Loc va thong ke theo 6 chuyen khoa
    SimpleArray<PatientRecord> filterByDepartment(long long startTime, long long endTime, const std::string& dept) const;
    SimpleArray<DepartmentStats> getDepartmentStats(long long startTime, long long endTime) const;
    SimpleArray<DepartmentStats> getAllDepartmentStats() const;

    // C. Doc, ghi va cap nhat file CSV
    bool loadFromCsv(const std::string& filepath);
    bool saveToCsv(const std::string& filepath = "") const;
    bool addRecord(const PatientRecord& rec, bool autoSave = true);
    bool updateStatus(const std::string& patientId, const std::string& newStatus, bool autoSave = true);
    bool removeRecord(const std::string& patientId, bool autoSave = true);

    // D. Cac ham tien ich xem thong tin va in bang
    int size() const;
    long long getMinTime() const;
    long long getMaxTime() const;
    static std::string formatTime(long long unixTs);
    static void printStats(const SimpleArray<DepartmentStats>& stats);
};
