#include "TimeIndex.h"

#include <fstream>
#include <sstream>

using namespace std;

namespace {

// Chuan hoa ten chuyen khoa ve 8 ten tieng Viet co dau khop voi CSV
string normalizeDepartment(const string& dept) {
    if (dept == "Cap cuu" || dept == "Cấp cứu")             return "Cấp cứu";
    if (dept == "Tim mach" || dept == "Tim mạch")           return "Tim mạch";
    if (dept == "Noi tong quat" || dept == "Nội tổng quát") return "Nội tổng quát";
    if (dept == "Nhi")                                      return "Nhi";
    if (dept == "San phu khoa" || dept == "Sản phụ khoa")   return "Sản phụ khoa";
    if (dept == "Da lieu" || dept == "Da liễu")             return "Da liễu";
    if (dept == "Rang Ham Mat" || dept == "Răng Hàm Mặt")   return "Răng Hàm Mặt";
    if (dept == "Tai Mui Hong" || dept == "Tai Mũi Họng")   return "Tai Mũi Họng";
    return dept;
}

// Chuan hoa trang thai kham ve tieng Viet co dau khop voi CSV
string normalizeStatus(const string& st) {
    if (st == "Dang doi" || st == "Đang đợi")   return "Đang đợi";
    if (st == "Dang kham" || st == "Đang khám") return "Đang khám";
    if (st == "Da kham" || st == "Đã khám")     return "Đã khám";
    return st;
}

}  // namespace

// ============================================================================
// PHAN 1: CAC HAM HO TRO NOI BO CUA TimeIndex (TANG DSA CORE)
// ============================================================================

bool TimeIndex::isBefore(const PatientRecord& a, const PatientRecord& b) {
    if (a.arrival_time != b.arrival_time)
        return a.arrival_time < b.arrival_time;
    return a.patient_id < b.patient_id;
}

void TimeIndex::mergeSort(SimpleArray<PatientRecord>& arr, PatientRecord* temp, int left, int right) {
    if (right - left <= 1) return;

    int mid = left + (right - left) / 2;
    mergeSort(arr, temp, left, mid);
    mergeSort(arr, temp, mid, right);

    int i = left, j = mid, k = left;
    while (i < mid && j < right) {
        if (isBefore(arr[i], arr[j])) temp[k++] = arr[i++];
        else                          temp[k++] = arr[j++];
    }
    while (i < mid)   temp[k++] = arr[i++];
    while (j < right) temp[k++] = arr[j++];

    for (int idx = left; idx < right; ++idx) {
        arr[idx] = temp[idx];
    }
}

void TimeIndex::addToStat(DepartmentStats& st, const PatientRecord& rec) {
    st.total++;
    const string status = normalizeStatus(rec.status);
    if (status == "Đang đợi")       st.waiting++;
    else if (status == "Đang khám") st.in_progress++;
    else if (status == "Đã khám")   st.completed++;

    if (rec.triage_level <= 2)      st.critical++;
}

int TimeIndex::findIndexById(const string& patientId) const {
    for (int i = 0; i < records.size(); ++i) {
        if (records[i].patient_id == patientId) return i;
    }
    return -1;
}

// ============================================================================
// PHAN 2: CAC HAM CONG KHAI CUA TimeIndex (TANG DSA CORE)
// ============================================================================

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

int TimeIndex::lowerBound(long long target) const {
    int lo = 0, hi = records.size();
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (records[mid].arrival_time < target) lo = mid + 1;
        else                                    hi = mid;
    }
    return lo;
}

int TimeIndex::upperBound(long long target) const {
    int lo = 0, hi = records.size();
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (records[mid].arrival_time <= target) lo = mid + 1;
        else                                     hi = mid;
    }
    return lo;
}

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

int TimeIndex::countInRange(long long startTime, long long endTime) const {
    if (startTime > endTime || records.empty()) return 0;
    return upperBound(endTime) - lowerBound(startTime);
}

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

SimpleArray<PatientRecord> TimeIndex::filterByDepartment(long long startTime,
                                                         long long endTime,
                                                         const string& dept) const {
    SimpleArray<PatientRecord> result;
    if (startTime > endTime || records.empty() || dept.empty()) return result;

    const string targetDept = normalizeDepartment(dept);
    int left = lowerBound(startTime);
    int right = upperBound(endTime);
    for (int i = left; i < right; ++i) {
        if (normalizeDepartment(records[i].department) == targetDept) {
            result.push_back(records[i]);
        }
    }
    return result;
}

// Thong ke 8 chuyen khoa co dau (dong bo voi CSV) trong khoang [startTime, endTime]: O(log N + K)
SimpleArray<DepartmentStats> TimeIndex::getDepartmentStats(long long startTime, long long endTime) const {
    const string coreDepts[8] = {
        "Cấp cứu", "Tim mạch", "Nội tổng quát", "Nhi",
        "Sản phụ khoa", "Da liễu", "Răng Hàm Mặt", "Tai Mũi Họng"
    };

    SimpleArray<DepartmentStats> stats;
    for (int i = 0; i < 8; ++i) {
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
        const string recDept = normalizeDepartment(rec.department);
        bool found = false;

        for (int d = 0; d < stats.size(); ++d) {
            if (stats[d].department == recDept) {
                addToStat(stats[d], rec);
                found = true;
                break;
            }
        }
        if (!found) {
            DepartmentStats extra;
            extra.department = recDept;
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

SimpleArray<DepartmentStats> TimeIndex::getAllDepartmentStats() const {
    if (records.empty()) return getDepartmentStats(1, 0);
    return getDepartmentStats(getMinTime(), getMaxTime());
}

bool TimeIndex::addRecord(const PatientRecord& rec) {
    if (rec.patient_id.empty()) return false;
    if (findIndexById(rec.patient_id) != -1) return false;

    PatientRecord normalized = rec;
    normalized.department = normalizeDepartment(normalized.department);
    normalized.status = normalizeStatus(normalized.status);

    int pos = lowerBound(normalized.arrival_time);
    while (pos < records.size() &&
           records[pos].arrival_time == normalized.arrival_time &&
           records[pos].patient_id < normalized.patient_id) {
        ++pos;
    }

    records.push_back(normalized);
    for (int i = records.size() - 1; i > pos; --i) {
        records[i] = records[i - 1];
    }
    records[pos] = normalized;
    return true;
}

bool TimeIndex::updateStatus(const string& patientId, const string& newStatus) {
    if (newStatus.empty()) return false;
    int idx = findIndexById(patientId);
    if (idx == -1) return false;

    records[idx].status = normalizeStatus(newStatus);
    return true;
}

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
    if (!getline(file, line)) return true;

    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        PatientRecord rec;
        string timeStr, triageStr;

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
            continue;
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