// =====================================================================
//  test_IndexedQueue.cpp  -  Test cho IndexedQueue
//  Bien dich:
//     g++ -std=c++11 -Wall -Wextra test_IndexedQueue.cpp IndexedQueue.cpp -o test
// Khong dung assert nen van dung khi bien dich voi -DNDEBUG / Release.
// =====================================================================
#include "IndexedQueue.h"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

static int g_fail = 0;
static int g_checks = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        ++g_checks;                                                        \
        if (!(cond)) {                                                     \
            ++g_fail;                                                      \
            std::cerr << "FAILED (line " << __LINE__ << "): " #cond "\n"; \
        }                                                                  \
    } while (0)

// Bo sinh so ngau nhien co dinh (giong nhau tren moi may)
static unsigned long long g_rng = 88172645463325252ULL;
static unsigned rnd(unsigned n) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return static_cast<unsigned>((g_rng >> 11) % n);
}

// ---- Mo hinh tham chieu don gian (de so sanh ket qua ngau nhien) ----
struct ModelUndo { std::string id; long long seq; int oldT; };
struct Model {
    std::vector<QueueEntry> items;
    std::vector<ModelUndo> undo;
    size_t limit;
    long long seq;
    explicit Model(size_t lim) : limit(lim), seq(0) {}

    static bool bef(const QueueEntry& a, const QueueEntry& b) {
        if (a.triageLevel != b.triageLevel) return a.triageLevel < b.triageLevel;
        if (a.arrivalTime != b.arrivalTime) return a.arrivalTime < b.arrivalTime;
        return a.seq < b.seq;
    }
    int find(const std::string& id) const {
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].patientId == id) return static_cast<int>(i);
        return -1;
    }
    int best() const {
        if (items.empty()) return -1;
        size_t b = 0;
        for (size_t i = 1; i < items.size(); ++i)
            if (bef(items[i], items[b])) b = i;
        return static_cast<int>(b);
    }
};

int main() {
    // ---------- 1. Co ban ----------
    {
        IndexedQueue q;
        CHECK(q.empty() && q.top() == 0);
        CHECK(q.push("P1", 3, parseArrivalTime("2025-01-01 08:00:00")));
        CHECK(q.push("P2", 4, parseArrivalTime("2025-01-01 08:05:00")));
        CHECK(q.push("P3", 3, parseArrivalTime("2025-01-01 07:50:00")));
        CHECK(q.push("P4", 5, parseArrivalTime("2025-01-01 07:00:00")));
        CHECK(q.size() == 4);
        CHECK(q.top()->patientId == "P3");
        CHECK(!q.push("P1", 1, 20250101080000LL));          // trung id
        CHECK(!q.push("", 1, 20250101080000LL));            // id rong
        CHECK(!q.push("X", 0, 20250101080000LL));           // triage sai
        CHECK(!q.push("X", 6, 20250101080000LL));
        CHECK(!q.push("X", 3, -1));                         // thoi gian sai
        CHECK(!q.pushTimeStr("X", 3, "khong phai ngay"));
        CHECK(q.pushTimeStr("P5", 2, "2025-01-01 09:00"));
        CHECK(q.top()->patientId == "P5");

        CHECK(q.updateTriage("P2", 1));
        CHECK(q.top()->patientId == "P2");
        CHECK(!q.updateTriage("P2", 1));                    // khong doi
        CHECK(!q.updateTriage("P2", 9));                    // gia tri sai
        CHECK(!q.updateTriage("NOPE", 1));                  // khong ton tai

        UndoRecord r;
        CHECK(q.undo(&r));
        CHECK(r.patientId == "P2" && r.oldTriage == 4 && r.newTriage == 1);
        CHECK(q.getTriage("P2") == 4);
        CHECK(q.getTriage("NOPE") == -1);
        CHECK(q.isValid());

        QueueEntry e;
        CHECK(q.getEntry("P3", e) && e.triageLevel == 3);
        CHECK(!q.getEntry("NOPE", e));

        CHECK(q.updateTriage("P4", 1));
        CHECK(q.pop(e) && e.patientId == "P4");
        CHECK(!q.undo(&r));                                 // P4 da roi hang
        CHECK(q.remove("P1") && !q.contains("P1"));
        CHECK(!q.remove("P1"));
        CHECK(q.isValid());
        CHECK(q.pop(e) && e.patientId == "P5");
        CHECK(q.pop(e) && e.patientId == "P3");
        CHECK(q.pop(e) && e.patientId == "P2");
        CHECK(q.empty() && !q.pop(e));
    }

    // ---------- 2. parseArrivalTime ----------
    CHECK(parseArrivalTime("2025-01-05 08:30:00") == 20250105083000LL);
    CHECK(parseArrivalTime("2025-01-05 08:30") == 20250105083000LL);
    CHECK(parseArrivalTime("2025-01-05T08:30:15") == 20250105083015LL);
    CHECK(parseArrivalTime("2025-1-5 8:5") == 20250105080500LL);
    CHECK(parseArrivalTime("2025/01/05 08:30") == 20250105083000LL);
    CHECK(parseArrivalTime("05/01/2025 08:30") == 20250105083000LL);
    CHECK(parseArrivalTime("05-01-2025") == 20250105000000LL);
    CHECK(parseArrivalTime("2025-01-05") == 20250105000000LL);
    CHECK(parseArrivalTime("  2025-01-05 08:30:00  ") == 20250105083000LL);
    CHECK(parseArrivalTime("2025-01-05 08:30:00.123") == 20250105083000LL);
    CHECK(parseArrivalTime("2024-02-29 12:30:00") == 20240229123000LL);
    CHECK(parseArrivalTime("2025-02-29 12:30:00") == -1);
    CHECK(parseArrivalTime("2025-04-31 12:30:00") == -1);
    CHECK(parseArrivalTime("2025-13-01 12:30:00") == -1);
    CHECK(parseArrivalTime("2025-00-10 12:30:00") == -1);
    CHECK(parseArrivalTime("2025-01-00 12:30:00") == -1);
    CHECK(parseArrivalTime("2025-01-01 24:00:00") == -1);
    CHECK(parseArrivalTime("2025-01-01 12:60:00") == -1);
    CHECK(parseArrivalTime("2025-01-01 12:30:60") == -1);
    CHECK(parseArrivalTime("2025-01-01 12") == -1);
    CHECK(parseArrivalTime("2025-01-01T") == -1);
    CHECK(parseArrivalTime("2025-01-01 12:30:00 abc") == -1);
    CHECK(parseArrivalTime("2025-01-01 12:30:00.") == -1);
    CHECK(parseArrivalTime("2025-01-01x12:30") == -1);
    CHECK(parseArrivalTime("25-01-01") == -1);
    CHECK(parseArrivalTime("20250101") == -1);
    CHECK(parseArrivalTime("") == -1);
    CHECK(parseArrivalTime("   ") == -1);
    CHECK(parseArrivalTime("abc") == -1);
    CHECK(parseArrivalTime("12345-01-01") == -1);
    CHECK(parseArrivalTime("2025-01") == -1);
    CHECK(parseArrivalTime("2025-01-01 123:30") == -1);
    // thu tu thoi gian dung
    CHECK(parseArrivalTime("2025-01-01 08:00") < parseArrivalTime("2025-01-01 08:01"));
    CHECK(parseArrivalTime("2024-12-31 23:59") < parseArrivalTime("2025-01-01 00:00"));

    // ---------- 3. Pha hoa: cung triage, cung gio -> vao truoc ra truoc ----------
    {
        IndexedQueue q;
        for (int i = 0; i < 50; ++i)
            CHECK(q.push("S" + std::to_string(i), 3, 20250101080000LL));
        QueueEntry e;
        for (int i = 0; i < 50; ++i) {
            CHECK(q.pop(e));
            CHECK(e.patientId == "S" + std::to_string(i));
        }
    }

    // ---------- 4. Undo khong hoan tac nham luot cho moi ----------
    {
        IndexedQueue q;
        QueueEntry e;
        UndoRecord r;
        q.push("A", 4, 20250101080000LL);
        CHECK(q.updateTriage("A", 1));
        CHECK(q.pop(e) && e.patientId == "A");
        q.push("A", 5, 20250101090000LL);                   // quay lai, luot moi
        CHECK(!q.undo(&r));                                  // khong duoc dung vao luot moi
        CHECK(q.getTriage("A") == 5);
    }

    // ---------- 5. Gioi han Undo (0, nho, vong tron, tang truong) ----------
    {
        IndexedQueue q0(16, 0);
        q0.push("Z", 3, 20250101080000LL);
        CHECK(q0.updateTriage("Z", 1));
        CHECK(!q0.canUndo() && q0.undoCount() == 0);

        IndexedQueue q3(16, 3);
        q3.push("Y", 5, 20250101080000LL);
        int lv[] = {4, 3, 2, 1, 2, 3};
        for (int i = 0; i < 6; ++i) CHECK(q3.updateTriage("Y", lv[i]));
        CHECK(q3.undoCount() == 3);
        UndoRecord r;
        // 3 thao tac cuoi: 2->1, 1->2, 2->3 ; hoan tac nguoc: ve 2, ve 1, ve 2
        CHECK(q3.undo(&r) && r.oldTriage == 2 && q3.getTriage("Y") == 2);
        CHECK(q3.undo(&r) && r.oldTriage == 1 && q3.getTriage("Y") == 1);
        CHECK(q3.undo(&r) && r.oldTriage == 2 && q3.getTriage("Y") == 2);
        CHECK(!q3.undo(&r));

        IndexedQueue qb(16, 100);                            // vuot 16 o ban dau
        qb.push("W", 5, 20250101080000LL);
        for (int i = 0; i < 80; ++i) CHECK(qb.updateTriage("W", (i % 2 == 0) ? 1 : 2));
        CHECK(qb.undoCount() == 80);
        for (int i = 0; i < 80; ++i) CHECK(qb.undo(0));
        CHECK(qb.getTriage("W") == 5 && !qb.canUndo());
    }

    // ---------- 6. at / clear / copySorted ----------
    {
        IndexedQueue q;
        bool caught = false;
        try { q.at(0); } catch (const std::out_of_range&) { caught = true; }
        CHECK(caught);

        q.push("a", 3, 20250101080000LL);
        q.push("b", 1, 20250101090000LL);
        q.push("c", 3, 20250101070000LL);
        q.push("d", 2, 20250101100000LL);
        CHECK(q.at(0).patientId == "b");
        QueueEntry out[10];
        CHECK(q.copySorted(out, 10) == 4);
        CHECK(out[0].patientId == "b" && out[1].patientId == "d" &&
              out[2].patientId == "c" && out[3].patientId == "a");
        CHECK(q.copySorted(out, 2) == 2 && out[1].patientId == "d");
        CHECK(q.copySorted(out, 0) == 0 && q.copySorted(0, 5) == 0);
        CHECK(q.size() == 4);

        q.updateTriage("a", 1);
        q.clear();
        CHECK(q.empty() && !q.canUndo() && q.top() == 0 && q.isValid());
        CHECK(q.push("a", 3, 20250101080000LL));            // dung lai binh thuong
        CHECK(q.top()->patientId == "a");
    }

    // ---------- 7. Ngau nhien so voi mo hinh tham chieu ----------
    {
        const size_t LIM = 25;
        IndexedQueue q(16, LIM);
        Model m(LIM);
        int nextId = 0;
        bool ok = true;

        for (int step = 0; step < 30000 && ok; ++step) {
            unsigned op = rnd(100);
            if (op < 35) {                                   // push
                std::string id = "R" + std::to_string(rnd(400));  // id hay trung
                int tr = 1 + static_cast<int>(rnd(5));
                long long at = 20250101000000LL + rnd(500);
                bool exp = (m.find(id) < 0);
                bool got = q.push(id, tr, at);
                if (exp != got) ok = false;
                if (exp) {
                    QueueEntry e;
                    e.patientId = id; e.triageLevel = tr; e.arrivalTime = at; e.seq = m.seq++;
                    m.items.push_back(e);
                }
                ++nextId;
            } else if (op < 55) {                            // pop
                QueueEntry e;
                int b = m.best();
                bool got = q.pop(e);
                if (got != (b >= 0)) ok = false;
                if (got && b >= 0) {
                    if (e.patientId != m.items[static_cast<size_t>(b)].patientId) ok = false;
                    m.items.erase(m.items.begin() + b);
                }
            } else if (op < 65) {                            // remove
                std::string id = "R" + std::to_string(rnd(400));
                int pos = m.find(id);
                bool got = q.remove(id);
                if (got != (pos >= 0)) ok = false;
                if (pos >= 0) m.items.erase(m.items.begin() + pos);
            } else if (op < 90) {                            // updateTriage
                std::string id = "R" + std::to_string(rnd(400));
                int nl = 1 + static_cast<int>(rnd(5));
                int pos = m.find(id);
                bool exp = (pos >= 0 && m.items[static_cast<size_t>(pos)].triageLevel != nl);
                bool got = q.updateTriage(id, nl);
                if (got != exp) ok = false;
                if (exp) {
                    QueueEntry& it = m.items[static_cast<size_t>(pos)];
                    ModelUndo u; u.id = id; u.seq = it.seq; u.oldT = it.triageLevel;
                    m.undo.push_back(u);
                    if (m.undo.size() > m.limit) m.undo.erase(m.undo.begin());
                    it.triageLevel = nl;
                }
            } else {                                         // undo
                bool exp = false;
                while (!m.undo.empty()) {
                    ModelUndo u = m.undo.back();
                    m.undo.pop_back();
                    int pos = m.find(u.id);
                    if (pos < 0 || m.items[static_cast<size_t>(pos)].seq != u.seq) continue;
                    m.items[static_cast<size_t>(pos)].triageLevel = u.oldT;
                    exp = true;
                    break;
                }
                bool got = q.undo(0);
                if (got != exp) ok = false;
            }

            if (q.size() != m.items.size()) ok = false;
            int b = m.best();
            if (b < 0) { if (q.top() != 0) ok = false; }
            else if (!q.top() || q.top()->patientId != m.items[static_cast<size_t>(b)].patientId) ok = false;
            if (step % 500 == 0 && !q.isValid()) ok = false;
        }
        CHECK(ok);
        CHECK(q.isValid());
        (void)nextId;
    }

    // ---------- 8. Stress 100.000 benh nhan ----------
    {
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        IndexedQueue big;
        for (int i = 0; i < 100000; ++i)
            CHECK(big.push("ID" + std::to_string(i), 1 + (i * 7) % 5,
                           20250101000000LL + i));
        for (int i = 0; i < 100000; i += 3) {
            // updateTriage tra false neu muc khong doi (i chia het cho 5 da la muc 1)
            bool changes = (1 + (i * 7) % 5) != 1;
            CHECK(big.updateTriage("ID" + std::to_string(i), 1) == changes);
        }
        CHECK(big.isValid());

        // Undo 1000 thao tac gan nhat (gioi han mac dinh)
        CHECK(big.undoCount() == 1000);
        for (int k = 0; k < 1000; ++k) { bool u = big.undo(0); CHECK(u); }
        CHECK(!big.canUndo() && big.isValid());

        QueueEntry e;
        int prevT = 0;
        long long prevA = 0, prevS = -1;
        size_t cnt = 0;
        while (big.pop(e)) {
            bool inOrder = e.triageLevel > prevT ||
                           (e.triageLevel == prevT &&
                            (e.arrivalTime > prevA ||
                             (e.arrivalTime == prevA && e.seq > prevS)));
            CHECK(inOrder);
            prevT = e.triageLevel; prevA = e.arrivalTime; prevS = e.seq;
            ++cnt;
        }
        CHECK(cnt == 100000 && big.empty());
        long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - t0).count();
        std::cout << "Stress 100k: " << ms << " ms\n";
    }

    std::cout << "=================================\n";
    if (g_fail == 0) {
        std::cout << " ALL " << g_checks << " CHECKS PASSED\n";
        std::cout << " INDEXED QUEUE WORKS CORRECTLY\n";
    } else {
        std::cout << " " << g_fail << " / " << g_checks << " CHECKS FAILED\n";
    }
    std::cout << "=================================\n";
    return g_fail == 0 ? 0 : 1;
}

