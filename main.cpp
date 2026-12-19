#include "TimeIndex.h"
#include <iomanip>
#include <iostream>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace std;

namespace {

const char* kCsvFile = "patients_100k.csv";

void setupUtf8() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

void retry(const string& msg) {
    cout << "[LOI] " << msg << " Vui long nhap lai.\n";
}

bool ask(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out)) return false;
    if (!out.empty() && out.back() == '\r') out.pop_back();
    return true;
}

void showStats(const TimeIndex& idx) {
    cout << "\n--- 1. THONG KE CHUYEN KHOA ---\n";
    if (idx.empty()) { cout << "[THONG BAO] Danh sach rong.\n"; return; }
    SimpleArray<DepartmentStats> stats = idx.getAllDepartmentStats();
    int total = 0, wait = 0, prog = 0, done = 0, crit = 0;
    for (int i = 0; i < stats.size(); ++i) {
        const auto& s = stats[i];
        cout << s.department << ": Tong=" << s.total << " | Doi=" << s.waiting
             << " | Kham=" << s.in_progress << " | Xong=" << s.completed
             << " | KhanCap=" << s.critical << " | " << fixed << setprecision(1) << s.percent << "%\n";
        total += s.total; wait += s.waiting; prog += s.in_progress; done += s.completed; crit += s.critical;
    }
    double totalPct = total * 100.0 / idx.size();
    cout << "TONG CONG: Tong=" << total << " | Doi=" << wait
         << " | Kham=" << prog << " | Xong=" << done << " | KhanCap=" << crit
         << " | " << fixed << setprecision(1) << totalPct << "%\n";
}

bool addPatient(TimeIndex& idx) {
    cout << "\n--- 2. THEM BENH NHAN ---\n";
    PatientRecord r;
    string dobIn, arrIn, arrIso, tmp, err;
    long long dobTs = 0;

    while (true) {
        if (!ask("Ma BN (BN/bn + 6 chu so): ", r.patient_id)) return false;
        if (!TimeIndex::validateId(r.patient_id, err)) { retry(err); continue; }
        r.patient_id = TimeIndex::toUpperId(r.patient_id);
        if (idx.existsById(r.patient_id)) { retry("Ma BN '" + r.patient_id + "' da ton tai."); continue; }
        break;
    }

    while (true) {
        if (!ask("Ho ten: ", r.full_name)) return false;
        if (!TimeIndex::isSafeText(r.full_name)) { retry("Ho ten rong hoac chua ',' / '\"'."); continue; }
        break;
    }

    while (true) {
        if (!ask("CCCD (12 chu so): ", r.cccd)) return false;
        if (!TimeIndex::isValidCccd(r.cccd)) { retry("CCCD phai gom 12 chu so."); continue; }
        if (idx.existsByCccd(r.cccd)) { retry("CCCD da ton tai."); continue; }
        break;
    }

    while (true) {
        if (!ask("Ngay sinh (ngay thang nam, vd: 28 5 1999): ", dobIn)) return false;
        if (!TimeIndex::parseDate(dobIn, "Ngay sinh", r.dob, dobTs, err)) { retry(err); continue; }
        if (r.dob == "2026-12-31") { retry("Ngay sinh phai truoc 2026-12-31."); continue; }
        break;
    }

    while (true) {
        if (!ask("Dia chi: ", r.address)) return false;
        if (!TimeIndex::isSafeText(r.address)) { retry("Dia chi rong hoac chua ',' / '\"'."); continue; }
        break;
    }

    while (true) {
        if (!ask("arrival_time (ngay thang nam, vd: 15 11 2026): ", arrIn)) return false;
        if (!TimeIndex::parseDate(arrIn, "arrival_time", arrIso, r.arrival_time, err)) { retry(err); continue; }
        if (arrIso <= r.dob) { retry("arrival_time (" + arrIso + ") phai sau ngay sinh (" + r.dob + ")."); continue; }
        break;
    }

    while (true) {
        if (!ask("Muc uu tien (1-5): ", tmp)) return false;
        if (tmp.size() != 1 || tmp[0] < '1' || tmp[0] > '5') { retry("Muc uu tien phai tu 1 den 5."); continue; }
        r.triage_level = tmp[0] - '0';
        break;
    }

    cout << "Chuyen khoa:\n";
    for (int i = 0; i < TimeIndex::deptCount(); ++i)
        cout << "  " << (i + 1) << ". " << TimeIndex::deptName(i) << '\n';
    while (true) {
        if (!ask("Chon chuyen khoa (1-8 hoac nhap ten): ", tmp)) return false;
        if (tmp.size() == 1 && tmp[0] >= '1' && tmp[0] <= '8') {
            r.department = TimeIndex::deptName(tmp[0] - '1');
            break;
        }
        if (TimeIndex::normalizeDept(tmp, r.department)) break;
        retry("Chuyen khoa khong hop le (chon 1-8 hoac nhap dung ten khoa).");
    }

    while (true) {
        if (!ask("Trang thai (Dang doi / Dang kham / Da kham, hoa/thuong): ", tmp)) return false;
        if (TimeIndex::normalizeStatus(tmp, r.status)) break;
        retry("Trang thai chi nhan: Dang doi, Dang kham, Da kham (hoa/thuong, co/khong dau).");
    }

    if (!idx.addRecord(r, err)) { cout << "[LOI] " << err << '\n'; return false; }
    cout << "[OK] Da them " << r.patient_id << " (Ngay sinh: " << r.dob
         << ", arrival_time: " << arrIso << " -> " << r.arrival_time
         << ", Khoa: " << r.department << "). Tong: " << idx.size() << ".\n";
    return true;
}

} // namespace

int main() {
    setupUtf8();
    TimeIndex idx;
    SimpleArray<PatientRecord> raw;
    if (CsvStorage::loadFromCsv(kCsvFile, raw)) {
        idx.buildFromRecords(raw);
        cout << "Da nap " << idx.size() << " ho so tu '" << kCsvFile << "'.\n";
    } else {
        cout << "[CANH BAO] Khong mo duoc '" << kCsvFile << "'. Bat dau danh sach rong.\n";
    }

    bool dirty = false;
    string choice;
    while (true) {
        cout << "\n=== QUAN LY BENH NHAN (" << idx.size() << " ho so" << (dirty ? " - chua luu" : "") << ") ===\n"
             << "1. Thong ke chuyen khoa\n2. Them benh nhan\n0. Luu va thoat\n";
        if (!ask("Chon (0-2): ", choice)) break;
        if (choice == "1") showStats(idx);
        else if (choice == "2") { if (addPatient(idx)) dirty = true; }
        else if (choice == "0") {
            if (dirty) {
                if (CsvStorage::saveToCsv(kCsvFile, idx.getAllRecords()))
                    cout << "[OK] Da luu " << idx.size() << " ho so vao '" << kCsvFile << "'.\n";
                else
                    cout << "[LOI] Khong ghi duoc '" << kCsvFile << "'.\n";
            } else cout << "Tam biet!\n";
            return 0;
        } else retry("Chi chon 0-2.");
    }
    if (dirty) CsvStorage::saveToCsv(kCsvFile, idx.getAllRecords());
    return 0;
}
