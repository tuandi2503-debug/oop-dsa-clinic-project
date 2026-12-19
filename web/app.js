const $ = (id) => document.getElementById(id);

function showToast(msg, isOk = true) {
  const el = $("toast");
  el.textContent = msg;
  el.className = `toast ${isOk ? "ok" : "err"}`;
  setTimeout(() => el.classList.add("hidden"), 4000);
}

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

async function loadWaiting() {
  const res = await fetch("/api/waiting?limit=15");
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

async function loadDepartments() {
  const res = await fetch("/api/departments");
  const list = await res.json();
  $("deptGrid").innerHTML = list.map(d => `
    <div class="dept-card">
      <h3>${d.name}</h3>
      <div class="dept-meta"><span>Chờ: <strong>${d.waiting}</strong></span><span>Đang khám: <strong>${d.inExam}</strong></span><span>Tải: <strong>${d.totalLoad}</strong></span></div>
    </div>
  `).join("");
}

async function refreshAll() {
  try {
    await Promise.all([loadSummary(), loadWaiting(), loadDepartments()]);
  } catch (e) {
    showToast("Không kết nối được tới server C++!", false);
  }
}

$("btnRefresh").addEventListener("click", refreshAll);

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
    CCCD: ${d.cccd} &bull; Khoa: ${d.department}<br/>
    Ưu tiên: <strong>Mức ${d.triage}</strong> &bull; Trạng thái: <strong>${d.status}</strong>
  `;
});

$("triageForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const id = $("triageId").value.trim();
  const level = $("triageLevel").value;
  const res = await fetch("/api/triage", {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: `id=${encodeURIComponent(id)}&level=${encodeURIComponent(level)}`
  });
  const d = await res.json();
  if (d.ok) {
    showToast(`Đã cập nhật ưu tiên cho ${id} → Mức ${level}`);
    refreshAll();
  } else {
    showToast(d.error || "Cập nhật thất bại", false);
  }
});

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

refreshAll();
// Thêm bệnh nhân mới
$("addPatientForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const body = new URLSearchParams({
    id: $("newId").value.trim(),
    name: $("newName").value.trim(),
    cccd: $("newCccd").value.trim(),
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
    showToast(`Đã tiếp nhận bệnh nhân ${$("newId").value.trim()}`);
    e.target.reset();
    refreshAll();
  } else {
    showToast(d.error || "Thêm thất bại", false);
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