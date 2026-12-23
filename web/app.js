const $ = (id) => document.getElementById(id);

function showToast(msg, isOk = true) {
  const el = $("toast");
  if (!el) return;
  el.textContent = msg;
  el.className = `toast ${isOk ? "ok" : "err"}`;
  clearTimeout(showToast._timer);
  showToast._timer = setTimeout(() => el.classList.add("hidden"), 4000);
}

// 1. Tổng quan KPI
async function loadSummary() {
  const res = await fetch("/api/summary");
  const d = await res.json();
  $("kpiTotal").textContent = d.total;
  $("kpiWaiting").textContent = d.waiting;
  $("kpiInExam").textContent = d.inExam;
  $("kpiDone").textContent = d.done;
  $("kpiQueue").textContent = d.queueSize;
  $("kpiUndo").textContent = d.undoCount;
}

// 2. Top hàng đợi ưu tiên (có hỗ trợ chọn limit)
async function loadWaiting() {
  const limitEl = $("waitingLimit");
  const limit = limitEl ? limitEl.value : 15;
  const res = await fetch(`/api/waiting?limit=${encodeURIComponent(limit)}`);
  const list = await res.json();
  const tbody = $("waitingBody");
  if (!list.length) {
    tbody.innerHTML = '<tr><td colspan="5" class="muted">Hàng đợi trống.</td></tr>';
    return;
  }
  tbody.innerHTML = list.map(p => `
    <tr>
      <td><strong>${p.id}</strong></td>
      <td>${p.name}</td>
      <td><span class="badge t${p.triage}">Mức ${p.triage}</span></td>
      <td>${p.department}</td>
      <td>${p.status}</td>
    </tr>
  `).join("");
}

// 3. Tải 8 chuyên khoa + nút Gọi khám tiếp theo
async function loadDepartments() {
  const res = await fetch("/api/departments");
  const list = await res.json();
  $("deptGrid").innerHTML = list.map(d => `
    <div class="dept-card">
      <h3>${d.name}</h3>
      <div class="dept-meta">
        <span>Chờ: <strong>${d.waiting}</strong></span>
        <span>Đang khám: <strong>${d.inExam}</strong></span>
        <span>Tải: <strong>${d.totalLoad}</strong></span>
      </div>
      <button class="btn primary" style="margin-top:8px;width:100%;"
              onclick="startExam(${d.idx}, '${d.name.replace(/'/g, "\\'")}')">
        Gọi khám tiếp theo
      </button>
    </div>
  `).join("");
}

async function startExam(deptIdx, deptName) {
  const res = await fetch("/api/start-exam", {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: new URLSearchParams({ deptIdx })
  });
  const d = await res.json();
  if (d.ok) {
    showToast(`Mời ${d.patientId} vào khám tại khoa ${deptName}`);
    refreshAll();
  } else {
    showToast(d.error || "Không có bệnh nhân chờ", false);
  }
}

// 4. Các ca vừa khám xong gần nhất
async function loadRecentCompleted() {
  const box = $("recentCompletedBox");
  if (!box) return;
  const res = await fetch("/api/recent-completed?limit=10");
  const list = await res.json();
  if (!list.length) {
    box.className = "result-box muted";
    box.textContent = "Chưa có ca nào vừa hoàn tất trong phiên này.";
    return;
  }
  box.className = "result-box";
  box.innerHTML = list
    .map(id => `<span class="badge t4" style="margin-right:6px;display:inline-block;margin-bottom:4px;">${id}</span>`)
    .join("");
}

// 5. Thống kê 8 chuyên khoa từ TimeIndex
async function loadTimeStats() {
  const tbody = $("timeStatsBody");
  if (!tbody) return;
  const res = await fetch("/api/time-stats");
  const list = await res.json();
  if (!list.length) {
    tbody.innerHTML = '<tr><td colspan="7" class="muted">Chưa có dữ liệu thống kê.</td></tr>';
    return;
  }
  tbody.innerHTML = list.map(s => `
    <tr>
      <td><strong>${s.department}</strong></td>
      <td>${s.total}</td>
      <td>${s.waiting}</td>
      <td>${s.inProgress}</td>
      <td>${s.completed}</td>
      <td>${s.critical}</td>
      <td>${Number(s.percent).toFixed(1)}%</td>
    </tr>
  `).join("");
}

// 6. Xóa hồ sơ bệnh nhân
async function removePatient(id) {
  if (!confirm(`Xác nhận xóa hồ sơ ${id}?`)) return;
  const res = await fetch("/api/patients/remove", {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: new URLSearchParams({ id })
  });
  const d = await res.json();
  if (d.ok) {
    showToast(`Đã xóa hồ sơ ${id}`);
    const box = $("searchResult");
    box.className = "result-box muted";
    box.textContent = `Đã xóa hồ sơ ${id}.`;
    refreshAll();
  } else {
    showToast(d.error || "Xóa thất bại", false);
  }
}

// 7. Làm mới toàn bộ giao diện
async function refreshAll() {
  try {
    await Promise.all([
      loadSummary(),
      loadWaiting(),
      loadDepartments(),
      loadRecentCompleted(),
      loadTimeStats()
    ]);
  } catch (e) {
    showToast("Không kết nối được tới server C++!", false);
  }
}

// --- Đăng ký các sự kiện ---

$("btnRefresh").addEventListener("click", refreshAll);

if ($("waitingLimit")) {
  $("waitingLimit").addEventListener("change", loadWaiting);
}

if ($("btnLoadCsv")) {
  $("btnLoadCsv").addEventListener("click", async () => {
    const file = $("csvSelect").value;
    const res = await fetch("/api/load", {
      method: "POST",
      headers: { "Content-Type": "application/x-www-form-urlencoded" },
      body: new URLSearchParams({ file })
    });
    const d = await res.json();
    if (d.ok) {
      showToast(`Đã nạp dataset ${d.file}`);
      refreshAll();
    } else {
      showToast(d.error || "Không nạp được CSV", false);
    }
  });
}

// Tra cứu nhanh O(1)
$("searchForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const mode = $("searchMode").value;
  const q = $("searchQuery").value.trim();
  const box = $("searchResult");
  const res = await fetch(`/api/search?mode=${encodeURIComponent(mode)}&q=${encodeURIComponent(q)}`);
  const d = await res.json();
  if (!res.ok) {
    box.className = "result-box muted";
    box.textContent = d.error || "Không tìm thấy bệnh nhân.";
    return;
  }
  box.className = "result-box";
  box.innerHTML = `
    <strong>${d.name}</strong> (${d.id})<br/>
    CCCD: ${d.cccd || "(không có)"} &bull; Khoa: ${d.department}<br/>
    Ưu tiên: <strong>Mức ${d.triage}</strong> &bull; Trạng thái: <strong>${d.status}</strong><br/>
    <button class="btn warning" style="margin-top:8px;" onclick="removePatient('${d.id}')">Xóa hồ sơ</button>
  `;
});

// Thêm bệnh nhân mới
$("addPatientForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const newId = $("newId").value.trim();
  const body = new URLSearchParams({
    id: newId,
    name: $("newName").value.trim(),
    cccd: $("newCccd").value.trim(),
    dob: $("newDob") ? $("newDob").value.trim() : "",
    address: $("newAddress") ? $("newAddress").value.trim() : "",
    department: $("newDept").value,
    triage: $("newTriage").value
  });
  const res = await fetch("/api/patients", {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body
  });
  const d = await res.json();
  if (d.ok) {
    showToast(`Đã tiếp nhận bệnh nhân ${newId}`);
    e.target.reset();
    refreshAll();
  } else {
    showToast(d.error || "Thêm thất bại", false);
  }
});

// Đổi mức ưu tiên đột xuất (Triage)
$("triageForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const id = $("triageId").value.trim();
  const level = $("triageLevel").value;
  const res = await fetch("/api/triage", {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: new URLSearchParams({ id, level })
  });
  const d = await res.json();
  if (d.ok) {
    showToast(`Đã cập nhật ưu tiên cho ${id} → Mức ${level}`);
    refreshAll();
  } else {
    showToast(d.error || "Cập nhật thất bại", false);
  }
});

// Undo Triage
$("btnUndo").addEventListener("click", async () => {
  const res = await fetch("/api/undo", { method: "POST" });
  const d = await res.json();
  if (d.ok) {
    showToast("Đã hoàn tác (Undo) thao tác đổi triage gần nhất!");
    refreshAll();
  } else {
    showToast(d.error || "Không thể Undo", false);
  }
});

// Điều phối bệnh nhân tiếp theo
$("btnDispatch").addEventListener("click", async () => {
  const res = await fetch("/api/dispatch", { method: "POST" });
  const d = await res.json();
  if (d.ok) {
    showToast(`Đã điều phối ${d.patientId} sang khoa ${d.department}`);
    refreshAll();
  } else {
    showToast(d.error || "Điều phối thất bại", false);
  }
});

// Hoàn tất khám
$("finishExamForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const id = $("finishId").value.trim();
  const res = await fetch("/api/finish-exam", {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: new URLSearchParams({ id })
  });
  const d = await res.json();
  if (d.ok) {
    showToast(`Đã hoàn tất khám cho ${id}`);
    e.target.reset();
    refreshAll();
  } else {
    showToast(d.error || "Không thể hoàn tất khám", false);
  }
});

// Lưu CSV
$("btnSaveCsv").addEventListener("click", async () => {
  const res = await fetch("/api/save", { method: "POST" });
  const d = await res.json();
  if (d.ok) showToast(`Đã lưu dữ liệu vào ${d.file}`);
  else showToast(d.error || "Lưu CSV thất bại", false);
});

// Lọc bệnh nhân theo N giờ đầu & chuyên khoa (TimeIndex)
if ($("timeFilterForm")) {
  $("timeFilterForm").addEventListener("submit", async (e) => {
    e.preventDefault();
    const hours = $("filterHours").value || 24;
    const dept = $("filterDept").value;
    const res = await fetch(
      `/api/time-filter?hours=${encodeURIComponent(hours)}&dept=${encodeURIComponent(dept)}`
    );
    const list = await res.json();
    const tbody = $("timeFilterBody");
    if (!list.length) {
      tbody.innerHTML = '<tr><td colspan="5" class="muted">Không có bệnh nhân phù hợp.</td></tr>';
      return;
    }
    tbody.innerHTML = list.map(p => `
      <tr>
        <td><strong>${p.id}</strong></td>
        <td>${p.name}</td>
        <td><span class="badge t${p.triage}">Mức ${p.triage}</span></td>
        <td>${p.department}</td>
        <td>${p.status}</td>
      </tr>
    `).join("");
  });
}

// Khởi chạy lần đầu
refreshAll();