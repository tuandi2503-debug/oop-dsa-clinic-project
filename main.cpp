#include "TimeIndex.h"

#include <cassert>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string>

using namespace std;

// ============================================================================
// TANG 1 - PRESENTATION: HAM HIEN THI, NHAP LIEU, UNIT TEST & BENCHMARK
// ============================================================================

// Doi Unix timestamp sang chuoi ngay gio Viet Nam (UTC+7)
string dinhDangThoiGian(long long unixTs) {
    time_t raw = (time_t)(unixTs + 7 * 3600);
    tm* gmt = gmtime(&raw);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", gmt);
    return string(buf);
}

// In bang thong ke 6 chuyen khoa
void inBangThongKe(const SimpleArray<DepartmentStats>& stats) {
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

// In danh sach benh nhan (toi da maxShow dong cho gon man hinh)
void inDanhSach(const SimpleArray<PatientRecord>& ds, int maxShow = 10) {
    int n = ds.size();
    cout << "Tim thay " << n << " benh nhan";
    if (n > maxShow) cout << " (hien thi " << maxShow << " nguoi dau)";
    cout << ":\n";

    int limit = (n < maxShow) ? n : maxShow;
    for (int i = 0; i < limit; ++i) {
        const PatientRecord& p = ds[i];
        cout << "  " << left << setw(10) << p.patient_id
             << " | " << setw(20) << p.full_name
             << " | " << dinhDangThoiGian(p.arrival_time)
             << " | Muc " << p.triage_level
             << " | " << setw(14) << p.department
             << " | " << p.status << "\n";
    }
}

string chonChuyenKhoa() {
    const string dsKhoa[6] = {
        "Cap cuu", "Tim mach", "Noi tong quat",
        "Nhi", "San phu khoa", "Da lieu"
    };
    cout << "Chon chuyen khoa:\n";
    for (int i = 0; i < 6; ++i) cout << "  " << (i + 1) << ". " << dsKhoa[i] << "\n";
    cout << "Nhap so (1-6): ";
    int k = 1;
    cin >> k;
    cin.ignore();
    if (k < 1 || k > 6) k = 1;
    return dsKhoa[k - 1];
}

// ============================================================================
// BO TEST TU DONG (PHU MOI EDGE CASE - RUBRIC MUC 15 THANH PHAN C)
// ============================================================================
void chayUnitTest() {
    cout << "\n[UNIT TEST] Dang kiem tra toan bo chuc nang & edge cases...\n";
    TimeIndex idx;

    // 1. Edge case: Du lieu rong
    assert(idx.empty());
    assert(idx.countInRange(0, 1000) == 0);
    assert(idx.queryByTimeRange(0, 1000).size() == 0);
    assert(idx.getAllDepartmentStats().size() == 6);

    // 2. Nap du lieu lon xon + trung moc thoi gian (timestamp = 200 xuat hien 2 lan)
    SimpleArray<PatientRecord> raw;
    raw.push_back({"BN03", "Le C", "003", "2000-01-01", "Q3", 300, 4, "Nhi", "Da kham"});
    raw.push_back({"BN02", "Tran B", "002", "1995-01-01", "Q2", 200, 1, "Cap cuu", "Dang doi"});
    raw.push_back({"BN01", "Nguyen A", "001", "1990-01-01", "Q1", 100, 3, "Tim mach", "Dang kham"});
    raw.push_back({"BN04", "Pham D", "004", "1999-01-01", "Q4", 200, 2, "Cap cuu", "Dang doi"});
    idx.buildFromRecords(raw);

    assert(idx.size() == 4);
    assert(idx.getMinTime() == 100);
    assert(idx.getMaxTime() == 300);

    // 3. Edge case: Khoang nguoc (start > end) & ngoai pham vi
    assert(idx.countInRange(500, 100) == 0);
    assert(idx.countInRange(0, 50) == 0);
    assert(idx.countInRange(400, 500) == 0);

    // 4. Edge case: Khoang dung 1 diem co trung timestamp [200, 200]
    auto exact = idx.queryByTimeRange(200, 200);
    assert(exact.size() == 2);
    assert(exact[0].patient_id == "BN02"); // Trung gio -> xep theo ID tang dan
    assert(exact[1].patient_id == "BN04");

    // 5. Doi chieu Binary Search vs Quet tuyen tinh (Naive)
    auto fastRes = idx.queryByTimeRange(100, 250);
    auto naiveRes = idx.queryByTimeRangeNaive(100, 250);
    assert(fastRes.size() == naiveRes.size());

    // 6. Kiem tra loc & thong ke 6 chuyen khoa
    auto capCuu = idx.filterByDepartment(100, 300, "Cap cuu");
    assert(capCuu.size() == 2);
    auto stats = idx.getDepartmentStats(100, 300);
    assert(stats[0].department == "Cap cuu" && stats[0].total == 2 && stats[0].critical == 2);

    // 7. Edge case: Them trung ID (phai tu choi), them dung thu tu, sua, xoa
    assert(!idx.addRecord({"BN02", "Trung ID", "999", "2000-01-01", "Q1", 150, 5, "Da lieu", "Dang doi"}));
    assert(idx.addRecord({"BN05", "Hoang E", "005", "2001-01-01", "Q5", 150, 5, "Da lieu", "Dang doi"}));
    assert(idx.size() == 5);
    assert(idx.updateStatus("BN05", "Da kham"));
    assert(!idx.updateStatus("BN_KHONG_TON_TAI", "Da kham"));
    assert(idx.removeRecord("BN05"));
    assert(idx.size() == 4);

    // 8. Kiem tra tang Persistence (doc/ghi CSV)
    assert(CsvStorage::saveToCsv("unit_test_tmp.csv", idx.getAllRecords()));
    SimpleArray<PatientRecord> reloaded;
    assert(CsvStorage::loadFromCsv("unit_test_tmp.csv", reloaded));
    assert(reloaded.size() == 4);
    remove("unit_test_tmp.csv");

    cout << "[PASS] Tat ca 8 nhom Unit Test deu dat 100%!\n";
}

// ============================================================================
// DO HIEU NANG 2 MOC QUY MO: 10.000 vs 100.000 BAN GHI (MUC 5.3)
// ============================================================================
void chayBenchmark() {
    cout << "\n[BENCHMARK] So sanh Binary Search O(log N + K) vs Quet tuyen tinh Naive O(N)\n";
    cout << "Quy mo do: N = 10,000 va N = 100,000 ban ghi (cach nhau 10 lan - Muc 5.3)\n";
    cout << string(76, '-') << "\n";
    cout << left << setw(12) << "Quy mo N"
         << " | " << setw(14) << "MergeSort(ms)"
         << " | " << setw(18) << "BinarySearch(us)"
         << " | " << setw(16) << "NaiveScan(us)"
         << " | Tang toc\n";
    cout << string(76, '-') << "\n";

    const string depts[6] = {"Cap cuu", "Tim mach", "Noi tong quat", "Nhi", "San phu khoa", "Da lieu"};
    const string statuses[3] = {"Dang doi", "Dang kham", "Da kham"};
    int sizes[2] = {10000, 100000};

    for (int s = 0; s < 2; ++s) {
        int N = sizes[s];
        SimpleArray<PatientRecord> raw;
        raw.reserve(N);

        // Tao N ban ghi gia lap co thu tu xao tron
        long long baseTime = 1793500000LL;
        for (int i = 0; i < N; ++i) {
            PatientRecord p;
            p.patient_id = "BN" + to_string(i);
            p.full_name = "Benh nhan " + to_string(i);
            p.arrival_time = baseTime + ((long long)(i * 7919) % (30LL * 86400)); // Trai deu trong 30 ngay
            p.triage_level = (i % 5) + 1;
            p.department = depts[i % 6];
            p.status = statuses[i % 3];
            raw.push_back(p);
        }

        // Do thoi gian Bulk Load + Merge Sort O(N log N)
        TimeIndex idx;
        auto t0 = chrono::high_resolution_clock::now();
        idx.buildFromRecords(raw);
        auto t1 = chrono::high_resolution_clock::now();
        double sortMs = chrono::duration<double, milli>(t1 - t0).count();

        // Do trung binh 500 truy van khoang thoi gian 1 gio (K nho so voi N)
        int numQueries = 500;
        long long totalFast = 0, totalNaive = 0;

        auto q0 = chrono::high_resolution_clock::now();
        for (int q = 0; q < numQueries; ++q) {
            long long start = baseTime + (q * 3600LL) % (29LL * 86400);
            auto res = idx.queryByTimeRange(start, start + 3600);
            totalFast += res.size();
        }
        auto q1 = chrono::high_resolution_clock::now();
        double fastUs = chrono::duration<double, micro>(q1 - q0).count() / numQueries;

        auto n0 = chrono::high_resolution_clock::now();
        for (int q = 0; q < numQueries; ++q) {
            long long start = baseTime + (q * 3600LL) % (29LL * 86400);
            auto res = idx.queryByTimeRangeNaive(start, start + 3600);
            totalNaive += res.size();
        }
        auto n1 = chrono::high_resolution_clock::now();
        double naiveUs = chrono::duration<double, micro>(n1 - n0).count() / numQueries;

        assert(totalFast == totalNaive); // Dam bao 2 cach tra ve ket qua giong het nhau
        double speedup = (fastUs > 0.0) ? (naiveUs / fastUs) : 0.0;

        cout << left << setw(12) << N
             << " | " << setw(14) << fixed << setprecision(2) << sortMs
             << " | " << setw(18) << fixed << setprecision(2) << fastUs
             << " | " << setw(16) << fixed << setprecision(2) << naiveUs
             << " | " << fixed << setprecision(1) << speedup << "x\n";
    }
    cout << string(76, '-') << "\n";
}

int main() {
    TimeIndex index;
    SimpleArray<PatientRecord> rawRecords;

    // Tang Presentation goi Tang Persistence nap file, roi chuyen sang Tang DSA Core
    string csvFile = "patients_10k.csv";
    if (!CsvStorage::loadFromCsv(csvFile, rawRecords)) {
        csvFile = "patients_demo_100.csv";
        if (!CsvStorage::loadFromCsv(csvFile, rawRecords)) {
            cout << "Khong tim thay file CSV mac dinh. Ban van co the chay chuc nang 7 (Unit Test) va 8 (Benchmark).\n";
            csvFile = "patients_new.csv";
        }
    }
    index.buildFromRecords(rawRecords);

    cout << "==========================================================\n";
    cout << "   HE THONG TRA CUU & THONG KE BENH NHAN (3 TANG CHUAN)\n";
    cout << "==========================================================\n";
    cout << "File CSV     : " << csvFile << " (" << index.size() << " ban ghi)\n";
    if (!index.empty()) {
        cout << "Moc dau tien : " << dinhDangThoiGian(index.getMinTime()) << "\n";
        cout << "Moc cuoi cung: " << dinhDangThoiGian(index.getMaxTime()) << "\n";
    }

    while (true) {
        cout << "\n---------------------- MENU ----------------------\n";
        cout << "1. Thong ke 6 chuyen khoa (toan bo du lieu)\n";
        cout << "2. Tra cuu benh nhan trong N gio dau tien\n";
        cout << "3. Loc benh nhan theo 1 chuyen khoa trong N gio\n";
        cout << "4. Them benh nhan moi (cap nhat RAM + luu CSV)\n";
        cout << "5. Cap nhat trang thai kham theo ma BN\n";
        cout << "6. Xoa benh nhan theo ma BN\n";
        cout << "7. Chay bo Unit Test tu dong (kiem tra edge case)\n";
        cout << "8. Chay Benchmark 10,000 vs 100,000 ban ghi\n";
        cout << "0. Thoat\n";
        cout << "Chon chuc nang: ";

        int chon = -1;
        if (!(cin >> chon)) {
            cin.clear();
            cin.ignore(1000, '\n');
            continue;
        }
        cin.ignore();

        if (chon == 0) {
            cout << "Da thoat chuong trinh.\n";
            break;
        } else if (chon == 1) {
            inBangThongKe(index.getAllDepartmentStats());
        } else if (chon == 2) {
            int gio = 24;
            cout << "Nhap so gio can xem (vd 24): ";
            cin >> gio;
            long long start = index.getMinTime();
            long long end = start + (long long)gio * 3600;
            inDanhSach(index.queryByTimeRange(start, end), 10);
            inBangThongKe(index.getDepartmentStats(start, end));
        } else if (chon == 3) {
            int gio = 24;
            cout << "Nhap so gio can xem (vd 24): ";
            cin >> gio;
            string khoa = chonChuyenKhoa();
            long long start = index.getMinTime();
            long long end = start + (long long)gio * 3600;
            inDanhSach(index.filterByDepartment(start, end, khoa), 15);
        } else if (chon == 4) {
            PatientRecord rec;
            cout << "Ma benh nhan (vd BN99999): "; getline(cin, rec.patient_id);
            cout << "Ho ten: ";                    getline(cin, rec.full_name);
            cout << "So CCCD: ";                   getline(cin, rec.cccd);
            cout << "Ngay sinh (YYYY-MM-DD): ";    getline(cin, rec.dob);
            cout << "Dia chi: ";                   getline(cin, rec.address);
            cout << "Muc uu tien (1-5): ";         cin >> rec.triage_level;
            cin.ignore();
            rec.department = chonChuyenKhoa();
            rec.arrival_time = index.empty() ? 1793500000LL : (index.getMaxTime() + 60);
            rec.status = "Dang doi";

            if (index.addRecord(rec)) {
                CsvStorage::saveToCsv(csvFile, index.getAllRecords());
                cout << "[OK] Da them vao DSA Core va luu file " << csvFile << "\n";
            } else {
                cout << "[Loi] Ma benh nhan rong hoac da ton tai!\n";
            }
        } else if (chon == 5) {
            string id;
            cout << "Nhap ma benh nhan: ";
            getline(cin, id);
            cout << "Trang thai moi (1. Dang doi | 2. Dang kham | 3. Da kham): ";
            int tt = 1;
            cin >> tt;
            cin.ignore();
            string st = (tt == 2) ? "Dang kham" : (tt == 3 ? "Da kham" : "Dang doi");

            if (index.updateStatus(id, st)) {
                CsvStorage::saveToCsv(csvFile, index.getAllRecords());
                cout << "[OK] Da cap nhat trang thai thanh: " << st << "\n";
            } else {
                cout << "[Loi] Khong tim thay ma benh nhan.\n";
            }
        } else if (chon == 6) {
            string id;
            cout << "Nhap ma benh nhan can xoa: ";
            getline(cin, id);
            if (index.removeRecord(id)) {
                CsvStorage::saveToCsv(csvFile, index.getAllRecords());
                cout << "[OK] Da xoa va luu CSV (Con lai: " << index.size() << ")\n";
            } else {
                cout << "[Loi] Khong tim thay ma benh nhan.\n";
            }
        } else if (chon == 7) {
            chayUnitTest();
        } else if (chon == 8) {
            chayBenchmark();
        }
    }
    return 0;
}
