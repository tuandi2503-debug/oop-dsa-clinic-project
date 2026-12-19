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
    cout << "TONG CONG: Tong=" << total << " | Doi=" << wait
         << " | Kham=" << prog << " | Xong=" << done << " | KhanCap=" << crit << " | 100.0%\n";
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

bool updatePatientStatus(TimeIndex& idx) {
    cout << "\n--- 3. CAP NHAT TRANG THAI ---\n";
    if (idx.empty()) { cout << "[THONG BAO] Danh sach rong.\n"; return false; }
    string id, oldStatus, inputStatus, newStatus, err;

    while (true) {
        if (!ask("Ma BN (BN/bn + 6 chu so): ", id)) return false;
        if (!TimeIndex::validateId(id, err)) { retry(err); continue; }
        id = TimeIndex::toUpperId(id);
        if (!idx.getStatus(id, oldStatus)) { retry("Khong tim thay ma BN '" + id + "'."); continue; }
        break;
    }
    cout << "Trang thai hien tai cua " << id << ": " << oldStatus << '\n';

    while (true) {
        if (!ask("Trang thai moi (Dang doi / Dang kham / Da kham, hoa/thuong): ", inputStatus)) return false;
        if (!TimeIndex::normalizeStatus(inputStatus, newStatus)) {
            retry("Trang thai chi nhan: Dang doi, Dang kham, Da kham (hoa/thuong, co/khong dau).");
            continue;
        }
        break;
    }

    bool changed = false;
    if (!idx.updateStatus(id, newStatus, changed, err)) { cout << "[LOI] " << err << '\n'; return false; }
    if (!changed) {
        cout << "[NHAC NHO] Trang thai moi giong trang thai cu (" << oldStatus << ") -> Khong thay doi.\n";
        return false;
    }
    cout << "[OK] Da cap nhat " << id << ": " << oldStatus << " -> " << newStatus << ".\n";
    return true;
}

bool removePatient(TimeIndex& idx) {
    cout << "\n--- 4. XOA BENH NHAN ---\n";
    if (idx.empty()) { cout << "[THONG BAO] Danh sach rong.\n"; return false; }
    string id, err;
    while (true) {
        if (!ask("Ma BN can xoa (BN/bn + 6 chu so): ", id)) return false;
        if (!TimeIndex::validateId(id, err)) { retry(err); continue; }
        id = TimeIndex::toUpperId(id);
        if (!idx.removeRecord(id, err)) { retry(err); continue; }
        break;
    }
    cout << "[OK] Da xoa " << id << ". Con lai: " << idx.size() << ".\n";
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
             << "1. Thong ke chuyen khoa\n2. Them benh nhan\n3. Cap nhat trang thai\n"
             << "4. Xoa benh nhan\n0. Luu va thoat\n";
        if (!ask("Chon (0-4): ", choice)) break;
        if (choice == "1") showStats(idx);
        else if (choice == "2") { if (addPatient(idx)) dirty = true; }
        else if (choice == "3") { if (updatePatientStatus(idx)) dirty = true; }
        else if (choice == "4") { if (removePatient(idx)) dirty = true; }
        else if (choice == "0") {
            if (dirty) {
                if (CsvStorage::saveToCsv(kCsvFile, idx.getAllRecords()))
                    cout << "[OK] Da luu " << idx.size() << " ho so vao '" << kCsvFile << "'.\n";
                else
                    cout << "[LOI] Khong ghi duoc '" << kCsvFile << "'.\n";
            } else cout << "Tam biet!\n";
            return 0;
        } else retry("Chi chon 0-4.");
    }
    if (dirty) CsvStorage::saveToCsv(kCsvFile, idx.getAllRecords());
    return 0;
}
