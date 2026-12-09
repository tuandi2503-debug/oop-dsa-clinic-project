#include "TimeIndex.h"

#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

using namespace std;

// ============================================================================
// PHAN HO TRO NOI BO (SAP XEP VA CONG DON THONG KE)
// ============================================================================

// So sanh 2 benh nhan: ai den truoc xep truoc (trung gio thi xep theo ma BN)
bool TimeIndex::isBefore(const PatientRecord& a, const PatientRecord& b) {
    if (a.arrival_time != b.arrival_time)
        return a.arrival_time < b.arrival_time;
    return a.patient_id < b.patient_id;
}

// Thuat toan Merge Sort (chia doi mang -> sap xep -> gop lai), toc do O(N log N)
void TimeIndex::mergeSort(SimpleArray<PatientRecord>& arr, PatientRecord* temp, int left, int right) {
    if (right - left <= 1) return; // Chi con 1 phan tu thi khong can chia nua

    int mid = left + (right - left) / 2;
    mergeSort(arr, temp, left, mid);   // Sap xep nua ben trai
    mergeSort(arr, temp, mid, right);  // Sap xep nua ben phai

    // Gop 2 nua da sap xep vao mang tam temp
    int i = left, j = mid, k = left;
    while (i < mid && j < right) {
        if (isBefore(arr[i], arr[j])) temp[k++] = arr[i++];
        else                          temp[k++] = arr[j++];
    }
    while (i < mid)   temp[k++] = arr[i++];
    while (j < right) temp[k++] = arr[j++];

    // Chep ket qua tu mang tam nguoc lai mang chinh
    for (int idx = left; idx < right; ++idx) {
        arr[idx] = temp[idx];
    }
}

// Cong them 1 benh nhan vao bien dem thong ke cua khoa
void TimeIndex::addToStat(DepartmentStats& st, const PatientRecord& rec) {
    st.total++;
    if (rec.status == "Dang doi")       st.waiting++;
    else if (rec.status == "Dang kham") st.in_progress++;
    else if (rec.status == "Da kham")   st.completed++;

    if (rec.triage_level <= 2)          st.critical++;
}

// ============================================================================
// A. TIM KIEM NHI PHAN VA TRA CUU KHOANG THOI GIAN [startTime, endTime]
// ============================================================================

// Tim vi tri DAU TIEN co arrival_time >= target, toc do O(log N)
int TimeIndex::lowerBound(long long target) const {
    int lo = 0, hi = records.size();
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (records[mid].arrival_time < target) lo = mid + 1;
        else                                    hi = mid;
    }
    return lo;
}

// Tim vi tri DAU TIEN co arrival_time > target, toc do O(log N)
int TimeIndex::upperBound(long long target) const {
    int lo = 0, hi = records.size();
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (records[mid].arrival_time <= target) lo = mid + 1;
        else                                     hi = mid;
    }
    return lo;
}

// Lay danh sach benh nhan trong khoang [startTime, endTime]
SimpleArray<PatientRecord> TimeIndex::queryByTimeRange(long long startTime, long long endTime) const {
    SimpleArray<PatientRecord> result;
    if (startTime > endTime || records.empty()) return result;

    int left = lowerBound(startTime);
    int right = upperBound(endTime);
    for (int i = left; i < right; ++i) {
        result.push_back(records[i]);
    }
    return result;
}

// Dem nhanh so luong benh nhan trong khoang [startTime, endTime]
int TimeIndex::countInRange(long long startTime, long long endTime) const {
    if (startTime > endTime || records.empty()) return 0;
    return upperBound(endTime) - lowerBound(startTime);
}

// ============================================================================
// B. LOC VA THONG KE THEO 6 CHUYEN KHOA
// ============================================================================

// Loc benh nhan cua 1 chuyen khoa trong khoang [startTime, endTime]
SimpleArray<PatientRecord> TimeIndex::filterByDepartment(long long startTime,
                                                         long long endTime,
                                                         const string& dept) const {
    SimpleArray<PatientRecord> result;
    if (startTime > endTime || records.empty()) return result;

    int left = lowerBound(startTime);
    int right = upperBound(endTime);
    for (int i = left; i < right; ++i) {
        if (records[i].department == dept) {
            result.push_back(records[i]);
        }
    }
    return result;
}

// Thong ke 6 chuyen khoa chinh trong khoang [startTime, endTime]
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

    // Chi duyet dung doan benh nhan nam trong khoang thoi gian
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
        // Neu file CSV co them khoa khac ngoai 6 khoa chinh thi tu dong them vao
        if (!found) {
            DepartmentStats extra;
            extra.department = rec.department;
            addToStat(extra, rec);
            stats.push_back(extra);
        }
    }

    // Tinh ty le phan tram (%) cho tung khoa
    if (totalInRange > 0) {
        for (int d = 0; d < stats.size(); ++d) {
            stats[d].percent = (stats[d].total * 100.0) / totalInRange;
        }
    }
    return stats;
}

// Thong ke 6 chuyen khoa tren TOAN BO file du lieu
SimpleArray<DepartmentStats> TimeIndex::getAllDepartmentStats() const {
    if (records.empty()) return getDepartmentStats(1, 0);
    return getDepartmentStats(getMinTime(), getMaxTime());
}

// ============================================================================
// C. DOC, GHI VA CAP NHAT DU LIEU CSV
// ============================================================================

// Doc file CSV vao mang va sap xep tang dan theo thoi gian
bool TimeIndex::loadFromCsv(const string& filepath) {
    ifstream file(filepath);
    if (!file.is_open()) {
        cout << "Khong mo duoc file: " << filepath << "\n";
        return false;
    }

    records.clear();
    string line;
    getline(file, line); // Bo qua dong tieu de dau tien

    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        PatientRecord rec;
        string timeStr, triageStr;

        // Tach 9 cot ngan cach bang dau phay
        getline(ss, rec.patient_id, ',');
        getline(ss, rec.full_name, ',');
        getline(ss, rec.cccd, ',');
        getline(ss, rec.dob, ',');
        getline(ss, rec.address, ',');
        getline(ss, timeStr, ',');
        getline(ss, triageStr, ',');
        getline(ss, rec.department, ',');
        getline(ss, rec.status, ',');

        if (timeStr.empty() || triageStr.empty()) continue;
        rec.arrival_time = stoll(timeStr);
        rec.triage_level = stoi(triageStr);
        records.push_back(rec);
    }

    // Sap xep toan bo danh sach bang Merge Sort
    if (records.size() > 1) {
        PatientRecord* temp = new PatientRecord[records.size()];
        mergeSort(records, temp, 0, records.size());
        delete[] temp;
    }

    csvPath = filepath;
    return true;
}

// Ghi toan bo danh sach trong RAM ra lai file CSV
bool TimeIndex::saveToCsv(const string& filepath) const {
    string path = filepath.empty() ? csvPath : filepath;
    ofstream out(path);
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

// Them 1 benh nhan moi vao dung vi tri de giu thu tu thoi gian tang dan
bool TimeIndex::addRecord(const PatientRecord& rec, bool autoSave) {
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

    return autoSave ? saveToCsv() : true;
}

// Sua trang thai kham theo ma benh nhan
bool TimeIndex::updateStatus(const string& patientId, const string& newStatus, bool autoSave) {
    for (int i = 0; i < records.size(); ++i) {
        if (records[i].patient_id == patientId) {
            records[i].status = newStatus;
            return autoSave ? saveToCsv() : true;
        }
    }
    return false;
}

// Xoa 1 benh nhan theo ma benh nhan
bool TimeIndex::removeRecord(const string& patientId, bool autoSave) {
    for (int i = 0; i < records.size(); ++i) {
        if (records[i].patient_id == patientId) {
            records.erase(i);
            return autoSave ? saveToCsv() : true;
        }
    }
    return false;
}

// ============================================================================
// D. CAC HAM TIEN ICH HIEN THI
// ============================================================================

int TimeIndex::size() const { return records.size(); }
long long TimeIndex::getMinTime() const { return records.empty() ? 0 : records[0].arrival_time; }
long long TimeIndex::getMaxTime() const { return records.empty() ? 0 : records[records.size() - 1].arrival_time; }

// Doi so giay Unix thanh ngay gio Viet Nam (UTC+7) de doc
string TimeIndex::formatTime(long long unixTs) {
    time_t raw = (time_t)(unixTs + 7 * 3600);
    tm* gmt = gmtime(&raw);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", gmt);
    return string(buf);
}

// In bang thong ke dep ra man hinh
void TimeIndex::printStats(const SimpleArray<DepartmentStats>& stats) {
    cout << "\n--- BANG THONG KE BENH NHAN THEO CHUYEN KHOA ---\n";
    cout << left << setw(16) << "Chuyen khoa"
         << " | " << setw(6) << "Tong"
         << " | " << setw(8) << "Dang doi"
         << " | " << setw(9) << "Dang kham"
         << " | " << setw(7) << "Da kham"
         << " | " << setw(9) << "Khan(1-2)"
         << " | Ty le\n";
    cout << string(75, '-') << "\n";

    for (int i = 0; i < stats.size(); ++i) {
        const DepartmentStats& s = stats[i];
        cout << left << setw(16) << s.department
             << " | " << setw(6) << s.total
             << " | " << setw(8) << s.waiting
             << " | " << setw(9) << s.in_progress
             << " | " << setw(7) << s.completed
             << " | " << setw(9) << s.critical
             << " | " << fixed << setprecision(1) << s.percent << "%\n";
    }
}
