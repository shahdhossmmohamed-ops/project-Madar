// ---------------------------------------------------------------------------
//  catalog.js  --  Catalogue page: list / search / sort / add / edit / delete
//  and the AVL altitude-band query.  Every operation is executed by C++.
// ---------------------------------------------------------------------------
const Catalog = (() => {
  const S = { page: 0, size: 25, key: 1, asc: true, q: "" };
  const COLS = [
    ["col_id", "id", 0], ["col_name", "name", 1], ["col_type", "type", null], ["col_class", "class", null],
    ["col_perigee", "perigee", 2], ["col_apogee", "apogee", null], ["col_period", "period", 3], ["col_inc", "inc", 4]
  ];
  let editing = null;

  function render() {
    const head = $("#catTable thead"), body = $("#catTable tbody");
    head.innerHTML = "<tr>" + COLS.map(c => `<th class="${c[2] !== null ? "sortable" : ""}" data-k="${c[2]}">${t(c[0])}${c[2] === S.key && !S.q ? (S.asc ? " ▲" : " ▼") : ""}</th>`).join("") + "<th></th></tr>";
    $$("th.sortable", head).forEach(th => th.onclick = () => {
      const k = +th.dataset.k;
      if (S.key === k) S.asc = !S.asc; else { S.key = k; S.asc = true; }
      $("#catSortKey").value = S.key; $("#catSortDir").value = S.asc ? "1" : "0";
      S.page = 0; render();
    });

    const t0 = performance.now();
    let items = [], total = 0, label = "";
    if (S.q) {
      items = Core.search(S.q, 500); total = items.length;
      items = items.slice(S.page * S.size, (S.page + 1) * S.size);
    } else {
      const r = Core.sorted(S.key, S.asc, S.page * S.size, S.size);
      items = r.items || []; total = r.total || 0;
      label = r.ok ? t("sorted_in", { ms: (performance.now() - t0).toFixed(1) }) : "";
    }
    $("#catOpTime").textContent = label;
    if (!total) {
      body.innerHTML = `<tr><td colspan="9" class="sub" style="padding:18px">${S.q ? "—" : t("empty_cat")}</td></tr>`;
    } else {
      body.innerHTML = items.map(o => `<tr>
        <td>${o.id}</td><td>${esc(o.name)}</td><td>${t("t_" + o.type)}</td><td>${o.class}</td>
        <td>${fmtInt(Math.round(o.perigee))}</td><td>${fmtInt(Math.round(o.apogee))}</td><td>${o.period.toFixed(1)}</td><td>${o.inc.toFixed(2)}</td>
        <td><button class="a" data-act="show" data-id="${o.id}">◎</button><button class="a" data-act="edit" data-id="${o.id}">${t("edit")}</button><button class="a d" data-act="del" data-id="${o.id}">${t("del")}</button></td></tr>`).join("");
    }
    const pages = Math.max(1, Math.ceil(total / S.size));
    $("#catPage").textContent = `${t("page")} ${S.page + 1} ${t("of")} ${pages}  ·  ${fmtInt(total)}`;
    $("#catPrev").disabled = S.page === 0; $("#catNext").disabled = S.page >= pages - 1;
  }

  // ---- add / edit dialog ------------------------------------------------------
  const FIELDS = [
    ["id", "f_id", "number"], ["name", "f_name", "text"], ["type", "f_type", "select"], ["inc", "f_inc", "number"],
    ["raan", "f_raan", "number"], ["ecc", "f_ecc", "number"], ["argp", "f_argp", "number"], ["ma", "f_ma", "number"],
    ["mm", "f_mm", "number"], ["radius", "f_radius", "number"]
  ];

  function openDialog(obj) {
    editing = obj ? obj.id : null;
    const v = obj || { id: "", name: "", type: "ACTIVE", inc: 51.6, raan: 0, ecc: 0.001, argp: 0, ma: 0, mm: 15.5, radius: "" };
    $("#modalTitle").textContent = t(obj ? "edit" : "add_obj");
    $("#modalForm").innerHTML = FIELDS.map(f => {
      if (f[2] === "select")
        return `<label>${t(f[1])}<select name="type">${["ACTIVE", "DEBRIS", "ROCKET_BODY"].map(x => `<option value="${x}" ${v.type === x ? "selected" : ""}>${t("t_" + x)}</option>`).join("")}</select></label>`;
      const dis = obj && f[0] === "id" ? "disabled" : "";
      return `<label>${t(f[1])}<input name="${f[0]}" type="${f[2]}" step="any" value="${esc(v[f[0]] ?? "")}" ${dis}></label>`;
    }).join("");
    $("#modalErr").textContent = "";
    $("#modal").hidden = false;
    const first = $("#modalForm input:not([disabled])"); if (first) first.focus();
  }

  function save() {
    const f = $("#modalForm"), g = (n) => f.elements[n].value;
    const num = (n) => (g(n).trim() === "" ? NaN : Number(g(n)));
    const o = {
      id: editing ?? num("id"), name: g("name").trim(), type: ["ACTIVE", "DEBRIS", "ROCKET_BODY"].indexOf(g("type")),
      inc: num("inc"), raan: num("raan"), ecc: num("ecc"), argp: num("argp"), ma: num("ma"), mm: num("mm"),
      radius: g("radius").trim() === "" ? 0 : Number(g("radius")), epoch: realNowMin()
    };
    const required = ["id", "inc", "raan", "ecc", "argp", "ma", "mm"];
    for (const k of required) {
      if (!Number.isFinite(o[k])) { $("#modalErr").textContent = "⚠ " + t(FIELDS.find(x => x[0] === k)[1]) + " ?"; return; }
    }
    if (!Number.isInteger(o.id) || o.id <= 0) { $("#modalErr").textContent = "⚠ " + t("f_id") + " ?"; return; }
    const t0 = performance.now();
    const r = editing ? Core.update(o) : Core.add(o);
    if (!r.ok) { $("#modalErr").textContent = "⚠ " + r.message; return; }
    $("#modal").hidden = true;
    toast(t(editing ? "op_updated" : "op_added") + "  (" + (performance.now() - t0).toFixed(2) + " ms)");
    Tracker.afterCatalogChange();
    render();
  }

  function del(id) {
    if (!confirm(t("confirm_del", { id }))) return;
    const r = Core.remove(id);
    toast(r.ok ? t("op_deleted") : r.message, !r.ok);
    if (r.ok) { Tracker.afterCatalogChange(); render(); }
  }

  function band() {
    const lo = parseFloat($("#bandLo").value), hi = parseFloat($("#bandHi").value);
    if (!(lo >= 0) || !(hi >= lo)) { $("#bandResult").textContent = "⚠ 0 ≤ from ≤ to"; $("#bandList").innerHTML = ""; return; }
    const t0 = performance.now();
    const r = Core.band(lo, hi, 25);
    const ms = (performance.now() - t0).toFixed(2);
    $("#bandResult").textContent = t("band_result", { n: fmtInt(r.count), lo, hi, ms });
    $("#bandList").innerHTML = r.items.map(o => `<div class="row high" data-id="${o.id}"><div class="l1"><span>${esc(o.name)}</span><b>${o.id}</b></div><div class="l2"><span>${fmtInt(Math.round(o.perigee))}–${fmtInt(Math.round(o.apogee))} km</span><span>${o.class}</span></div></div>`).join("");
  }

  function init() {
    $("#catSearch").addEventListener("input", (e) => { S.q = e.target.value.trim(); S.page = 0; render(); });
    $("#catSortKey").onchange = (e) => { S.key = +e.target.value; S.page = 0; render(); };
    $("#catSortDir").onchange = (e) => { S.asc = e.target.value === "1"; S.page = 0; render(); };
    $("#catPrev").onclick = () => { if (S.page > 0) { S.page--; render(); } };
    $("#catNext").onclick = () => { S.page++; render(); };
    $("#catAdd").onclick = () => openDialog(null);
    $("#modalCancel").onclick = () => { $("#modal").hidden = true; };
    $("#modalSave").onclick = save;
    $("#modalForm").addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); save(); } });
    $("#catTable tbody").addEventListener("click", (e) => {
      const b = e.target.closest("button[data-act]");
      if (!b) return;
      const id = +b.dataset.id;
      if (b.dataset.act === "edit") openDialog(Core.get(id));
      else if (b.dataset.act === "del") del(id);
      else { showPage("tracker"); selectObject(id); }
    });
    $("#bandGo").onclick = band;
    $("#bandList").addEventListener("click", (e) => { const r = e.target.closest("[data-id]"); if (r) { showPage("tracker"); selectObject(+r.dataset.id); } });
    document.addEventListener("langchange", () => { if ($("#page-catalog").classList.contains("active")) render(); });
  }

  return { init, render, openEdit: (id) => openDialog(Core.get(id)), band };
})();
