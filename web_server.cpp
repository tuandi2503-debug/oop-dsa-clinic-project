#define _WIN32_WINNT 0x0A00
#define CPPHTTPLIB_NO_EXCEPTIONS
#include "httplib.h"
#include "ClinicSystem.h"

#include <iostream>
#include <sstream>
#include <string>

using namespace std;

string escJson(const string& s) {
    string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out += c;
    }
    return out;
}

int main() {
    ClinicSystem sys(15, 1000);
    string err;
    if (!sys.loadFromCsv("patients_10k.csv", err)) {
        sys.loadFromCsv("patients_demo_100.csv", err);
    }

    httplib::Server svr;
    svr.set_mount_point("/", "./web");

    // 1. Tổng quan KPI
    svr.Get("/api/summary", [&](const httplib::Request&, httplib::Response& res) {
        const auto& vt = sys.visitTracker();
        ostringstream os;
        os << "{"
           << "\"total\":" << sys.patientManager().size() << ","
           << "\"waiting\":" << vt.count(clinic::VisitStatus::Waiting) << ","
           << "\"inExam\":" << vt.count(clinic::VisitStatus::InExam) << ","
           << "\"done\":" << vt.count(clinic::VisitStatus::Done) << ","
           << "\"queueSize\":" << sys.receptionQueue().size() << ","
           << "\"undoCount\":" << sys.receptionQueue().undoCount() << ","
           << "\"deptLoad\":" << sys.departmentManager().totalLoad()
           << "}";
        res.set_content(os.str(), "application/json; charset=utf-8");
    });

    // 2. Top bệnh nhân ưu tiên
    svr.Get("/api/waiting", [&](const httplib::Request& req, httplib::Response& res) {
        size_t limit = req.has_param("limit") ? static_cast<size_t>(stoi(req.get_param_value("limit"))) : 15;
        auto list = sys.getTopWaiting(limit);
        ostringstream os;
        os << "[";
        for (size_t i = 0; i < list.size(); ++i) {
            if (i) os << ",";
            const auto& p = list[i];
            os << "{"
               << "\"id\":\"" << escJson(p.patient_id) << "\","
               << "\"name\":\"" << escJson(p.full_name) << "\","
               << "\"triage\":" << p.triage_level << ","
               << "\"department\":\"" << escJson(p.department) << "\","
               << "\"status\":\"" << escJson(p.status) << "\""
               << "}";
        }
        os << "]";
        res.set_content(os.str(), "application/json; charset=utf-8");
    });

    // 3. Tra cứu O(1) theo Mã BN hoặc CCCD
    svr.Get("/api/search", [&](const httplib::Request& req, httplib::Response& res) {
        string q = req.get_param_value("q");
        string mode = req.get_param_value("mode");
        const clinic::Patient* p = (mode == "cccd") ? sys.findPatientByCccd(q) : sys.findPatientById(q);
        if (!p) {
            res.status = 404;
            res.set_content("{\"error\":\"Không tìm thấy\"}", "application/json; charset=utf-8");
            return;
        }
        PatientRecord rec;
        sys.getPatientRecord(p->getPatientId(), rec);
        ostringstream os;
        os << "{"
           << "\"id\":\"" << escJson(p->getPatientId()) << "\","
           << "\"name\":\"" << escJson(p->getFullName()) << "\","
           << "\"cccd\":\"" << escJson(p->getCccd()) << "\","
           << "\"dob\":\"" << escJson(rec.dob) << "\","
           << "\"address\":\"" << escJson(rec.address) << "\","
           << "\"department\":\"" << escJson(rec.department) << "\","
           << "\"triage\":" << rec.triage_level << ","
           << "\"status\":\"" << escJson(rec.status) << "\""
           << "}";
        res.set_content(os.str(), "application/json; charset=utf-8");
    });

    // 4. Tiếp nhận bệnh nhân mới
    svr.Post("/api/patients", [&](const httplib::Request& req, httplib::Response& res) {
        PatientRecord rec;
        rec.patient_id   = req.get_param_value("id");
        rec.full_name    = req.get_param_value("name");
        rec.cccd         = req.get_param_value("cccd");
        rec.dob          = req.has_param("dob") ? req.get_param_value("dob") : "";
        rec.address      = req.has_param("address") ? req.get_param_value("address") : "";
        rec.department   = req.get_param_value("department");
        rec.triage_level = stoi(req.get_param_value("triage"));
        rec.status       = "Đang đợi";
        string e;
        bool ok = sys.registerNewPatient(rec, e);
        res.set_content(ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 5. Cập nhật thông tin hồ sơ bệnh nhân
    svr.Post("/api/patients/update", [&](const httplib::Request& req, httplib::Response& res) {
        string id      = req.get_param_value("id");
        string name    = req.get_param_value("name");
        string cccd    = req.get_param_value("cccd");
        string dob     = req.has_param("dob") ? req.get_param_value("dob") : "";
        string address = req.has_param("address") ? req.get_param_value("address") : "";
        string e;
        bool ok = sys.updatePatientInfo(id, name, cccd, dob, address, e);
        res.set_content(ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 6. Xóa / hủy hồ sơ bệnh nhân
    svr.Post("/api/patients/remove", [&](const httplib::Request& req, httplib::Response& res) {
        string id = req.get_param_value("id");
        string e;
        bool ok = sys.removePatient(id, e);
        res.set_content(ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 7. Đổi triage đột xuất
    svr.Post("/api/triage", [&](const httplib::Request& req, httplib::Response& res) {
        string id = req.get_param_value("id");
        int level = stoi(req.get_param_value("level"));
        string e;
        bool ok = sys.updateWaitingTriage(id, level, e);
        res.set_content(ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 8. Undo thao tác đổi triage gần nhất
    svr.Post("/api/undo", [&](const httplib::Request&, httplib::Response& res) {
        UndoRecord u;
        string e;
        bool ok = sys.undoLastTriageUpdate(u, e);
        res.set_content(ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 9. Điều phối bệnh nhân tiếp theo từ tiếp nhận sang chuyên khoa
    svr.Post("/api/dispatch", [&](const httplib::Request&, httplib::Response& res) {
        QueueEntry d;
        DepartmentId dept;
        string e;
        bool ok = sys.dispatchNextFromReception(d, dept, e);
        if (!ok) {
            res.set_content("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}", "application/json; charset=utf-8");
            return;
        }
        res.set_content("{\"ok\":true,\"patientId\":\"" + escJson(d.patientId) +
                        "\",\"department\":\"" + escJson(departmentName(dept)) + "\"}",
                        "application/json; charset=utf-8");
    });

    // 10. Gọi bệnh nhân tiếp theo vào khám tại chuyên khoa
    svr.Post("/api/start-exam", [&](const httplib::Request& req, httplib::Response& res) {
        int deptIdx = stoi(req.get_param_value("deptIdx"));
        string patientId, e;
        bool ok = sys.startNextExamInDepartment(static_cast<DepartmentId>(deptIdx), patientId, e);
        res.set_content(ok ? ("{\"ok\":true,\"patientId\":\"" + escJson(patientId) + "\"}")
                           : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 11. Hoàn tất khám cho bệnh nhân
    svr.Post("/api/finish-exam", [&](const httplib::Request& req, httplib::Response& res) {
        string id = req.get_param_value("id");
        string e;
        bool ok = sys.finishExamination(id, e);
        res.set_content(ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 12. Thống kê tải 8 chuyên khoa
    svr.Get("/api/departments", [&](const httplib::Request&, httplib::Response& res) {
        auto stats = sys.departmentManager().statistics();
        ostringstream os;
        os << "[";
        for (size_t i = 0; i < stats.size(); ++i) {
            if (i) os << ",";
            const auto& s = stats[i];
            size_t inExam = (s.totalLoad >= s.waitingCount) ? (s.totalLoad - s.waitingCount) : 0;
            os << "{"
               << "\"idx\":" << i << ","
               << "\"name\":\"" << escJson(s.name) << "\","
               << "\"waiting\":" << s.waitingCount << ","
               << "\"inExam\":" << inExam << ","
               << "\"totalLoad\":" << s.totalLoad
               << "}";
        }
        os << "]";
        res.set_content(os.str(), "application/json; charset=utf-8");
    });

    // 13. Danh sách ca vừa khám xong gần đây
    svr.Get("/api/recent-completed", [&](const httplib::Request& req, httplib::Response& res) {
        size_t limit = req.has_param("limit")
            ? static_cast<size_t>(stoi(req.get_param_value("limit")))
            : 15;
        auto list = sys.visitTracker().recentCompleted(limit);
        ostringstream os;
        os << "[";
        for (size_t i = 0; i < list.size(); ++i) {
            if (i) os << ",";
            os << "\"" << escJson(list[i].patientId()) << "\"";
        }
        os << "]";
        res.set_content(os.str(), "application/json; charset=utf-8");
    });

    // 14. Lưu dữ liệu ra file CSV
    svr.Post("/api/save", [&](const httplib::Request& req, httplib::Response& res) {
        string path = req.has_param("file") ? req.get_param_value("file") : "";
        bool ok = sys.saveToCsv(path);
        string saved = path.empty() ? sys.currentCsvPath() : path;
        res.set_content(ok ? ("{\"ok\":true,\"file\":\"" + escJson(saved) + "\"}")
                           : "{\"ok\":false,\"error\":\"Không thể lưu file CSV\"}",
                        "application/json; charset=utf-8");
    });

    // 15. Chuyển file CSV (100 / 10k / 100k)
    svr.Post("/api/load", [&](const httplib::Request& req, httplib::Response& res) {
        string file = req.has_param("file") ? req.get_param_value("file") : "patients_10k.csv";
        string e;
        bool ok = sys.loadFromCsv(file, e);
        res.set_content(ok ? ("{\"ok\":true,\"file\":\"" + escJson(file) + "\"}")
                           : ("{\"ok\":false,\"error\":\"" + escJson(e) + "\"}"),
                        "application/json; charset=utf-8");
    });

    // 16. Thống kê 8 chuyên khoa từ TimeIndex
    svr.Get("/api/time-stats", [&](const httplib::Request&, httplib::Response& res) {
        auto stats = sys.timeIndex().getAllDepartmentStats();
        ostringstream os;
        os << "[";
        for (int i = 0; i < stats.size(); ++i) {
            if (i) os << ",";
            const auto& s = stats[i];
            os << "{"
               << "\"department\":\"" << escJson(s.department) << "\","
               << "\"total\":" << s.total << ","
               << "\"waiting\":" << s.waiting << ","
               << "\"inProgress\":" << s.in_progress << ","
               << "\"completed\":" << s.completed << ","
               << "\"critical\":" << s.critical << ","
               << "\"percent\":" << s.percent
               << "}";
        }
        os << "]";
        res.set_content(os.str(), "application/json; charset=utf-8");
    });

    // 17. Tra cứu bệnh nhân trong N giờ đầu & lọc theo chuyên khoa
    svr.Get("/api/time-filter", [&](const httplib::Request& req, httplib::Response& res) {
        int hours = req.has_param("hours") ? stoi(req.get_param_value("hours")) : 24;
        string dept = req.has_param("dept") ? req.get_param_value("dept") : "";
        int limit = req.has_param("limit") ? stoi(req.get_param_value("limit")) : 30;
        if (sys.timeIndex().empty()) {
            res.set_content("[]", "application/json; charset=utf-8");
            return;
        }
        long long start = sys.timeIndex().getMinTime();
        long long end = start + static_cast<long long>(hours) * 3600;
        auto ds = dept.empty()
            ? sys.timeIndex().queryByTimeRange(start, end)
            : sys.timeIndex().filterByDepartment(start, end, dept);
        int n = (ds.size() < limit) ? ds.size() : limit;
        ostringstream os;
        os << "[";
        for (int i = 0; i < n; ++i) {
            if (i) os << ",";
            const auto& p = ds[i];
            os << "{"
               << "\"id\":\"" << escJson(p.patient_id) << "\","
               << "\"name\":\"" << escJson(p.full_name) << "\","
               << "\"triage\":" << p.triage_level << ","
               << "\"department\":\"" << escJson(p.department) << "\","
               << "\"status\":\"" << escJson(p.status) << "\""
               << "}";
        }
        os << "]";
        res.set_content(os.str(), "application/json; charset=utf-8");
    });

    cout << "Clinic Web UI dang chay tai: http://localhost:8080\n";
    svr.listen("127.0.0.1", 8080);
    return 0;
}