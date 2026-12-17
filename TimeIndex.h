#pragma once

#include <string>

// ============================================================================
// 1. DU LIEU CO BAN (Model)
// ============================================================================

struct PatientRecord {
    std::string patient_id;     // Ma benh nhan (vd: BN001)
    std::string full_name;      // Ho va ten
    std::string cccd;           // So CCCD
    std::string dob;            // Ngay sinh (YYYY-MM-DD)
    std::string address;        // Dia chi
    long long arrival_time = 0; // Thoi diem den kham (Unix timestamp - tinh bang giay)
    int triage_level = 5;       // Muc uu tien: 1 (Nguy kich) -> 5 (Nhe)
    std::string department;     // Chuyen khoa
    std::string status;         // Trang thai: Dang doi / Dang kham / Da kham
};

struct DepartmentStats {
    std::string department;     // Ten chuyen khoa
    int total = 0;              // Tong so benh nhan
    int waiting = 0;            // So ca Dang doi
    int in_progress = 0;        // So ca Dang kham
    int completed = 0;          // So ca Da kham
    int critical = 0;           // So ca khan cap (muc 1 hoac 2)
    double percent = 0.0;       // Ty le phan tram (%)
};

// ============================================================================
// 2. CAU TRUC TU CAI DAT: MANG DONG SimpleArray<T>
// ============================================================================
template <typename T>
class SimpleArray {
private:
    T* data = nullptr;
    int len = 0;
    int cap = 0;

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

    void push_back(const T& item) {
        if (len == cap) grow(cap == 0 ? 8 : cap * 2);
        data[len++] = item;
    }

    void erase(int idx) {
        if (idx < 0 || idx >= len) return;
        for (int i = idx; i + 1 < len; ++i) data[i] = data[i + 1];
        --len;
    }

    void reserve(int newCap) {
        if (newCap > cap) grow(newCap);
    }

    void clear() { len = 0; }
    int size() const { return len; }
    bool empty() const { return len == 0; }

    T& operator[](int idx) { return data[idx]; }
    const T& operator[](int idx) const { return data[idx]; }
};

// ============================================================================
// 3. TANG 2 - DSA CORE: LOP TimeIndex
// ============================================================================
class TimeIndex {
private:
    SimpleArray<PatientRecord> records;

    static bool isBefore(const PatientRecord& a, const PatientRecord& b);
    static void mergeSort(SimpleArray<PatientRecord>& arr, PatientRecord* temp, int left, int right);
    static void addToStat(DepartmentStats& st, const PatientRecord& rec);
    int findIndexById(const std::string& patientId) const;

public:
    void buildFromRecords(const SimpleArray<PatientRecord>& inputList);
    const SimpleArray<PatientRecord>& getAllRecords() const;

    int lowerBound(long long target) const;
    int upperBound(long long target) const;
    SimpleArray<PatientRecord> queryByTimeRange(long long startTime, long long endTime) const;
    int countInRange(long long startTime, long long endTime) const;
    SimpleArray<PatientRecord> queryByTimeRangeNaive(long long startTime, long long endTime) const;

    SimpleArray<PatientRecord> filterByDepartment(long long startTime, long long endTime, const std::string& dept) const;
    SimpleArray<DepartmentStats> getDepartmentStats(long long startTime, long long endTime) const;
    SimpleArray<DepartmentStats> getAllDepartmentStats() const;

    bool addRecord(const PatientRecord& rec);
    bool updateStatus(const std::string& patientId, const std::string& newStatus);
    bool removeRecord(const std::string& patientId);

    int size() const;
    bool empty() const;
    long long getMinTime() const;
    long long getMaxTime() const;
};

// ============================================================================
// 4. TANG 3 - PERSISTENCE: LOP CsvStorage
// ============================================================================
class CsvStorage {
public:
    static bool loadFromCsv(const std::string& filepath, SimpleArray<PatientRecord>& outRecords);
    static bool saveToCsv(const std::string& filepath, const SimpleArray<PatientRecord>& records);
};