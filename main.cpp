#include "ClinicSystem.h"
#include "BenchmarkRunner.h"
#include "WaitingQueue.h"

#include <cassert>
#include <cstdlib>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

// CHECK luôn được đánh giá, kể cả khi build Release (-DNDEBUG), khác với assert().
#define CHECK(expr)                                                              \
    do {                                                                         \
        if (!(expr)) {                                                           \
            std::cerr << "[CHECK FAILED] " #expr " (" << __FILE__ << ":"         \
                      << __LINE__ << ")\n";                                      \
            std::abort();                                                        \
        }                                                                        \
    } while (0)

using namespace std;

// ============================================================================
// TẦNG PRESENTATION: HIỂN THỊ UTF-8, MENU ĐIỀU KHIỂN, INTEGRATION TEST & BENCHMARK
// ============================================================================

int utf8Length(const string& s) {
    int count = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

string padRightUtf8(const string& s, int width) {
    int len = utf8Length(s);
    if (len >= width) return s;
    return s + string(static_cast<size_t>(width - len), ' ');
}

string formatTimeVN(long long unixTs) {
    time_t raw = static_cast<time_t>(unixTs + 7 * 3600);
    tm* gmt = gmtime(&raw);
    if (!gmt) return to_string(unixTs);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", gmt);
    return string(buf);
}

DepartmentId chooseDepartmentId() {
    cout << "Chọn chuyên khoa:\n";
    for (size_t i = 0; i < departmentCount; ++i) {
        cout << "  " << (i + 1) << ". " << departmentName(allDepartmentIds[i]) << "\n";
    }
    cout << "Nhập số (1-" << departmentCount << "): ";
    int k = 1;
    if (!(cin >> k)) {
        cin.clear();
        cin.ignore(1000, '\n');
        return DepartmentId::Emergency;
    }
    cin.ignore();
    if (k < 1 || k > static_cast<int>(departmentCount)) k = 1;
    return allDepartmentIds[static_cast<size_t>(k - 1)];
}

void printPatientTable(const SimpleArray<PatientRecord>& ds, int maxShow = 15) {
    int n = ds.size();
    cout << "Tìm thấy " << n << " bệnh nhân";
    if (n > maxShow) cout << " (hiển thị " << maxShow << " người đầu)";
    cout << ":\n";

    int limit = (n < maxShow) ? n : maxShow;
    for (int i = 0; i < limit; ++i) {
        const PatientRecord& p = ds[i];
        cout << "  " << left << setw(10) << p.patient_id
             << " | " << padRightUtf8(p.full_name, 22)
             << " | " << formatTimeVN(p.arrival_time)
             << " | Mức " << p.triage_level
             << " | " << padRightUtf8(p.department, 15)
             << " | " << p.status << "\n";
    }
}

void printDepartmentStatsTable(const SimpleArray<DepartmentStats>& stats) {
    cout << "\n--- THỐNG KÊ THEO 8 CHUYÊN KHOA (TimeIndex) ---\n";
    cout << padRightUtf8("Chuyên khoa", 16)
         << " | " << padRightUtf8("Tổng", 6)
         << " | " << padRightUtf8("Đang đợi", 8)
         << " | " << padRightUtf8("Đang khám", 9)
         << " | " << padRightUtf8("Đã khám", 7)
         << " | " << padRightUtf8("Khẩn(1-2)", 9)
         << " | Tỷ lệ\n";
    cout << string(77, '-') << "\n";

    for (int i = 0; i < stats.size(); ++i) {
        const DepartmentStats& s = stats[i];
        cout << padRightUtf8(s.department, 16)
             << " | " << left << setw(6) << s.total
             << " | " << setw(8) << s.waiting
             << " | " << setw(9) << s.in_progress
             << " | " << setw(7) << s.completed
             << " | " << setw(9) << s.critical
             << " | " << fixed << setprecision(1) << s.percent << "%\n";
    }
}

void printDepartmentLoadTable(const ClinicSystem& sys) {
    cout << "\n--- TẢI HIỆN TẠI TẠI 8 CHUYÊN KHOA (DepartmentManager) ---\n";
    cout << padRightUtf8("Chuyên khoa", 16)
         << " | " << padRightUtf8("Chờ ở khoa", 11)
         << " | " << padRightUtf8("Đang khám", 10)
         << " | " << padRightUtf8("Tổng tải khoa", 14) << "\n";
    cout << string(60, '-') << "\n";

    const auto stats = sys.departmentManager().statistics();
    for (const auto& s : stats) {
        const size_t inExam = (s.totalLoad >= s.waitingCount) ? (s.totalLoad - s.waitingCount) : 0;
        cout << padRightUtf8(s.name, 16)
             << " | " << left << setw(11) << s.waitingCount
             << " | " << setw(10) << inExam
             << " | " << setw(14) << s.totalLoad << "\n";
    }
    cout << "Tổng tải đang xử lý tại các khoa: " << sys.departmentManager().totalLoad() << "\n";
}

void printSystemSummary(const ClinicSystem& sys) {
    const auto& vt = sys.visitTracker();
    const auto& pm = sys.patientManager();
    cout << "================================================================\n";
    cout << "        HỆ THỐNG QUẢN LÝ BỆNH NHÂN PHÒNG KHÁM (INTEGRATED)\n";
    cout << "================================================================\n";
    cout << "File CSV       : " << (sys.currentCsvPath().empty() ? "(chưa nạp)" : sys.currentCsvPath()) << "\n";
    cout << "Tổng hồ sơ     : " << pm.size()
         << " (Hash load factor: " << fixed << setprecision(2) << pm.getIdIndex().loadFactor() << ")\n";
    cout << "Trạng thái khám: Đang đợi = " << vt.count(clinic::VisitStatus::Waiting)
         << " | Đang khám = " << vt.count(clinic::VisitStatus::InExam)
         << " | Đã khám = " << vt.count(clinic::VisitStatus::Done) << "\n";
    cout << "Hàng đợi TN    : " << sys.receptionQueue().size()
         << " bệnh nhân | Undo khả dụng: " << sys.receptionQueue().undoCount() << "\n";
    cout << "Đang tải ở khoa: " << sys.departmentManager().totalLoad() << " bệnh nhân\n";
}

// ============================================================================
// KIỂM THỬ TÍCH HỢP TOÀN HỆ THỐNG (END-TO-END 6 MODULES)
// ============================================================================
void runIntegrationTest() {
    cout << "\n[INTEGRATION TEST] Kiểm tra đồng bộ toàn bộ 6 module...\n";

    ClinicSystem sys(5, 50);
    string err;

    // 1. Tiếp nhận 3 bệnh nhân mới
    PatientRecord p1{"BN900001", "Nguyễn Văn An", "079001000001", "1990-01-01", "Q1", 1793500100LL, 4, "Tim mạch", ""};
    PatientRecord p2{"BN900002", "Trần Thị Bình", "079001000002", "1995-05-05", "Q3", 1793500200LL, 3, "Răng Hàm Mặt", ""};
    PatientRecord p3{"BN900003", "Lê Hoàng Cường", "079001000003", "2000-10-10", "Q5", 1793500300LL, 2, "Tai Mũi Họng", ""};

    CHECK(sys.registerNewPatient(p1, err, false));
    CHECK(sys.registerNewPatient(p2, err, false));
    CHECK(sys.registerNewPatient(p3, err, false));

    // Chặn trùng ID và trùng CCCD
    CHECK(!sys.registerNewPatient(p1, err, false));
    PatientRecord dupCccd{"BN900099", "Trùng CCCD", "079001000002", "2001-01-01", "Q1", 1793500400LL, 5, "Nhi", ""};
    CHECK(!sys.registerNewPatient(dupCccd, err, false));

    // Tra cứu O(1) qua PatientManager (ID & CCCD)
    CHECK(sys.findPatientById("BN900002") != nullptr);
    CHECK(sys.findPatientByCccd("079001000003") != nullptr);
    CHECK(sys.findPatientByCccd("079001000003")->getPatientId() == "BN900003");

    // Kiểm tra thứ tự ưu tiên: TEST03 (triage 2) đứng đầu
    auto topList = sys.getTopWaiting(3);
    CHECK(topList.size() == 3 && topList[0].patient_id == "BN900003");

    // 2. Cập nhật triage đột xuất cho TEST01 (4 -> 1) => lên đầu hàng đợi
    CHECK(sys.updateWaitingTriage("BN900001", 1, err, false));
    topList = sys.getTopWaiting(1);
    CHECK(topList[0].patient_id == "BN900001" && topList[0].triage_level == 1);

    // Hoàn tác (Undo) => TEST01 trở về mức 4, TEST03 quay lại đứng đầu
    UndoRecord undone;
    CHECK(sys.undoLastTriageUpdate(undone, err, false));
    CHECK(undone.patientId == "BN900001" && undone.oldTriage == 4);
    CHECK(sys.getTopWaiting(1)[0].patient_id == "BN900003");

    // 3. Điều phối TEST03 từ hàng đợi tiếp nhận -> khoa Tai Mũi Họng
    QueueEntry dispatched;
    DepartmentId deptId;
    CHECK(sys.dispatchNextFromReception(dispatched, deptId, err));
    CHECK(dispatched.patientId == "BN900003" && deptId == DepartmentId::ENT);
    CHECK(sys.receptionQueue().size() == 2);
    CHECK(sys.departmentManager().departmentWaitingCount(DepartmentId::ENT) == 1);
    CHECK(sys.departmentManager().departmentLoad(DepartmentId::ENT) == 1);

    // 4. Bắt đầu khám tại khoa Tai Mũi Họng (Đang đợi -> Đang khám)
    string examId;
    CHECK(sys.startNextExamInDepartment(DepartmentId::ENT, examId, err, false));
    CHECK(examId == "BN900003");
    CHECK(sys.visitTracker().statusOf("BN900003") == clinic::VisitStatus::InExam);
    CHECK(sys.departmentManager().departmentWaitingCount(DepartmentId::ENT) == 0);
    CHECK(sys.departmentManager().departmentLoad(DepartmentId::ENT) == 1);

    // 5. Hoàn tất khám (Đang khám -> Đã khám, giảm tải khoa, ghi vào recentCompleted)
    CHECK(sys.finishExamination("BN900003", err, false));
    CHECK(sys.visitTracker().statusOf("BN900003") == clinic::VisitStatus::Done);
    CHECK(sys.departmentManager().departmentLoad(DepartmentId::ENT) == 0);
    CHECK(sys.visitTracker().recentCompleted(5).size() == 1);
    CHECK(sys.visitTracker().recentCompleted(5)[0].patientId() == "BN900003");

    // 6. Kiểm tra TimeIndex phản ánh đúng trạng thái mới
    PatientRecord rec3;
    CHECK(sys.getPatientRecord("BN900003", rec3) && rec3.status == "Đã khám");

    // 7. Lưu và nạp lại CSV tạm
    CHECK(sys.saveToCsv("integration_test_tmp.csv"));
    ClinicSystem reloaded;
    CHECK(reloaded.loadFromCsv("integration_test_tmp.csv", err));
    CHECK(reloaded.patientManager().size() == 3);
    CHECK(reloaded.visitTracker().count(clinic::VisitStatus::Done) == 1);
    CHECK(reloaded.visitTracker().count(clinic::VisitStatus::Waiting) == 2);
    CHECK(reloaded.receptionQueue().size() == 2);
    remove("integration_test_tmp.csv");

    cout << "[PASS] Toàn bộ kiểm thử tích hợp 6 module đạt 100%!\n";
}

// ============================================================================
// BENCHMARK ĐA MODULE (10.000 vs 100.000 BẢN GHI)
// ============================================================================
void runMultiModuleBenchmark() {
    cout << "\n[BENCHMARK] Đánh giá hiệu năng đa module trên N = 10,000 và N = 100,000 bản ghi\n";
    cout << string(82, '-') << "\n";

    const int sizes[2] = {10000, 100000};
    const string statuses[3] = {"Đang đợi", "Đang khám", "Đã khám"};

    for (int s = 0; s < 2; ++s) {
        const int N = sizes[s];
        SimpleArray<PatientRecord> raw;
        raw.reserve(N);
        vector<WaitingEntry> wEntries;
        wEntries.reserve(static_cast<size_t>(N));

        const long long baseTime = 1793500000LL;
        for (int i = 0; i < N; ++i) {
            PatientRecord p;
            p.patient_id = "BN" + to_string(i);
            p.full_name = "Bệnh nhân " + to_string(i);
            p.cccd = "0790" + to_string(10000000 + i);
            p.dob = "1995-01-01";
            p.address = "TP.HCM";
            p.arrival_time = baseTime + (static_cast<long long>(i) * 7919LL) % (30LL * 86400LL);
            p.triage_level = (i % 5) + 1;
            p.department = departmentName(allDepartmentIds[static_cast<size_t>(i % departmentCount)]);
            p.status = statuses[i % 3];
            raw.push_back(p);

            WaitingEntry we{p.patient_id, p.full_name, p.triage_level, p.arrival_time, p.department, 0};
            wEntries.push_back(we);
        }

        // 1. TimeIndex: MergeSort + Binary Search vs Naive Scan
        TimeIndex idx;
        auto t0 = chrono::high_resolution_clock::now();
        idx.buildFromRecords(raw);
        auto t1 = chrono::high_resolution_clock::now();
        double sortMs = chrono::duration<double, milli>(t1 - t0).count();

        const int numRangeQueries = 300;
        auto q0 = chrono::high_resolution_clock::now();
        long long fastSum = 0;
        for (int q = 0; q < numRangeQueries; ++q) {
            long long st = baseTime + (q * 3600LL) % (29LL * 86400LL);
            fastSum += idx.queryByTimeRange(st, st + 3600).size();
        }
        auto q1 = chrono::high_resolution_clock::now();
        double binUs = chrono::duration<double, micro>(q1 - q0).count() / numRangeQueries;

        auto n0 = chrono::high_resolution_clock::now();
        long long naiveSum = 0;
        for (int q = 0; q < numRangeQueries; ++q) {
            long long st = baseTime + (q * 3600LL) % (29LL * 86400LL);
            naiveSum += idx.queryByTimeRangeNaive(st, st + 3600).size();
        }
        auto n1 = chrono::high_resolution_clock::now();
        double naiveUs = chrono::duration<double, micro>(n1 - n0).count() / numRangeQueries;
        CHECK(fastSum == naiveSum);

        // 2. PatientManager: HashTable O(1)
        clinic::PatientManager pm;
        pm.reserve(static_cast<size_t>(N));
        auto h0 = chrono::high_resolution_clock::now();
        for (int i = 0; i < N; ++i) {
            pm.addPatient(clinic::Patient(raw[i].patient_id, raw[i].full_name, raw[i].cccd, raw[i].dob, raw[i].address));
        }
        auto h1 = chrono::high_resolution_clock::now();
        double hashBuildMs = chrono::duration<double, milli>(h1 - h0).count();

        const int numLookups = 2000;
        auto l0 = chrono::high_resolution_clock::now();
        int hashHits = 0;
        for (int q = 0; q < numLookups; ++q) {
            if (pm.findById("BN" + to_string((q * 997) % N)) != nullptr) ++hashHits;
        }
        auto l1 = chrono::high_resolution_clock::now();
        double hashLookupUs = chrono::duration<double, micro>(l1 - l0).count() / numLookups;
        CHECK(hashHits == numLookups);

        // 3. WaitingQueue (Floyd buildHeap O(N)) vs IndexedQueue (N push O(N log N))
        WaitingQueue wq;
        auto w0 = chrono::high_resolution_clock::now();
        wq.buildHeap(wEntries);
        auto w1 = chrono::high_resolution_clock::now();
        double floydMs = chrono::duration<double, milli>(w1 - w0).count();

        IndexedQueue iq(static_cast<size_t>(N));
        auto i0 = chrono::high_resolution_clock::now();
        for (int i = 0; i < N; ++i) {
            iq.push(raw[i].patient_id, raw[i].triage_level, raw[i].arrival_time);
        }
        auto i1 = chrono::high_resolution_clock::now();
        double iqBuildMs = chrono::duration<double, milli>(i1 - i0).count();

        cout << "Quy mô N = " << N << ":\n";
        cout << "  - TimeIndex   : MergeSort = " << fixed << setprecision(2) << sortMs
             << " ms | BinarySearch = " << binUs << " us vs Naive = " << naiveUs
             << " us (Tăng tốc " << setprecision(1) << (binUs > 0 ? naiveUs / binUs : 0.0) << "x)\n";
        cout << "  - HashTable   : Nạp = " << setprecision(2) << hashBuildMs
             << " ms | Tra cứu O(1) = " << hashLookupUs << " us/lần | MaxBucket = "
             << pm.getIdIndex().maxBucketSize() << "\n";
        cout << "  - Priority Q  : WaitingQueue::buildHeap (Floyd O(N)) = " << floydMs
             << " ms | IndexedQueue (N push + Hash) = " << iqBuildMs << " ms\n";
    }
    cout << string(82, '-') << "\n";
}

int main() {
    ClinicSystem sys(15, 1000);
    string err;

    string csvFile = "patients_10k.csv";
    if (!sys.loadFromCsv(csvFile, err)) {
        csvFile = "patients_demo_100.csv";
        if (!sys.loadFromCsv(csvFile, err)) {
            cout << "[Cảnh báo] Không tìm thấy patients_10k.csv hay patients_demo_100.csv.\n";
        }
    }

    printSystemSummary(sys);

    while (true) {
        cout << "\n=========================== MENU CHÍNH ===========================\n";
        cout << " 1. Tra cứu hồ sơ bệnh nhân theo Mã BN / CCCD (HashTable O(1))\n";
        cout << " 2. Tiếp nhận bệnh nhân mới (đồng bộ toàn hệ thống + lưu CSV)\n";
        cout << " 3. Xem Top bệnh nhân ưu tiên trong hàng đợi tiếp nhận\n";
        cout << " 4. Cập nhật mức triage đột xuất (IndexedQueue O(log N))\n";
        cout << " 5. Hoàn tác (Undo) cập nhật triage gần nhất\n";
        cout << " 6. Điều phối bệnh nhân ưu tiên nhất sang chuyên khoa\n";
        cout << " 7. Gọi bệnh nhân tiếp theo tại chuyên khoa vào khám\n";
        cout << " 8. Hoàn tất khám bệnh cho bệnh nhân (Đang khám -> Đã khám)\n";
        cout << " 9. Xem tải hiện tại của 8 chuyên khoa & ca khám xong gần nhất\n";
        cout << "10. Thống kê 8 chuyên khoa & tra cứu khoảng thời gian (TimeIndex)\n";
        cout << "11. Lọc bệnh nhân theo chuyên khoa trong N giờ đầu\n";
        cout << "12. Chuyển file CSV (demo 100 / 10k / 100k)\n";
        cout << "13. Chạy kiểm thử tích hợp toàn hệ thống (Integration Test)\n";
        cout << "14. Benchmark trên file CSV thật (BenchmarkRunner: 10k vs 100k)\n";
        cout << "15. Benchmark cấu trúc dữ liệu trên dữ liệu sinh tự động (10k vs 100k)\n";
        cout << " 0. Thoát\n";
        cout << "Chọn chức năng: ";

        int chon = -1;
        if (!(cin >> chon)) {
            cin.clear();
            cin.ignore(1000, '\n');
            continue;
        }
        cin.ignore();

        if (chon == 0) {
            cout << "Đã thoát chương trình.\n";
            break;
        } else if (chon == 1) {
            cout << "Tìm theo (1. Mã BN | 2. Số CCCD): ";
            int mode = 1;
            cin >> mode;
            cin.ignore();
            string key;
            cout << (mode == 2 ? "Nhập số CCCD: " : "Nhập mã bệnh nhân: ");
            getline(cin, key);

            const clinic::Patient* p = (mode == 2) ? sys.findPatientByCccd(key) : sys.findPatientById(key);
            if (!p) {
                cout << "[Không tìm thấy] Không có bệnh nhân khớp với: " << key << "\n";
            } else {
                p->print(cout);
                cout << "\n";
                PatientRecord rec;
                if (sys.getPatientRecord(p->getPatientId(), rec)) {
                    cout << "  -> Khoa: " << rec.department
                         << " | Mức ưu tiên: " << rec.triage_level
                         << " (" << WaitingQueue::triageLevelToString(rec.triage_level) << ")"
                         << " | Trạng thái: " << rec.status
                         << " | Giờ đến: " << formatTimeVN(rec.arrival_time) << "\n";
                }
            }
        } else if (chon == 2) {
            PatientRecord rec;
            cout << "Mã bệnh nhân (vd BN99999): "; getline(cin, rec.patient_id);
            cout << "Họ tên: ";                    getline(cin, rec.full_name);
            cout << "Số CCCD: ";                   getline(cin, rec.cccd);
            cout << "Ngày sinh (YYYY-MM-DD): ";    getline(cin, rec.dob);
            cout << "Địa chỉ: ";                   getline(cin, rec.address);
            cout << "Mức ưu tiên (1-5): ";         cin >> rec.triage_level;
            cin.ignore();
            rec.department = departmentName(chooseDepartmentId());
            rec.arrival_time = sys.currentTimestamp();

            if (sys.registerNewPatient(rec, err)) {
                cout << "[OK] Đã tiếp nhận " << rec.patient_id << " vào hàng đợi ưu tiên (" << rec.department << ").\n";
            } else {
                cout << "[Lỗi] " << err << "\n";
            }
        } else if (chon == 3) {
            int k = 10;
            cout << "Số lượng bệnh nhân muốn xem (vd 10): ";
            cin >> k;
            cin.ignore();
            if (k < 1) k = 10;

            auto topList = sys.getTopWaiting(static_cast<size_t>(k));
            if (topList.empty()) {
                cout << "Hàng đợi tiếp nhận hiện đang trống.\n";
            } else {
                cout << "\n--- TOP " << topList.size() << " BỆNH NHÂN ƯU TIÊN CAO NHẤT ---\n";
                cout << padRightUtf8("STT", 5)
                     << padRightUtf8("Mã BN", 12)
                     << padRightUtf8("Họ tên", 24)
                     << padRightUtf8("Triage", 8)
                     << padRightUtf8("Thời gian đến", 22)
                     << padRightUtf8("Chuyên khoa", 16) << "\n";
                cout << string(87, '-') << "\n";
                for (size_t i = 0; i < topList.size(); ++i) {
                    const auto& p = topList[i];
                    cout << left << setw(5) << (i + 1)
                         << setw(12) << p.patient_id
                         << padRightUtf8(p.full_name, 24)
                         << setw(8) << p.triage_level
                         << setw(22) << formatTimeVN(p.arrival_time)
                         << padRightUtf8(p.department, 16) << "\n";
                }
            }
        } else if (chon == 4) {
            string id;
            int newLevel = 1;
            cout << "Nhập mã bệnh nhân đang chờ cần đổi triage: ";
            getline(cin, id);
            cout << "Mức triage mới (1 = Tối khẩn .. 5 = Không khẩn): ";
            cin >> newLevel;
            cin.ignore();
            if (sys.updateWaitingTriage(id, newLevel, err)) {
                cout << "[OK] Đã cập nhật triage cho " << id << " -> mức " << newLevel << ".\n";
            } else {
                cout << "[Lỗi] " << err << "\n";
            }
        } else if (chon == 5) {
            UndoRecord u;
            if (sys.undoLastTriageUpdate(u, err)) {
                cout << "[OK] Đã hoàn tác triage của " << u.patientId
                     << ": mức " << u.newTriage << " -> mức " << u.oldTriage << ".\n";
            } else {
                cout << "[Thông báo] " << err << "\n";
            }
        } else if (chon == 6) {
            QueueEntry dispatched;
            DepartmentId targetDept;
            if (sys.dispatchNextFromReception(dispatched, targetDept, err)) {
                cout << "[OK] Đã điều phối bệnh nhân " << dispatched.patientId
                     << " (Mức " << dispatched.triageLevel << ") sang hàng chờ khoa "
                     << departmentName(targetDept) << ".\n";
            } else {
                cout << "[Lỗi] " << err << "\n";
            }
        } else if (chon == 7) {
            DepartmentId deptId = chooseDepartmentId();
            string patientId;
            if (sys.startNextExamInDepartment(deptId, patientId, err)) {
                cout << "[OK] Mời bệnh nhân " << patientId << " vào khám tại khoa "
                     << departmentName(deptId) << " (Trạng thái: Đang khám).\n";
            } else {
                cout << "[Thông báo] " << err << "\n";
            }
        } else if (chon == 8) {
            string id;
            cout << "Nhập mã bệnh nhân hoàn tất khám: ";
            getline(cin, id);
            if (sys.finishExamination(id, err)) {
                cout << "[OK] Đã hoàn tất khám cho " << id << " (Trạng thái: Đã khám).\n";
            } else {
                cout << "[Lỗi] " << err << "\n";
            }
        } else if (chon == 9) {
            printDepartmentLoadTable(sys);
            const auto recent = sys.visitTracker().recentCompleted(10);
            cout << "\n--- CÁC CA KHÁM XONG GẦN NHẤT TRONG PHIÊN (" << recent.size() << ") ---\n";
            if (recent.empty()) {
                cout << "Chưa có ca nào vừa hoàn tất trong phiên làm việc này.\n";
            } else {
                for (size_t i = 0; i < recent.size(); ++i) {
                    cout << "  " << (i + 1) << ". " << recent[i].patientId()
                         << " | Khoa: " << recent[i].department()
                         << " | Xong lúc: " << formatTimeVN(recent[i].finishedAt()) << "\n";
                }
            }
        } else if (chon == 10) {
            printDepartmentStatsTable(sys.timeIndex().getAllDepartmentStats());
            cout << "\nNhập khoảng giờ muốn xem (2 số nguyên dương cách nhau dấu cách, VD: 2 5, Enter để bỏ qua): ";
            string line;
            getline(cin, line);

            if (line.find_first_not_of(" \t\r\n") != string::npos && !sys.timeIndex().empty()) {
                istringstream iss(line);
                long long tuGio = 0, denGio = 0;
                string extra;

                if (!(iss >> tuGio >> denGio) || (iss >> extra) || tuGio < 1 || denGio < tuGio) {
                    cout << "[Lỗi] Vui lòng nhập đúng 2 số nguyên dương cách nhau dấu cách (số sau >= số trước).\n";
                } else {
                    long long minT = sys.timeIndex().getMinTime();
                    long long start = minT + tuGio * 3600LL;
                    long long end = minT + denGio * 3600LL;
                    printPatientTable(sys.timeIndex().queryByTimeRange(start, end), 10);
                }
            }
        } else if (chon == 11) {
            int gio = 24;
            cout << "Nhập số giờ cần xem (vd 24): ";
            cin >> gio;
            cin.ignore();
            string khoa = departmentName(chooseDepartmentId());
            if (!sys.timeIndex().empty()) {
                long long start = sys.timeIndex().getMinTime();
                long long end = start + static_cast<long long>(gio) * 3600;
                printPatientTable(sys.timeIndex().filterByDepartment(start, end, khoa), 15);
            }
        } else if (chon == 12) {
            cout << "Chọn dataset:\n"
                 << "  1. patients_demo_100.csv (100 dòng)\n"
                 << "  2. patients_10k.csv (10,000 dòng)\n"
                 << "  3. patients_100k.csv (100,000 dòng)\n"
                 << "Chọn (1-3): ";
            int ds = 2;
            cin >> ds;
            cin.ignore();
            string file = (ds == 1) ? "patients_demo_100.csv"
                        : (ds == 3) ? "patients_100k.csv"
                                    : "patients_10k.csv";
            auto t0 = chrono::high_resolution_clock::now();
            if (sys.loadFromCsv(file, err)) {
                auto t1 = chrono::high_resolution_clock::now();
                double ms = chrono::duration<double, milli>(t1 - t0).count();
                cout << "[OK] Đã nạp " << file << " trong " << fixed << setprecision(1) << ms << " ms.\n";
                printSystemSummary(sys);
            } else {
                cout << "[Lỗi] " << err << "\n";
            }
        } else if (chon == 13) {
            runIntegrationTest();
        } else if (chon == 14) {
            clinic::BenchmarkRunner::runComparativeBenchmark("patients_10k.csv", "patients_100k.csv");
        } else if (chon == 15) {
            runMultiModuleBenchmark();
        }
    }

    return 0;
}
