#include "TimeIndex.h"

#include <fstream>
#include <sstream>

using namespace std;

// ============================================================================
// PHAN 1: CAC HAM HO TRO NOI BO CUA TimeIndex (TANG DSA CORE)
// ============================================================================

// So sanh 2 benh nhan: ai den truoc xep truoc (trung gio thi xep theo ma BN)
bool TimeIndex::isBefore(const PatientRecord& a, const PatientRecord& b) {
    if (a.arrival_time != b.arrival_time)
        return a.arrival_time < b.arrival_time;
    return a.patient_id < b.patient_id;
}

// Thuat toan Merge Sort (Chia de tri) - Do phuc tap thoi gian O(N log N), bo nho O(N)
void TimeIndex::mergeSort(SimpleArray<PatientRecord>& arr, PatientRecord* temp, int left, int right) {
    if (right - left <= 1) return; // Mang con 0 hoac 1 phan tu da duoc sap xep

    int mid = left + (right - left) / 2;
    mergeSort(arr, temp, left, mid);  // Sap xep nua trai
    mergeSort(arr, temp, mid, right); // Sap xep nua phai

    // Gop 2 nua da sap xep vao mang tam temp
    int i = left, j = mid, k = left;
    while (i < mid && j < right) {
        if (isBefore(arr[i], arr[j])) temp[k++] = arr[i++];
        else                          temp[k++] = arr[j++];
    }
    while (i < mid)   temp[k++] = arr[i++];
    while (j < right) temp[k++] = arr[j++];

    // Chep ket qua nguoc ve mang chinh
    for (int idx = left; idx < right; ++idx) {
        arr[idx] = temp[idx];
    }
}

// Cong don 1 benh nhan vao bang thong ke cua chuyen khoa
void TimeIndex::addToStat(DepartmentStats& st, const PatientRecord& rec) {
    st.total++;
    if (rec.status == "Dang doi")       st.waiting++;
    else if (rec.status == "Dang kham") st.in_progress++;
    else if (rec.status == "Da kham")   st.completed++;

    if (rec.triage_level <= 2)          st.critical++;
}

// Tim vi tri benh nhan theo ma ID (dung cho kiem tra trung, sua, xoa)
int TimeIndex::findIndexById(const string& patientId) const {
    for (int i = 0; i < records.size(); ++i) {
        if (records[i].patient_id == patientId) return i;
    }
    return -1;
}

// ============================================================================
// PHAN 2: CAC HAM CONG KHAI CUA TimeIndex (TANG DSA CORE)
// ============================================================================

// Nap du lieu tho vao DSA Core va sap xep hang loat (bulk load) O(N log N)
void TimeIndex::buildFromRecords(const SimpleArray<PatientRecord>& inputList) {
    records = inputList;
    if (records.size() > 1) {
        PatientRecord* temp = new PatientRecord[records.size()];
        mergeSort(records, temp, 0, records.size());
        delete[] temp;
    }
}

const SimpleArray<PatientRecord>& TimeIndex::getAllRecords() const {
    return records;
}

// Tim vi tri DAU TIEN co arrival_time >= target: O(log N)
int TimeIndex::lowerBound(long long target) const {
    int lo = 0, hi = records.size();
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (records[mid].arrival_time < target) lo = mid + 1;
        else                                    hi = mid;
    }
    return lo;
}

// Tim vi tri DAU TIEN co arrival_time > target: O(log N)
int TimeIndex::upperBound(long long target) const {
    int lo = 0, hi = records.size();
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (records[mid].arrival_time <= target) lo = mid + 1;
        else                                     hi = mid;
    }
    return lo;
}

// Tra cuu khoang thoi gian [startTime, endTime] bang Binary Search: O(log N + K)
SimpleArray<PatientRecord> TimeIndex::queryByTimeRange(long long startTime, long long endTime) const {
    SimpleArray<PatientRecord> result;
    if (startTime > endTime || records.empty()) return result;

    int left = lowerBound(startTime);
    int right = upperBound(endTime);
    if (right > left) result.reserve(right - left);

    for (int i = left; i < right; ++i) {
        result.push_back(records[i]);
    }
    return result;
}

// Dem nhanh so ca kham trong [startTime, endTime]: O(log N)
int TimeIndex::countInRange(long long startTime, long long endTime) const {
    if (startTime > endTime || records.empty()) return 0;
    return upperBound(endTime) - lowerBound(startTime);
}

// Quet tuyen tinh O(N) - CHI dung lam moc doi chung khi do hieu nang
SimpleArray<PatientRecord> TimeIndex::queryByTimeRangeNaive(long long startTime, long long endTime) const {
    SimpleArray<PatientRecord> result;
    if (startTime > endTime || records.empty()) return result;

    for (int i = 0; i < records.size(); ++i) {
        if (records[i].arrival_time >= startTime && records[i].arrival_time <= endTime) {
            result.push_back(records[i]);
        }
    }
    return result;
}

// Loc benh nhan theo 1 chuyen khoa trong khoang [startTime, endTime]: O(log N + K)
SimpleArray<PatientRecord> TimeIndex::filterByDepartment(long long startTime,
                                                         long long endTime,
                                                         const string& dept) const {
    SimpleArray<PatientRecord> result;
    if (startTime > endTime || records.empty() || dept.empty()) return result;

    int left = lowerBound(startTime);
    int right = upperBound(endTime);
    for (int i = left; i < right; ++i) {
        if (records[i].department == dept) {
            result.push_back(records[i]);
        }
    }
    return result;
}

// Thong ke 6 chuyen khoa chinh trong khoang [startTime, endTime]: O(log N + K)
SimpleArray<DepartmentStats> TimeIndex::getDepartmentStats(long long startTime, long long endTime) const {
    const string coreDepts[6] = {
        "Cap cuu", "Tim mach", "Noi tong quat",
        "Nhi", "San phu khoa", "Da lieu"
    };

    SimpleArray<DepartmentStats> stats;
    for (int i = 0; i < 6; ++i) {
        DepartmentStats st;
        st.department = coreDepts[i];
        stats.push_back(st);
    }

    if (startTime > endTime || records.empty()) return stats;

    int left = lowerBound(startTime);
    int right = upperBound(endTime);
    int totalInRange = right - left;

    for (int i = left; i < right; ++i) {
        const PatientRecord& rec = records[i];
        bool found = false;

        for (int d = 0; d < stats.size(); ++d) {
            if (stats[d].department == rec.department) {
                addToStat(stats[d], rec);
                found = true;
                break;
            }
        }
        // Ghi nhan them neu du lieu co khoa ngoai 6 khoa chinh
        if (!found) {
            DepartmentStats extra;
            extra.department = rec.department;
            addToStat(extra, rec);
            stats.push_back(extra);
        }
    }

    if (totalInRange > 0) {
        for (int d = 0; d < stats.size(); ++d) {
            stats[d].percent = (stats[d].total * 100.0) / totalInRange;
        }
    }
    return stats;
}

// Thong ke 6 chuyen khoa tren toan bo du lieu
SimpleArray<DepartmentStats> TimeIndex::getAllDepartmentStats() const {
    if (records.empty()) return getDepartmentStats(1, 0);
    return getDepartmentStats(getMinTime(), getMaxTime());
}

// Them 1 benh nhan moi vao dung vi tri sap xep: O(N)
// Edge case: tu choi neu ma benh nhan rong hoac bi trung
bool TimeIndex::addRecord(const PatientRecord& rec) {
    if (rec.patient_id.empty()) return false;
    if (findIndexById(rec.patient_id) != -1) return false;

    int pos = lowerBound(rec.arrival_time);
    while (pos < records.size() &&
           records[pos].arrival_time == rec.arrival_time &&
           records[pos].patient_id < rec.patient_id) {
        ++pos;
    }

    records.push_back(rec);
    for (int i = records.size() - 1; i > pos; --i) {
        records[i] = records[i - 1];
    }
    records[pos] = rec;
    return true;
}

// Cap nhat trang thai kham theo ma benh nhan: O(N)
bool TimeIndex::updateStatus(const string& patientId, const string& newStatus) {
    if (newStatus.empty()) return false;
    int idx = findIndexById(patientId);
    if (idx == -1) return false;

    records[idx].status = newStatus;
    return true;
}

// Xoa benh nhan theo ma benh nhan (giu nguyen thu tu sap xep): O(N)
bool TimeIndex::removeRecord(const string& patientId) {
    int idx = findIndexById(patientId);
    if (idx == -1) return false;

    records.erase(idx);
    return true;
}

int TimeIndex::size() const { return records.size(); }
bool TimeIndex::empty() const { return records.empty(); }
long long TimeIndex::getMinTime() const { return records.empty() ? 0 : records[0].arrival_time; }
long long TimeIndex::getMaxTime() const { return records.empty() ? 0 : records[records.size() - 1].arrival_time; }

// ============================================================================
// PHAN 3: TANG PERSISTENCE - LOP CsvStorage (CHI DOC VA GHI FILE)
// ============================================================================

bool CsvStorage::loadFromCsv(const string& filepath, SimpleArray<PatientRecord>& outRecords) {
    ifstream file(filepath);
    if (!file.is_open()) return false;

    outRecords.clear();
    string line;
    if (!getline(file, line)) return true; // File rong van tra ve true (0 ban ghi)

    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        PatientRecord rec;
        string timeStr, triageStr;

        // Kiem tra du 9 cot truoc khi chuyen doi kieu so (chong crash khi dong loi)
        if (!getline(ss, rec.patient_id, ',')) continue;
        if (!getline(ss, rec.full_name, ','))  continue;
        if (!getline(ss, rec.cccd, ','))       continue;
        if (!getline(ss, rec.dob, ','))        continue;
        if (!getline(ss, rec.address, ','))    continue;
        if (!getline(ss, timeStr, ','))        continue;
        if (!getline(ss, triageStr, ','))      continue;
        if (!getline(ss, rec.department, ',')) continue;
        if (!getline(ss, rec.status, ','))     continue;

        try {
            rec.arrival_time = stoll(timeStr);
            rec.triage_level = stoi(triageStr);
        } catch (...) {
            continue; // Bo qua dong bi loi dinh dang so
        }

        outRecords.push_back(rec);
    }
    return true;
}

bool CsvStorage::saveToCsv(const string& filepath, const SimpleArray<PatientRecord>& records) {
    ofstream out(filepath);
    if (!out.is_open()) return false;

    out << "patient_id,full_name,cccd,dob,address,arrival_time,triage_level,department,status\n";
    for (int i = 0; i < records.size(); ++i) {
        const PatientRecord& r = records[i];
        out << r.patient_id << "," << r.full_name << "," << r.cccd << ","
            << r.dob << "," << r.address << "," << r.arrival_time << ","
            << r.triage_level << "," << r.department << "," << r.status << "\n";
    }
    return true;
}
