// ---------------------------------------------------------------------------
//  lab.js  --  Data Structures Lab.  Four small live instances of the SAME C++
//  structures used by the tracker, with step-by-step visualisation, plus a
//  benchmark and a complexity table.
// ---------------------------------------------------------------------------
const Lab = (() => {
  const NS = "http://www.w3.org/2000/svg";
  const val = (root) => { const v = $(".v", root).value.trim(); return v === "" || !Number.isInteger(+v) ? null : +v; };
  const setMsg = (root, text, bad) => { const m = $(".msg", root); m.textContent = text; m.className = "msg" + (bad ? " bad" : ""); };
  const stat = (pairs) => pairs.map(p => `${p[0]}: <b>${p[1]}</b>`).join(" &nbsp; ");
  const randInt = (n) => Math.floor(Math.random() * n);
  // The C++ core answers in English; translate its messages when the UI is Arabic.
  const MSG_AR = {
    "Inserted.": "تم الإدراج.",
    "Key already exists - nothing changed.": "المفتاح موجود بالفعل - لم يتغير شيء.",
    "The tree is empty - nothing to delete.": "الشجرة فارغة - لا شيء للحذف.",
    "Deleted.": "تم الحذف.",
    "Key not found.": "المفتاح غير موجود.",
    "Pushed and sifted up.": "تمت الإضافة وصُعِّد العنصر لمكانه.",
    "Popped the maximum and sifted down.": "أُخرج الأكبر ونُزِّل العنصر الأخير لمكانه.",
    "The queue is empty - nothing to pop.": "الطابور فارغ - لا شيء للإخراج.",
    "Key already exists.": "المفتاح موجود بالفعل.",
    "Inserted - load factor passed 0.75, the table REHASHED (buckets doubled).": "تم الإدراج - تجاوز معامل التحميل 0.75 فأُعيدت التجزئة (تضاعفت الخانات).",
    "The table is empty - nothing to delete.": "الجدول فارغ - لا شيء للحذف."
  };
  function tm(msg) {
    if (I18N.lang !== "ar" || !msg) return msg;
    if (MSG_AR[msg]) return MSG_AR[msg];
    let m = /^Found in bucket (\d+)\.$/.exec(msg);
    if (m) return "وُجد في الخانة " + m[1] + ".";
    m = /^Not found \(it would live in bucket (\d+)\)\.$/.exec(msg);
    if (m) return "غير موجود (كان سيوجد في الخانة " + m[1] + ").";
    return msg;
  }
  const badInt = () => "⚠ " + t("bad_int");

  // ============================== AVL ==============================
  const avl = {
    root: null, tree: null, lastR: null,
    draw(r) {
      const svg = $("svg.viz", avl.root), tree = r.tree;
      svg.innerHTML = "";
      if (!tree) return;
      const nodes = [], edges = [];
      let idx = 0;
      (function walk(n, depth, parent) {
        if (!n) return;
        walk(n.l, depth + 1, n);
        n.x = idx++; n.d = depth; n.parent = parent; nodes.push(n);
        walk(n.r, depth + 1, n);
      })(tree, 0, null);
      if (nodes.length > 40) { $(".msg", avl.root).textContent += "  (tree too large to draw)"; return; }
      const W = 560, H = 260, xs = W / (nodes.length + 1), ys = Math.min(54, (H - 40) / Math.max(1, r.height));
      const hot = new Set((r.last || []).map(e => e.pivot));
      nodes.forEach(n => { n.px = (n.x + 1) * xs; n.py = 26 + n.d * ys; });
      nodes.forEach(n => { if (n.parent) edges.push(`<line class="edge" x1="${n.parent.px}" y1="${n.parent.py}" x2="${n.px}" y2="${n.py}"/>`); });
      svg.innerHTML = edges.join("") + nodes.map(n =>
        `<g class="node ${hot.has(n.id) ? "hot" : ""}"><circle cx="${n.px}" cy="${n.py}" r="${nodes.length > 24 ? 11 : 15}"/><text x="${n.px}" y="${n.py + 4}">${n.key}</text>
         <text class="bf" x="${n.px}" y="${n.py + (nodes.length > 24 ? 22 : 28)}">bf ${n.bf}</text></g>`).join("");
    },
    show(r) {
      avl.lastR = r;
      $(".stats", avl.root).innerHTML = stat([[t("size"), r.size], [t("height"), r.height], [t("rotations"), r.rotations]]);
      const rot = (r.last || []).map(e => t("log_rot", { k: e.kind === "L" ? "L" : "R", pivot: e.pivot })).join(" · ");
      setMsg(avl.root, tm(r.message) + (r.changed ? "  " + (rot || t("log_norot")) : ""), !r.changed);
      avl.draw(r);
    },
    init() {
      avl.root = $("#labAvl");
      Core.lab.avlReset();
      $(".ins", avl.root).onclick = () => { const v = val(avl.root); if (v === null) return setMsg(avl.root, badInt(), true); avl.show(Core.lab.avlInsert(v)); };
      $(".del", avl.root).onclick = () => { const v = val(avl.root); if (v === null) return setMsg(avl.root, badInt(), true); avl.show(Core.lab.avlRemove(v)); };
      $(".rnd", avl.root).onclick = () => { let r; for (let i = 0; i < 10; i++) r = Core.lab.avlInsert(randInt(99)); avl.show(r); };
      $(".rst", avl.root).onclick = () => { Core.lab.avlReset(); $("svg.viz", avl.root).innerHTML = ""; $(".stats", avl.root).innerHTML = ""; setMsg(avl.root, ""); };
      [10, 20, 30, 40, 50, 25].forEach(k => Core.lab.avlInsert(k));
      avl.show(Core.lab.avlInsert(5));
      document.addEventListener("langchange", () => { if (avl.lastR) avl.show(avl.lastR); });
    }
  };

  // ============================== Hash ==============================
  const hash = {
    root: null, lastR: null, lastHit: undefined,
    show(r, hit) {
      hash.lastR = r; hash.lastHit = hit;
      $(".stats", hash.root).innerHTML = stat([[t("size"), r.size], [t("buckets"), r.buckets], [t("load"), r.load.toFixed(2)], [t("rehashes"), r.rehashes]]);
      setMsg(hash.root, tm(r.message), !r.ok);
      $(".hashviz", hash.root).innerHTML = r.table.map((chain, i) =>
        `<div class="${chain.length > 1 ? "coll" : ""} ${hit !== undefined && chain.includes(hit) ? "hit" : ""}"><span>${i}</span>${chain.map(k => `<em>${k}</em>`).join("")}</div>`).join("");
    },
    init() {
      hash.root = $("#labHash");
      Core.lab.hashReset();
      $(".ins", hash.root).onclick = () => { const v = val(hash.root); if (v === null) return setMsg(hash.root, badInt(), true); hash.show(Core.lab.hashInsert(v), v); };
      $(".find", hash.root).onclick = () => { const v = val(hash.root); if (v === null) return setMsg(hash.root, badInt(), true); hash.show(Core.lab.hashFind(v), v); };
      $(".del", hash.root).onclick = () => { const v = val(hash.root); if (v === null) return setMsg(hash.root, badInt(), true); hash.show(Core.lab.hashErase(v)); };
      $(".rnd", hash.root).onclick = () => { let r; for (let i = 0; i < 6; i++) r = Core.lab.hashInsert(randInt(900) + 100); hash.show(r); };
      $(".rst", hash.root).onclick = () => { Core.lab.hashReset(); hash.show({ ok: true, message: "", size: 0, buckets: 8, load: 0, rehashes: 0, table: Array.from({ length: 8 }, () => []) }); };
      [101, 205, 309, 413, 517].forEach(k => Core.lab.hashInsert(k));
      hash.show(Core.lab.hashInsert(621));
      document.addEventListener("langchange", () => { if (hash.lastR) hash.show(hash.lastR, hash.lastHit); });
    }
  };

  // ============================== Heap ==============================
  const heap = {
    root: null, lastR: null,
    draw(r) {
      const svg = $("svg.viz", heap.root), a = r.items;
      svg.innerHTML = "";
      const sw = new Set((r.last || []).flat());
      if (a.length <= 31) {
        const W = 560, levels = Math.floor(Math.log2(a.length || 1)) + 1, ys = 190 / Math.max(1, levels - 0.4);
        const pos = a.map((_, i) => { const d = Math.floor(Math.log2(i + 1)), first = 2 ** d - 1, k = i - first; return [W * (k + 0.5) / 2 ** d, 24 + d * ys]; });
        svg.innerHTML = a.map((_, i) => i ? `<line class="edge" x1="${pos[(i - 1) >> 1][0]}" y1="${pos[(i - 1) >> 1][1]}" x2="${pos[i][0]}" y2="${pos[i][1]}"/>` : "").join("") +
          a.map((v, i) => `<g class="node ${sw.has(i) ? "hot" : ""}"><circle cx="${pos[i][0]}" cy="${pos[i][1]}" r="15"/><text x="${pos[i][0]}" y="${pos[i][1] + 4}">${v}</text></g>`).join("");
      }
      $(".arr", heap.root).innerHTML = a.map((v, i) => `<span class="${sw.has(i) ? "sw" : ""}">${i}: ${v}</span>`).join("");
    },
    show(r) {
      heap.lastR = r;
      $(".stats", heap.root).innerHTML = stat([[t("size"), r.items.length], [t("swaps"), r.swaps]]);
      setMsg(heap.root, tm(r.message) + (r.popped !== undefined && r.ok ? `  → ${r.popped}` : ""), !r.ok);
      heap.draw(r);
    },
    init() {
      heap.root = $("#labHeap");
      Core.lab.heapReset();
      $(".ins", heap.root).onclick = () => { const v = val(heap.root); if (v === null) return setMsg(heap.root, badInt(), true); heap.show(Core.lab.heapPush(v)); };
      $(".del", heap.root).onclick = () => heap.show(Core.lab.heapPop());
      $(".rnd", heap.root).onclick = () => { let r; for (let i = 0; i < 6; i++) r = Core.lab.heapPush(randInt(99)); heap.show(r); };
      $(".rst", heap.root).onclick = () => { Core.lab.heapReset(); heap.show({ ok: true, message: "", items: [], swaps: 0, last: [] }); };
      [12, 40, 7, 25, 33].forEach(v => Core.lab.heapPush(v));
      heap.show(Core.lab.heapPush(18));
      document.addEventListener("langchange", () => { if (heap.lastR) heap.show(heap.lastR); });
    }
  };

  // ============================== QuickSort ==============================
  const qs = {
    root: null, states: [], step: 0,
    run() {
      const raw = $("input.list", qs.root).value.split(",").map(s => s.trim()).filter(s => s !== "");
      const nums = raw.map(Number);
      if (!nums.length || nums.some(n => !Number.isInteger(n))) { setMsg(qs.root, "⚠ " + t("list_ph"), true); return; }
      const r = Core.lab.sort(nums.slice(0, 40));
      if (!r.ok) { setMsg(qs.root, r.message, true); return; }
      qs.states = [{ a: nums.slice(0, 40), text: "" }].concat(r.frames.map(f => ({ a: f.a, lo: f.lo, hi: f.hi, p: f.p, f })),
        [{ a: r.result, done: true, text: "✓" }]);
      qs.step = 0; qs.draw();
    },
    draw() {
      const s = qs.states[qs.step];
      if (!s) return;
      const max = Math.max(1, ...s.a.map(Math.abs));
      $(".bars", qs.root).innerHTML = s.a.map((v, i) => {
        const cls = s.done ? "done" : i === s.p ? "piv" : (s.lo !== undefined && i >= s.lo && i <= s.hi) ? "rng" : "";
        return `<div class="${cls}" style="height:${Math.max(4, Math.abs(v) / max * 100)}%"><span>${v}</span></div>`;
      }).join("");
      $(".stepinfo", qs.root).textContent = `${t("step")} ${qs.step} ${t("of_")} ${qs.states.length - 1}`;
      setMsg(qs.root, s.f ? t("partition_pivot", { p: s.f.p, lo: s.f.lo, hi: s.f.hi }) : s.text);
    },
    init() {
      qs.root = $("#labSort");
      $(".go", qs.root).onclick = qs.run;
      $(".rnd", qs.root).onclick = () => { $("input.list", qs.root).value = Array.from({ length: 12 }, () => randInt(99)).join(", "); qs.run(); };
      $(".prev", qs.root).onclick = () => { if (qs.step > 0) { qs.step--; qs.draw(); } };
      $(".next", qs.root).onclick = () => { if (qs.step < qs.states.length - 1) { qs.step++; qs.draw(); } };
      qs.run();
      document.addEventListener("langchange", () => qs.draw());
    }
  };

  // ============================== Benchmark ==============================
  function bench() {
    const n = Core.size(), out = $("#benchOut");
    if (!n) { out.innerHTML = `<div class="sub">${t("empty_cat")}</div>`; return; }
    const reps = 1500;
    Core.lab.bench("hash", 50);  // warm-up
    const th = Core.lab.bench("hash", reps), ts = Core.lab.bench("hashScan", reps);
    const tb = Core.lab.bench("band", reps, 900, 910), tl = Core.lab.bench("bandScan", reps, 900, 910);
    const card = (title, fast, slow) => {
      const ratio = slow / Math.max(fast, 0.001);
      return `<div class="card"><b>${title}</b> <span class="sub">(${fmtInt(reps)} × ${fmtInt(n)} ${t("bench_objs")})</span>
        <div class="sub">${t("bench_smart")}: ${fast.toFixed(2)} ms</div><div class="bar" style="width:${Math.max(2, 100 / Math.max(1, ratio))}%"></div>
        <div class="sub">${t("bench_scan")}: ${slow.toFixed(2)} ms</div><div class="bar slow" style="width:100%"></div>
        <div style="color:var(--green)">≈ ${ratio.toFixed(0)}${t("bench_faster")}</div></div>`;
    };
    out.innerHTML = card(t("bench_hash") + " — Hash Table", th, ts) + card(t("bench_band") + " — AVL", tb, tl);
  }

  // ============================== Complexity table ==============================
  const CX = {
    en: [
      ["AVL tree — insert / delete / find", "O(log n)", "O(n)", "Keeps height ≤ 1.44·log₂n even for sorted input, so range queries on altitude stay fast."],
      ["AVL tree — range query (augmented maxHigh)", "O(log n + k)", "O(log n) stack", "Finds all objects whose altitude range overlaps a band without scanning the catalogue; prunes the conjunction search."],
      ["Hash table — insert / find / erase", "O(1) average, O(n) worst", "O(n + buckets)", "NORAD id → object in constant time; also the 3-D collision grid (rebuilt every time step)."],
      ["Hash table — rehash", "O(n), amortised O(1) per insert", "O(n)", "Doubling the buckets at load factor 0.75 keeps chains short."],
      ["Binary heap — push / pop", "O(log n)", "O(n)", "Always serves the conjunction with the highest collision probability first."],
      ["QuickSort", "O(n log n) average, O(n²) worst", "O(log n) stack", "In-place; median-of-three pivot avoids the worst case on sorted data; used for every table and ranking."],
      ["Dynamic array", "O(1) amortised push", "O(n)", "Backing store for the heap and result lists; capacity doubles."],
      ["Conjunction screening (whole pipeline)", "≈ O(T · n) per run", "O(n)", "T = number of time steps. The hash grid turns the O(n²) all-pairs test into ~O(n) per step."]
    ],
    ar: [
      ["شجرة AVL — إدراج / حذف / بحث", "O(log n)", "O(n)", "تبقي الارتفاع ≤ 1.44·log₂n حتى مع بيانات مرتبة، فتبقى استعلامات الارتفاع سريعة."],
      ["شجرة AVL — استعلام نطاق (maxHigh مُضاف)", "O(log n + k)", "O(log n) مكدس", "تجد كل الأجسام التي يتقاطع مدى ارتفاعها مع نطاق دون مسح الكتالوج، وتقلّص بحث الاقترابات."],
      ["جدول التجزئة — إدراج / بحث / حذف", "O(1) متوسط، O(n) أسوأ حالة", "O(n + خانات)", "رقم NORAD → الجسم في زمن ثابت؛ وهو أيضًا شبكة التصادم ثلاثية الأبعاد (تُعاد كل خطوة زمنية)."],
      ["جدول التجزئة — إعادة التجزئة", "O(n)، ومُستهلَك O(1) لكل إدراج", "O(n)", "مضاعفة الخانات عند معامل تحميل 0.75 يُبقي السلاسل قصيرة."],
      ["الكومة الثنائية — push / pop", "O(log n)", "O(n)", "تخدم دائمًا الاقتراب صاحب أعلى احتمال تصادم أولًا."],
      ["QuickSort", "O(n log n) متوسط، O(n²) أسوأ", "O(log n) مكدس", "في المكان؛ المحور الوسيط من ثلاثة يتجنب أسوأ حالة مع البيانات المرتبة؛ تُستخدم لكل جدول وترتيب."],
      ["المصفوفة الديناميكية", "O(1) مُستهلَك للإضافة", "O(n)", "التخزين الخلفي للكومة وقوائم النتائج؛ السعة تتضاعف."],
      ["فحص الاقترابات (المسار الكامل)", "≈ O(T · n) لكل تشغيل", "O(n)", "T عدد الخطوات الزمنية. شبكة التجزئة تحوّل اختبار كل الأزواج O(n²) إلى ~O(n) لكل خطوة."]
    ]
  };
  function renderComplexity() {
    $("#cxTable").innerHTML = `<thead><tr><th>${t("cx_ds")}</th><th>${t("cx_time")}</th><th>${t("cx_space")}</th><th>${t("cx_why")}</th></tr></thead><tbody>` +
      CX[I18N.lang].map(r => `<tr><td>${r[0]}</td><td>${r[1]}</td><td>${r[2]}</td><td style="white-space:normal;min-width:280px">${r[3]}</td></tr>`).join("") + "</tbody>";
  }

  function init() {
    avl.init(); hash.init(); heap.init(); qs.init();
    $("#benchGo").onclick = bench;
    renderComplexity();
    document.addEventListener("langchange", renderComplexity);
  }
  return { init, CX };
})();
