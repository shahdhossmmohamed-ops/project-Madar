// ---------------------------------------------------------------------------
//  tracker.js  --  the main Tracker page: globe, side panels, conjunction
//  screening, collision-probability form, filters and clock.
//  All numbers come from the C++ core through Core.*.
// ---------------------------------------------------------------------------
const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => Array.from(r.querySelectorAll(s));
const fmtInt = (n) => Number(n).toLocaleString("en-US");
const SUP = "⁰¹²³⁴⁵⁶⁷⁸⁹";
function fmtPc(p) {
  if (!p) return "0";
  if (p < 1e-15) return "< 10⁻¹⁵";
  const [m, e] = p.toExponential(1).split("e");
  return m + "×10" + String(parseInt(e, 10)).split("").map(c => (c === "-" ? "⁻" : SUP[+c])).join("");
}
const fmtKm = (v) => (v >= 100 ? v.toFixed(0) : v >= 10 ? v.toFixed(1) : v.toFixed(2));
const pad2 = (n) => String(n).padStart(2, "0");
function fmtUtc(unixMin) {
  const d = new Date(unixMin * 60000);
  return d.getUTCFullYear() + "-" + pad2(d.getUTCMonth() + 1) + "-" + pad2(d.getUTCDate()) + " " + pad2(d.getUTCHours()) + ":" + pad2(d.getUTCMinutes()) + ":" + pad2(d.getUTCSeconds()) + " UTC";
}
function fmtDur(min) {
  const a = Math.abs(min);
  if (a < 60) return Math.max(1, Math.round(a)) + "m";
  if (a < 2880) return Math.floor(a / 60) + "h " + pad2(Math.round(a % 60)) + "m";
  return Math.round(a / 1440) + "d";
}
const esc = (s) => String(s).replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));

const App = {
  globe: null, simMin: Date.now() / 60000, speed: 1, paused: false, filter: 0, source: "demo",
  conj: { items: [], meta: null, windowH: 24, thrKm: 1, done: false }, screenToken: 0,
  selectedId: null, selectedConj: null, pathAt: 0, tmp: null,
  expand: { conj: false, debris: false, reentry: false }, reTab: "up", congClass: 0, lastCatalogSize: 0
};

// ------------------------------------------------------------------ data load
function realNowMin() { return Date.now() / 60000; }

function loadDemo(n) {
  App.source = "demo";
  App.simMin = realNowMin();
  Core.loadDemo(n, 42, App.simMin);
  afterCatalogChange(true);
  toast(t("toast_demo", { n: fmtInt(Core.size()) }));
}

function afterCatalogChange(rescreen) {
  rebuildGlobeData();
  renderStaticPanels();
  if (rescreen) startScreening();
}

function rebuildGlobeData() {
  const d = Core.positions(App.simMin, App.filter);
  App.globe.setData(d);
  App.tmp = new Float32Array(d.pos.length);
  if (App.selectedId != null) refreshSelection(false);
}

// ------------------------------------------------------------ side panels
function renderStaticPanels() {
  const s = Core.stats();
  App.stats = s;
  $("#trackedCount").textContent = fmtInt(s.total);
  $("#trackedSub").textContent = t(App.source === "demo" ? "tracked_sub_demo" : "tracked_sub_tle") +
    "  ·  " + fmtInt(s.active) + " / " + fmtInt(s.debris) + " / " + fmtInt(s.rocketBodies);
  const badge = $("#dataBadge");
  badge.textContent = t(App.source === "demo" ? "demo_badge" : "tle_badge");
  badge.className = "badge " + (App.source === "demo" ? "demo" : "tle");
  $("#sourceLine").textContent = t(App.source === "demo" ? "sources_demo" : "sources_tle");

  const dots = [["LEO", "#4fd1ff", s.leo], ["MEO", "#ffc446", s.meo], ["GEO", "#b178ff", s.geo], [t("heo_other"), "#ff6060", s.heo]];
  $("#distList").innerHTML = dots.map(d => `<li><i style="background:${d[1]}"></i>${d[0]}<b>${fmtInt(d[2])}</b></li>`).join("");

  renderCongestion();
  renderDebris();
  renderReentry();
}

function renderCongestion() {
  const c = Core.congestion(App.congClass), name = ["LEO", "MEO", "GEO", "HEO"][App.congClass];
  const el = $("#congLevel");
  el.textContent = t("cong_" + c.level);
  el.style.color = /SEVERE|^HIGH/.test(c.level) ? "var(--red)" : c.level === "LOW" ? "var(--green)" : "var(--orange)";
  $("#congInfo").textContent = App.congClass === 0
    ? t("cong_line", { c: name, lo: fmtInt(c.shellLo), hi: fmtInt(c.shellHi), n: fmtInt(c.count), d: c.density.toExponential(2) })
    : t("cong_line_nb", { lo: fmtInt(c.shellLo), hi: fmtInt(c.shellHi), n: fmtInt(c.count) });
}

function renderDebris() {
  const d = Core.debrisSources(15);
  $("#debrisCount").textContent = fmtInt(d.sources);
  const items = App.expand.debris ? d.items : d.items.slice(0, 5);
  $("#debrisList").innerHTML = items.length
    ? items.map(i => `<div class="row high"><div class="l1"><span>${esc(i.name)}</span><b>${fmtInt(i.fragments)}</b></div><div class="l2"><span>${t("debris_frag")}</span></div></div>`).join("")
    : `<div class="sub">${t("debris_none")}</div>`;
  $("#debrisMore").textContent = t(App.expand.debris ? "show_less" : "show_more");
  $("#debrisMore").hidden = d.items.length <= 5;
}

function renderReentry() {
  const list = $("#reentryList");
  if (App.reTab === "rec") {
    $("#reentryCount").textContent = "";
    list.innerHTML = `<div class="sub">${t("reentry_recent")}</div>`;
    $("#reentryMore").hidden = true;
    return;
  }
  const r = Core.reentry(15);
  $("#reentryCount").textContent = t("reentry_count", { n: fmtInt(r.total) });
  const items = App.expand.reentry ? r.items : r.items.slice(0, 3);
  list.innerHTML = items.length ? items.map(i => {
    const hrs = i.hours, soon = hrs < 24, txt = hrs < 48 ? Math.floor(hrs) + "h " + pad2(Math.round((hrs % 1) * 60)) + "m" : hrs < 24 * 365 ? Math.round(hrs / 24) + "d" : "> 1y";
    return `<div class="row ${soon ? "critical" : "high"}" data-id="${i.id}"><div class="l1"><span>${esc(i.name)}</span><b style="color:${soon ? "var(--red)" : "var(--orange)"}">${txt}</b></div>
      <div class="l2"><span>${i.large ? `<span class="tag large">${t("large")}</span> ` : ""}${fmtInt(Math.round(i.alt))} km · ${i.inc.toFixed(1)}°</span></div></div>`;
  }).join("") : `<div class="sub">${t("reentry_none")}</div>`;
  $("#reentryMore").textContent = t(App.expand.reentry ? "show_less" : "show_more");
  $("#reentryMore").hidden = r.items.length <= 3;
}

// -------------------------------------------------------- conjunction screening
function startScreening() {
  const token = ++App.screenToken;
  const win = +$("#conjWindow").value, thr = +$("#conjThr").value;
  App.conj = { items: [], meta: null, windowH: win, thrKm: thr, done: false };
  $("#conjSub").textContent = t("conj_sub", { h: win, km: thr });
  if (Core.size() === 0) {
    $("#conjCount").textContent = "0";
    $("#conjList").innerHTML = `<div class="sub">${t("conj_empty_cat")}</div>`;
    $("#conjProgress").hidden = true; $("#conjMore").hidden = true;
    App.conj.done = true; renderTicker();
    return;
  }
  Core.screenBegin(App.simMin, win * 60, 30, thr);
  $("#conjProgress").hidden = false;
  $("#conjCount").textContent = "…";
  const bar = $("#conjProgress i");
  (function step() {
    if (token !== App.screenToken) return;
    const t0 = performance.now();
    let done = false;
    while (!done && performance.now() - t0 < 14) done = Core.screenAdvance(6);
    const p = Math.round(Core.screenProgress() * 100);
    bar.style.width = p + "%";
    $("#conjList").innerHTML = `<div class="sub">${t("conj_running", { p })}</div>`;
    if (!done) { setTimeout(step, 0); return; }
    const r = Core.screenFinish(400);
    App.conj.items = r.items; App.conj.meta = r; App.conj.done = true; App.conj.total = r.total;
    $("#conjProgress").hidden = true;
    renderConjunctions();
    renderTicker();
  })();
}

function levelClass(l) { return l.toLowerCase(); }

function renderConjunctions() {
  const c = App.conj;
  $("#conjCount").textContent = fmtInt(c.total ?? c.items.length);
  const items = App.expand.conj ? c.items.slice(0, 25) : c.items.slice(0, 3);
  $("#conjList").innerHTML = items.length ? items.map((i, k) => {
    const dt = i.tca - App.simMin, w = Math.max(6, Math.min(100, 100 + Math.log10(Math.max(i.pc, 1e-12)) * 11));
    return `<div class="row ${levelClass(i.level)}" data-k="${k}">
      <div class="l1"><span>${esc(i.nameA)} × ${esc(i.nameB)}</span><b>${dt >= 0 ? "" : "−"}${fmtDur(dt)}</b></div>
      <div class="l2"><span>${fmtKm(i.missKm)} km</span><span>Pc ${fmtPc(i.pc)}</span><div class="pbar"><i style="width:${w}%"></i></div><span class="tag ${levelClass(i.level)}">${t("level_" + i.level)}</span></div></div>`;
  }).join("") : `<div class="sub">${t("conj_none")}</div>`;
  $("#conjMore").hidden = c.items.length <= 3;
  $("#conjMore").textContent = t(App.expand.conj ? "show_less" : "show_more");
}

function renderTicker() {
  const items = App.conj.items.slice(0, 12);
  const tk = $("#ticker");
  tk.style.visibility = items.length ? "visible" : "hidden";
  const html = items.map(i => `<span>⚠ ${t("conj_word")} ${esc(i.nameA)} × ${esc(i.nameB)} — ${fmtKm(i.missKm)} km — ${fmtUtc(i.tca)}</span>`).join("");
  $("#tickerTrack").innerHTML = html + html;
}

// ----------------------------------------------------------- selection / card
function selectObject(id, fly = true) {
  const o = Core.get(id);
  if (!o) return;
  App.selectedId = id; App.selectedConj = null;
  App.globe.setLink(null, null);
  refreshSelection(fly);
}

function refreshSelection(fly) {
  const g = App.globe;
  if (App.selectedConj) { showConjCard(App.selectedConj, fly); return; }
  const o = Core.get(App.selectedId);
  if (!o) { clearSelection(); return; }
  g.setPath(Core.orbitPath(o.id, App.simMin, 200));
  App.pathAt = performance.now();
  if (fly) flyTo(Core.state(o.id, App.simMin));
  renderObjCard(o);
}

function flyTo(s) {
  if (!s) return;
  const g = App.globe, r = Math.hypot(s.x, s.y, s.z);
  g.yaw = Math.atan2(s.y, s.x); g.pitch = Math.max(-1.2, Math.min(1.2, Math.asin(s.z / r)));
  g.dist = Math.max(11000, Math.min(g.dist, r * 2.4)); g.lastInput = performance.now();
}

function renderObjCard(o) {
  const s = Core.state(o.id, App.simMin) || { alt: 0, speed: 0 };
  const card = $("#objCard");
  card.hidden = false;
  card.innerHTML = `<h4><span>${esc(o.name)}</span><button class="mini" id="cardClose">${t("close")}</button></h4>
    <div class="grid">
      <div><span>${t("id")}</span><b>${o.id}</b></div><div><span>${t("type")}</span><b>${t("t_" + o.type)}</b></div>
      <div><span>${t("class")}</span><b>${o.class}</b></div><div><span>${t("alt_now")}</span><b id="cardAlt">${fmtInt(Math.round(s.alt))} ${t("km")}</b></div>
      <div><span>${t("speed")}</span><b id="cardSpd">${s.speed.toFixed(2)} ${t("kms")}</b></div><div><span>${t("period")}</span><b>${o.period.toFixed(1)} ${t("min")}</b></div>
      <div><span>${t("inc")}</span><b>${o.inc.toFixed(2)}°</b></div><div><span>${t("ecc")}</span><b>${o.ecc.toFixed(5)}</b></div>
      <div><span>${t("perigee")}</span><b>${fmtInt(Math.round(o.perigee))} ${t("km")}</b></div><div><span>${t("apogee")}</span><b>${fmtInt(Math.round(o.apogee))} ${t("km")}</b></div>
    </div>
    <div class="acts"><button class="btn" id="cardEdit">${t("edit_in_catalog")}</button></div>`;
  $("#cardClose").onclick = clearSelection;
  $("#cardEdit").onclick = () => { showPage("catalog"); Catalog.openEdit(o.id); };
}

function showConjCard(c, fly) {
  const g = App.globe;
  const sa = Core.state(c.idA, c.tca), sb = Core.state(c.idB, c.tca);
  App.selectedId = null;
  g.setPath(null);
  const card = $("#objCard");
  card.hidden = false;
  card.innerHTML = `<h4><span>⚠ ${esc(c.nameA)} × ${esc(c.nameB)}</span><button class="mini" id="cardClose">${t("close")}</button></h4>
    <div class="grid">
      <div><span>TCA</span><b>${fmtUtc(c.tca)}</b></div><div><span>${t("miss")}</span><b>${fmtKm(c.missKm)} ${t("km")}</b></div>
      <div><span>${t("rel")}</span><b>${c.relSpeed.toFixed(2)} ${t("kms")}</b></div><div><span>Pc</span><b>${fmtPc(c.pc)}</b></div>
      <div><span>σ</span><b>${c.sigma.toFixed(2)} ${t("km")}</b></div><div><span>NORAD</span><b>${c.idA} / ${c.idB}</b></div>
      <div><span></span><b></b></div><div><span></span><b class="tag ${levelClass(c.level)}">${t("level_" + c.level)}</b></div>
    </div>`;
  $("#cardClose").onclick = clearSelection;
  if (fly && sa) flyTo(sa);
}

function clearSelection() {
  App.selectedId = null; App.selectedConj = null;
  App.globe.setPath(null); App.globe.setMarkers([], [0, 0, 0, 0], 0); App.globe.setLink(null, null);
  $("#objCard").hidden = true;
}

function focusConjunction(c) {
  App.selectedConj = c; App.selectedId = null;
  App.simMin = c.tca; App.paused = true; $("#timeBtn").textContent = t("play");
  rebuildGlobeData();
  showConjCard(c, true);
}

// ----------------------------------------------------------------- pair form
function resolveObject(q) {
  q = q.trim();
  if (!q) return null;
  if (/^\d+$/.test(q)) { const o = Core.get(parseInt(q, 10)); if (o) return o; }
  const r = Core.search(q, 1);
  return r.length ? r[0] : null;
}

function computePair() {
  const out = $("#pcResult");
  out.hidden = false;
  const qa = $("#pcA").value, qb = $("#pcB").value;
  if (!qa.trim() || !qb.trim()) { out.innerHTML = `<div class="err">${t("err_pick")}</div>`; return; }
  const a = resolveObject(qa), b = resolveObject(qb);
  if (!a) { out.innerHTML = `<div class="err">${t("err_notfound", { q: esc(qa) })}</div>`; return; }
  if (!b) { out.innerHTML = `<div class="err">${t("err_notfound", { q: esc(qb) })}</div>`; return; }
  out.innerHTML = `<div class="sub">…</div>`;
  setTimeout(() => {
    const r = Core.pair(a.id, b.id, App.simMin, +$("#pcWindow").value * 1440);
    if (!r.valid) { out.innerHTML = `<div class="err">${esc(r.error)}</div>`; return; }
    const ev = r.events.slice(0, 5).map((e, k) => `<div class="row ${levelClass(e.level)}" data-k="${k}"><div class="l1"><span>${fmtUtc(e.tca)}</span><b>${fmtKm(e.missKm)} km</b></div>
      <div class="l2"><span>Pc ${fmtPc(e.pc)}</span><span class="tag ${levelClass(e.level)}">${t("level_" + e.level)}</span></div></div>`).join("");
    out.innerHTML = `<div class="kv"><span>${esc(r.nameA)}</span><span>×</span><span>${esc(r.nameB)}</span></div>
      <div class="kv"><span>${t("pc_min_sep")}</span><b>${fmtKm(r.minSeparation)} km</b></div>
      <div class="kv"><span>${t("pc_approaches")}</span><b>${r.closeApproaches}</b></div>
      <div class="kv"><span>${t("pc_max")}</span><b>${fmtPc(r.maxPc)}</b></div>
      <div class="kv"><span>${t("pc_cum")}</span><b>${fmtPc(r.cumulativePc)}</b></div>
      ${r.events.length ? `<div class="lbl">${t("pc_events")}</div><div class="list" id="pcEvents">${ev}</div>` : `<div class="sub">${t("pc_none")}</div>`}`;
    App.pairEvents = r.events;
    App.pairNames = [r.nameA, r.nameB];
    $$("#pcEvents .row").forEach(el => el.onclick = () => {
      const e = App.pairEvents[+el.dataset.k];
      focusConjunction({ ...e, nameA: App.pairNames[0], nameB: App.pairNames[1] });
    });
  }, 20);
}

// ------------------------------------------------------------------ main loop
function frame(now) {
  const g = App.globe;
  const dt = Math.min(0.1, (now - (App.lastFrame || now)) / 1000);
  App.lastFrame = now;
  if (!App.paused) App.simMin += dt * App.speed / 60;
  $("#clockText").textContent = fmtUtc(App.simMin);
  g.setTime(App.simMin);

  if (document.body.classList.contains("nonglobe")) { requestAnimationFrame(frame); return; }  // other pages: nothing to draw
  if (g.n && now - (App.lastPos || 0) > (g.n > 9000 ? 200 : 70)) {
    App.lastPos = now;
    const n = Core.positionsOnly(App.simMin, App.filter, App.tmp);
    if (n === g.n) g.updatePositions(App.tmp);
  }
  // selection marker, refreshed orbit path
  if (App.selectedId != null) {
    const s = Core.state(App.selectedId, App.simMin);
    if (s) {
      g.setMarkers([[s.x, s.y, s.z]], [255, 255, 255, 255], 11 + 2 * Math.sin(now / 250));
      const a = $("#cardAlt"), v = $("#cardSpd");
      if (a) a.textContent = fmtInt(Math.round(s.alt)) + " " + t("km");
      if (v) v.textContent = s.speed.toFixed(2) + " " + t("kms");
    }
    if (now - App.pathAt > 15000) { g.setPath(Core.orbitPath(App.selectedId, App.simMin, 200)); App.pathAt = now; }
  } else if (App.selectedConj) {
    const c = App.selectedConj, a = Core.state(c.idA, App.simMin), b = Core.state(c.idB, App.simMin);
    if (a && b) {
      g.setMarkers([[a.x, a.y, a.z], [b.x, b.y, b.z]], [255, 80, 90, 255], 11 + 2 * Math.sin(now / 200));
      g.setLink([a.x, a.y, a.z], [b.x, b.y, b.z]);
    }
  }
  g.render(now);
  requestAnimationFrame(frame);
}

// ----------------------------------------------------------------------- init
function initTracker(globe) {
  App.globe = globe;
  globe.onClick = (x, y) => {
    const i = globe.pick(x, y);
    if (i >= 0) selectObject(globe.ids[i]); else if (!App.selectedConj) clearSelection();
  };

  // search box
  let timer = null;
  const box = $("#searchInput"), dd = $("#searchResults");
  box.addEventListener("input", () => {
    clearTimeout(timer);
    timer = setTimeout(() => {
      const q = box.value.trim();
      if (!q) { dd.hidden = true; return; }
      const r = Core.search(q, 8);
      dd.innerHTML = r.length ? r.map(o => `<div data-id="${o.id}"><span>${esc(o.name)}</span><small>${o.id} · ${o.class}</small></div>`).join("")
        : `<div><small>—</small></div>`;
      dd.hidden = false;
    }, 120);
  });
  dd.addEventListener("click", (e) => {
    const row = e.target.closest("[data-id]");
    if (!row) return;
    selectObject(+row.dataset.id); dd.hidden = true; box.value = "";
  });
  document.addEventListener("click", (e) => { if (!e.target.closest(".search")) dd.hidden = true; });

  // lists
  $("#conjList").addEventListener("click", (e) => {
    const row = e.target.closest("[data-k]");
    if (row) focusConjunction(App.conj.items[+row.dataset.k]);
  });
  $("#reentryList").addEventListener("click", (e) => { const r = e.target.closest("[data-id]"); if (r) selectObject(+r.dataset.id); });
  $("#conjMore").onclick = () => { App.expand.conj = !App.expand.conj; renderConjunctions(); };
  $("#debrisMore").onclick = () => { App.expand.debris = !App.expand.debris; renderDebris(); };
  $("#reentryMore").onclick = () => { App.expand.reentry = !App.expand.reentry; renderReentry(); };
  $("#conjWindow").onchange = $("#conjThr").onchange = () => startScreening();

  $$("#congTabs button").forEach(b => b.onclick = () => {
    $$("#congTabs button").forEach(x => x.classList.toggle("on", x === b));
    App.congClass = +b.dataset.c; renderCongestion();
  });
  $$("#reTabs button").forEach(b => b.onclick = () => {
    $$("#reTabs button").forEach(x => x.classList.toggle("on", x === b));
    App.reTab = b.dataset.r; renderReentry();
  });
  $$("#filters button").forEach(b => b.onclick = () => {
    $$("#filters button").forEach(x => x.classList.toggle("on", x === b));
    App.filter = +b.dataset.f; rebuildGlobeData();
  });

  $("#pcGo").onclick = computePair;
  [$("#pcA"), $("#pcB")].forEach(i => i.addEventListener("keydown", e => { if (e.key === "Enter") computePair(); }));

  // time and data controls
  $("#timeBtn").onclick = () => { App.paused = !App.paused; $("#timeBtn").textContent = t(App.paused ? "play" : "pause"); };
  $("#speedSel").onchange = (e) => { App.speed = +e.target.value; };
  $("#nowBtn").onclick = () => { App.simMin = realNowMin(); App.paused = false; $("#timeBtn").textContent = t("pause"); App.speed = 1; $("#speedSel").value = "1"; startScreening(); };
  $("#demoBtn").onclick = () => { clearSelection(); loadDemo(+$("#demoSize").value); };
  $("#tleBtn").onclick = () => $("#tleFile").click();
  $("#tleFile").onchange = async (e) => {
    const f = e.target.files[0];
    e.target.value = "";
    if (!f) return;
    let txt;
    try { txt = await f.text(); } catch (err) { toast(t("err_file"), true); return; }
    const r = Core.loadTle(txt, true);
    if (!r.added) { toast(t("tle_none"), true); if (Core.size() === 0) loadDemo(+$("#demoSize").value); return; }
    clearSelection();
    App.source = "tle";
    // use the newest element-set epoch as "now" so the sample is propagated sensibly
    App.simMin = realNowMin();
    afterCatalogChange(true);
    toast(t("tle_loaded", { n: fmtInt(r.added), r: r.rejected, d: r.duplicates }));
  };

  document.addEventListener("langchange", () => {
    if (!App.stats) return;
    renderStaticPanels(); if (App.conj.done) { renderConjunctions(); renderTicker(); }
    $("#conjSub").textContent = t("conj_sub", { h: App.conj.windowH, km: App.conj.thrKm });
    $("#timeBtn").textContent = t(App.paused ? "play" : "pause");
    if (App.selectedId != null) refreshSelection(false); else if (App.selectedConj) showConjCard(App.selectedConj, false);
  });

  requestAnimationFrame(frame);
}

const Tracker = {
  afterCatalogChange: () => { App.screenToken++; clearSelection(); afterCatalogChange(true); },
  selectObject
};
