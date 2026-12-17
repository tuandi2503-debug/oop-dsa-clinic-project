#include "TimeIndex.h"
#include <fstream>
#include <sstream>

using namespace std;

namespace {

constexpr int kMinYear = 1900, kMaxYear = 2026;
constexpr long long kVnOffset = 7LL * 3600LL;
constexpr long long kMinTs = -2209014000LL; // 1900-01-01 00:00:00 (UTC+7)
constexpr long long kMaxTs = 1798736399LL;  // 2026-12-31 23:59:59 (UTC+7)

const char* kDepts[8][2] = {
    {"Cap cuu", "Cấp cứu"},             {"Tim mach", "Tim mạch"},
    {"Noi tong quat", "Nội tổng quát"}, {"Nhi", "Nhi"},
    {"San phu khoa", "Sản phụ khoa"},   {"Da lieu", "Da liễu"},
    {"Rang Ham Mat", "Răng Hàm Mặt"},   {"Tai Mui Hong", "Tai Mũi Họng"}
};

const char* kStatuses[3][3] = {
    {"dang doi",  "đang đợi",  "Đang đợi"},
    {"dang kham", "đang khám", "Đang khám"},
    {"da kham",   "đã khám",   "Đã khám"}
};

bool isDigits(const string& s) {
    if (s.empty()) return false;
    for (char c : s) if (c < '0' || c > '9') return false;
    return true;
}

bool isSignedInt(const string& s) {
    size_t i = (!s.empty() && s[0] == '-') ? 1 : 0;
    return i < s.size() && isDigits(s.substr(i));
}

// Chuyen trang thai ve chu thuong (ho tro ASCII + UTF-8: Đ, Á, Ã, Ợ)
string toLowerStatus(const string& s) {
    size_t l = 0, r = s.size();
    while (l < r && (s[l] == ' ' || s[l] == '\t')) ++l;
    while (r > l && (s[r - 1] == ' ' || s[r - 1] == '\t')) --r;
    string out = s.substr(l, r - l);
    for (size_t i = 0; i < out.size(); ++i) {
        auto c = static_cast<unsigned char>(out[i]);
        if (c >= 'A' && c <= 'Z') {
            out[i] = static_cast<char>(c - 'A' + 'a');
        } else if (i + 1 < out.size()) {
            auto c1 = static_cast<unsigned char>(out[i + 1]);
            if (c == 0xC4 && c1 == 0x90) { out[i + 1] = static_cast<char>(0x91); ++i; }      // Đ -> đ
            else if (c == 0xC3 && c1 == 0x81) { out[i + 1] = static_cast<char>(0xA1); ++i; } // Á -> á
            else if (c == 0xC3 && c1 == 0x83) { out[i + 1] = static_cast<char>(0xA3); ++i; } // Ã -> ã
            else if (i + 2 < out.size() && c == 0xE1 && c1 == 0xBB &&
                     static_cast<unsigned char>(out[i + 2]) == 0xA2) {
                out[i + 2] = static_cast<char>(0xA3); // Ợ -> ợ
                i += 2;
            }
        }
    }
    return out;
}

// Doi (y-m-d) sang Unix timestamp dau ngay UTC+7 (ho tro ca truoc 1970)
long long dateToTs(int y, int m, int d) {
    y -= (m <= 2);
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (static_cast<long long>(era) * 146097 + doe - 719468) * 86400LL - kVnOffset;
}

bool checkDate(int y, int m, int d, const string& name, string& err) {
    if (y < kMinYear || y > kMaxYear) { err = "Nam cua " + name + " phai tu 1900 den 2026."; return false; }
    if (m < 1 || m > 12) { err = "Thang cua " + name + " phai tu 1 den 12."; return false; }
    bool leap = (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
    int days[12] = {31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (d < 1 || d > days[m - 1]) {
        err = name + ": thang " + to_string(m) + "/" + to_string(y) + " chi co " + to_string(days[m - 1]) + " ngay.";
        return false;
    }
    return true;
}

string toIsoDate(int y, int m, int d) {
    return to_string(y) + "-" + (m < 10 ? "0" : "") + to_string(m) + "-" + (d < 10 ? "0" : "") + to_string(d);
}

bool parseIsoDob(const string& s, long long& outTs, string& err) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-' ||
        !isDigits(s.substr(0, 4)) || !isDigits(s.substr(5, 2)) || !isDigits(s.substr(8, 2))) {
        err = "Ngay sinh trong ho so phai co dang YYYY-MM-DD.";
        return false;
    }
    int y = stoi(s.substr(0, 4)), m = stoi(s.substr(5, 2)), d = stoi(s.substr(8, 2));
    if (!checkDate(y, m, d, "Ngay sinh", err)) return false;
    outTs = dateToTs(y, m, d);
    return true;
}

} // namespace

bool TimeIndex::isBefore(const PatientRecord& a, const PatientRecord& b) {
    return a.arrival_time != b.arrival_time ? a.arrival_time < b.arrival_time : a.patient_id < b.patient_id;
}

void TimeIndex::mergeSort(SimpleArray<PatientRecord>& arr, PatientRecord* tmp, int l, int r) {
    if (r - l <= 1) return;
    int mid = l + (r - l) / 2;
    mergeSort(arr, tmp, l, mid);
    mergeSort(arr, tmp, mid, r);
    int i = l, j = mid, k = l;
    while (i < mid && j < r) tmp[k++] = isBefore(arr[i], arr[j]) ? arr[i++] : arr[j++];
    while (i < mid) tmp[k++] = arr[i++];
    while (j < r)   tmp[k++] = arr[j++];
    for (int p = l; p < r; ++p) arr[p] = tmp[p];
}

int TimeIndex::findById(const string& id) const {
    string up = toUpperId(id);
    for (int i = 0; i < records.size(); ++i)
        if (toUpperId(records[i].patient_id) == up) return i;
    return -1;
}

string TimeIndex::toUpperId(const string& id) {
    string out = id;
    for (char& c : out) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return out;
}

int TimeIndex::deptCount() { return 8; }

const char* TimeIndex::deptName(int index) {
    return (index >= 0 && index < 8) ? kDepts[index][1] : "";
}

bool TimeIndex::normalizeDept(const string& in, string& out) {
    for (const auto& d : kDepts)
        if (in == d[0] || in == d[1]) { out = d[1]; return true; }
    return false;
}

bool TimeIndex::normalizeStatus(const string& in, string& out) {
    string key = toLowerStatus(in);
    for (const auto& s : kStatuses)
        if (key == s[0] || key == s[1]) { out = s[2]; return true; }
    return false;
}

bool TimeIndex::isSafeText(const string& s) {
    bool hasChar = false;
    for (unsigned char c : s) {
        if (c == ',' || c == '"' || c < 32 || c == 127) return false;
        if (c != ' ') hasChar = true;
    }
    return hasChar;
}

bool TimeIndex::isValidCccd(const string& s) {
    return s.size() == 12 && isDigits(s);
}

bool TimeIndex::validateId(const string& id, string& err) {
    string up = toUpperId(id);
    if (up.size() != 8 || up.compare(0, 2, "BN") != 0 || !isDigits(up.substr(2))) {
        err = "Ma BN phai gom 'BN'/'bn' + 6 chu so (vd: BN010001).";
        return false;
    }
    return true;
}

bool TimeIndex::parseDate(const string& in, const char* label, string& outIso, long long& outTs, string& err) {
    string name = label ? label : "Ngay";
    for (char c : in) {
        if (!((c >= '0' && c <= '9') || c == ' ' || c == '\t')) {
            err = name + " chi nhap so va dau cach (vd: 28 5 1999).";
            return false;
        }
    }
    istringstream iss(in);
    string t[4];
    int n = 0;
    while (n < 4 && (iss >> t[n])) ++n;
    if (n != 3) {
        err = name + " phai gom 3 so cach nhau boi dau cach (vd: 28 5 1999).";
        return false;
    }

    int d = 0, m = 0, y = 0;
    if (t[2].size() == 4 && t[0].size() <= 2 && t[1].size() <= 2) {
        d = stoi(t[0]); m = stoi(t[1]); y = stoi(t[2]); // dd mm yyyy
    } else if (t[0].size() == 4 && t[1].size() <= 2 && t[2].size() <= 2) {
        y = stoi(t[0]); m = stoi(t[1]); d = stoi(t[2]); // yyyy mm dd
    } else {
        err = name + " phai nhap dung dang: ngay thang nam (vd: 28 5 1999).";
        return false;
    }

    if (!checkDate(y, m, d, name, err)) return false;
    outIso = toIsoDate(y, m, d);
    outTs = dateToTs(y, m, d);
    return true;
}

bool TimeIndex::validateRecord(const PatientRecord& r, string& err) {
    string tmp;
    long long dobTs = 0;
    if (!validateId(r.patient_id, err)) return false;
    if (!isSafeText(r.full_name)) { err = "Ho ten rong hoac chua ',' / '\"'."; return false; }
    if (!isValidCccd(r.cccd)) { err = "CCCD phai gom 12 chu so."; return false; }
    if (!parseIsoDob(r.dob, dobTs, err)) return false;
    if (!isSafeText(r.address)) { err = "Dia chi rong hoac chua ',' / '\"'."; return false; }
    if (r.arrival_time < kMinTs || r.arrival_time > kMaxTs) {
        err = "arrival_time phai tu 1900-01-01 den 2026-12-31.";
        return false;
    }
    if (r.arrival_time < dobTs + 86400LL) {
        err = "arrival_time phai sau ngay sinh (" + r.dob + ").";
        return false;
    }
    if (r.triage_level < 1 || r.triage_level > 5) { err = "Muc uu tien phai tu 1 den 5."; return false; }
    if (!normalizeDept(r.department, tmp)) { err = "Chuyen khoa khong hop le (8 khoa chuan)."; return false; }
    if (!normalizeStatus(r.status, tmp)) {
        err = "Trang thai chi nhan: Dang doi, Dang kham, Da kham (hoa/thuong, co/khong dau).";
        return false;
    }
    return true;
}

bool TimeIndex::existsByCccd(const string& cccd) const {
    for (int i = 0; i < records.size(); ++i)
        if (records[i].cccd == cccd) return true;
    return false;
}

bool TimeIndex::getStatus(const string& id, string& outStatus) const {
    int idx = findById(id);
    if (idx == -1) return false;
    outStatus = records[idx].status;
    return true;
}

void TimeIndex::buildFromRecords(const SimpleArray<PatientRecord>& list) {
    records = list;
    if (records.size() > 1) {
        PatientRecord* tmp = new PatientRecord[records.size()];
        mergeSort(records, tmp, 0, records.size());
        delete[] tmp;
    }
}

SimpleArray<DepartmentStats> TimeIndex::getAllDepartmentStats() const {
    SimpleArray<DepartmentStats> stats;
    for (const auto& d : kDepts) stats.push_back({d[1]});
    int total = records.size();
    if (total == 0) return stats;

    for (int i = 0; i < total; ++i) {
        const PatientRecord& rec = records[i];
        string dept, status;
        if (!normalizeDept(rec.department, dept)) dept = rec.department;
        if (!normalizeStatus(rec.status, status)) status = rec.status;
        for (int j = 0; j < stats.size(); ++j) {
            if (stats[j].department != dept) continue;
            stats[j].total++;
            if (status == "Đang đợi")       stats[j].waiting++;
            else if (status == "Đang khám") stats[j].in_progress++;
            else if (status == "Đã khám")   stats[j].completed++;
            if (rec.triage_level <= 2)      stats[j].critical++;
            break;
        }
    }
    for (int j = 0; j < stats.size(); ++j)
        stats[j].percent = stats[j].total * 100.0 / total;
    return stats;
}

bool TimeIndex::addRecord(const PatientRecord& rec, string& err) {
    if (!validateRecord(rec, err)) return false;
    PatientRecord item = rec;
    item.patient_id = toUpperId(item.patient_id);
    if (existsById(item.patient_id)) { err = "Ma BN '" + item.patient_id + "' da ton tai."; return false; }
    if (existsByCccd(item.cccd)) { err = "CCCD da ton tai."; return false; }
    normalizeDept(item.department, item.department);
    normalizeStatus(item.status, item.status);

    int pos = 0;
    while (pos < records.size() && isBefore(records[pos], item)) ++pos;
    records.push_back(item);
    for (int i = records.size() - 1; i > pos; --i) records[i] = records[i - 1];
    records[pos] = item;
    return true;
}

bool TimeIndex::updateStatus(const string& id, const string& newStatus, bool& changed, string& err) {
    changed = false;
    if (!validateId(id, err)) return false;
    string normalized;
    if (!normalizeStatus(newStatus, normalized)) {
        err = "Trang thai chi nhan: Dang doi, Dang kham, Da kham (hoa/thuong, co/khong dau).";
        return false;
    }
    int idx = findById(id);
    if (idx == -1) { err = "Khong tim thay ma BN '" + toUpperId(id) + "'."; return false; }
    string current;
    if (!normalizeStatus(records[idx].status, current)) current = records[idx].status;
    records[idx].status = normalized;
    changed = (current != normalized);
    return true;
}

bool TimeIndex::removeRecord(const string& id, string& err) {
    if (!validateId(id, err)) return false;
    int idx = findById(id);
    if (idx == -1) { err = "Khong tim thay ma BN '" + toUpperId(id) + "'."; return false; }
    records.erase(idx);
    return true;
}

bool CsvStorage::loadFromCsv(const string& path, SimpleArray<PatientRecord>& out) {
    ifstream file(path);
    if (!file.is_open()) return false;
    out.clear();

    string line;
    if (!getline(file, line)) return true; // bo dong tieu de
    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        string col[9];
        int n = 0;
        size_t pos = 0;
        while (true) {
            size_t c = line.find(',', pos);
            if (n == 8) {
                if (c != string::npos) n = 10;
                else { col[8] = line.substr(pos); n = 9; }
                break;
            }
            if (c == string::npos) break;
            col[n++] = line.substr(pos, c - pos);
            pos = c + 1;
        }
        if (n != 9 || !isSignedInt(col[5]) || !isDigits(col[6])) continue;
        try {
            out.push_back({col[0], col[1], col[2], col[3], col[4],
                           stoll(col[5]), stoi(col[6]), col[7], col[8]});
        } catch (...) { continue; }
    }
    return true;
}

bool CsvStorage::saveToCsv(const string& path, const SimpleArray<PatientRecord>& list) {
    ofstream out(path);
    if (!out.is_open()) return false;
    out << "patient_id,full_name,cccd,dob,address,arrival_time,triage_level,department,status\n";
    for (int i = 0; i < list.size(); ++i) {
        const PatientRecord& r = list[i];
        out << r.patient_id << ',' << r.full_name << ',' << r.cccd << ','
            << r.dob << ',' << r.address << ',' << r.arrival_time << ','
            << r.triage_level << ',' << r.department << ',' << r.status << '\n';
    }
    out.flush();
    return out.good();
}
