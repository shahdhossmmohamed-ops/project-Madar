// ---------------------------------------------------------------------------
//  report.js  --  Report & Export page (team, data structures, model limits,
//  credits, CSV/JSON export, print).
// ---------------------------------------------------------------------------
const Report = (() => {
  function download(name, text, mime) {
    const blob = new Blob([text], { type: mime });
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob); a.download = name;
    document.body.appendChild(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  }

  function conjCsv() {
    const rows = ["object_a_id,object_a_name,object_b_id,object_b_name,tca_utc,miss_km,relative_speed_km_s,sigma_km,pc,level"];
    const q = (s) => '"' + String(s).replace(/"/g, '""') + '"';
    App.conj.items.forEach(i => rows.push([i.idA, q(i.nameA), i.idB, q(i.nameB), fmtUtc(i.tca), i.missKm.toFixed(4), i.relSpeed.toFixed(3), i.sigma.toFixed(3), i.pc.toExponential(4), i.level].join(",")));
    return rows.join("\n") + "\n";
  }

  function render() {
    const C = window.MADAR_CONFIG, ar = I18N.lang === "ar";
    $("#repTeam").innerHTML = `<div class="sub">${esc(C.projectName)} · ${esc(C.course)} · ${esc(C.university)}</div>
      <div class="tablewrap"><table><thead><tr><th>#</th><th>${ar ? "الاسم" : "Name"}</th><th>${ar ? "الرقم الجامعي" : "University ID"}</th><th>${ar ? "المجموعة" : "Group"}</th><th></th></tr></thead><tbody>` +
      C.team.map((m, i) => `<tr><td>${i + 1}</td><td>${esc(m.name)}</td><td>${esc(m.id)}</td><td>${esc(m.group || "")}</td><td>${m.leader ? (ar ? "قائد الفريق" : "Team leader") : ""}</td></tr>`).join("") + `</tbody></table></div>
      `;

    const s = App.stats || {};
    $("#repDs").innerHTML = ar ? `
      <h4>أين تُستخدم كل بنية بيانات؟</h4>
      <ul>
        <li><b>شجرة AVL</b> (<code>src/avl_tree.hpp</code>): فهرس ارتفاع الحضيض/الأوج لكل جسم. الحجم الحالي ${fmtInt(s.total || 0)} عقدة وارتفاعها ${s.avlHeight || 0} بعد ${fmtInt(s.avlRotations || 0)} تدوير. تجيب عن استعلام النطاق وتقلّص بحث الاقترابات وتحسب ازدحام المدارات.</li>
        <li><b>جدول التجزئة</b> (<code>src/hash_table.hpp</code>): رقم NORAD ← الجسم (${fmtInt(s.hashBuckets || 0)} خانة، معامل التحميل ${(s.hashLoad || 0).toFixed(2)}، ${s.hashRehashes || 0} إعادة تجزئة). ويُستخدم أيضًا لشبكة الخلايا في فحص الاقترابات ولتجميع الحطام حسب الحدث.</li>
        <li><b>الكومة الثنائية / طابور الأولوية</b> (<code>src/binary_heap.hpp</code>): ترتّب الاقترابات المتوقعة بحيث يخرج أعلى احتمال تصادم أولًا.</li>
        <li><b>QuickSort</b> (<code>src/sorting.hpp</code>): ترتيب الجداول وقوائم الحطام وإعادة الدخول. لا يُستخدم std::sort إطلاقًا.</li>
        <li><b>المصفوفة الديناميكية</b> (<code>src/dynarray.hpp</code>): بديل مكتوب يدويًا عن std::vector.</li>
      </ul>
      <h4>مسار فحص الاقترابات</h4>
      <p>(1) تقليص بشجرة AVL ← (2) مسح زمني مع شبكة تجزئة ثلاثية الأبعاد ← (3) تدقيق زمن أقرب اقتراب بالبحث بالقطع الذهبي ← (4) حساب Pc ← (5) ترتيب بالكومة.</p>
      <p>الاختبارات: <code>make test</code> تشغّل أكثر من 20 ألف فحص على كل الهياكل بما فيها الحالات الاستثنائية (حذف من هيكل فارغ، مفتاح مكرر، مدخلات غير صالحة).</p>` : `
      <h4>Where each data structure is used</h4>
      <ul>
        <li><b>AVL tree</b> (<code>src/avl_tree.hpp</code>): index of every object's perigee/apogee altitude. Currently ${fmtInt(s.total || 0)} nodes, height ${s.avlHeight || 0}, after ${fmtInt(s.avlRotations || 0)} rotations. It answers band queries, prunes the conjunction search and measures orbital congestion.</li>
        <li><b>Hash table</b> (<code>src/hash_table.hpp</code>): NORAD id → object (${fmtInt(s.hashBuckets || 0)} buckets, load factor ${(s.hashLoad || 0).toFixed(2)}, ${s.hashRehashes || 0} rehashes). Also the 3-D cell grid of the conjunction sweep and the grouping of debris by parent event.</li>
        <li><b>Binary heap / priority queue</b> (<code>src/binary_heap.hpp</code>): orders predicted conjunctions so the highest collision probability is served first.</li>
        <li><b>QuickSort</b> (<code>src/sorting.hpp</code>): every sorted table, debris ranking and re-entry list. <code>std::sort</code> is never used.</li>
        <li><b>Dynamic array</b> (<code>src/dynarray.hpp</code>): hand-written replacement for <code>std::vector</code>.</li>
      </ul>
      <h4>Conjunction pipeline</h4>
      <p>(1) AVL pre-filter → (2) time sweep with a 3-D hash grid → (3) golden-section refinement of the time of closest approach → (4) Pc estimate → (5) heap ranking.</p>
      <p>Tests: <code>make test</code> runs 20,000+ checks over every structure including edge cases (delete from an empty structure, duplicate key, invalid input).</p>`;

    $("#repModel").innerHTML = ar ? `
      <ul>
        <li>المدار: حركة جسمين كبلرية + الانجراف الدنيوي من الدرجة الأولى لـ J2. <b>ليس SGP4</b>؛ بلا سحب جوي ولا جاذبية القمر والشمس.</li>
        <li>احتمال التصادم: تقدير تعليمي بخطأ موضع غاوسي متماثل (0.5 كم + 1 كم/يوم لكل جسم) وتقريب الجسم الصلب الصغير.</li>
        <li>العمر المتبقي للأجسام المنخفضة: جدول ارتفاع-عمر تقريبي وليس نموذج سحب.</li>
        <li>البيانات الافتراضية <b>مولَّدة تركيبيًا</b> وليست أجسامًا حقيقية. حمّل ملف TLE حقيقيًا (CelesTrak أو Space-Track) من زر «تحميل ملف TLE».</li>
        <li>لا تُستخدم نتائج هذا البرنامج في أي قرار تشغيلي.</li>
      </ul>` : `
      <ul>
        <li>Orbits: two-body Kepler motion + first-order secular J2 drift. <b>Not SGP4</b>; no atmospheric drag, no lunar/solar gravity.</li>
        <li>Collision probability: educational estimate with isotropic Gaussian position error (0.5 km + 1 km/day per object) and the small-hard-body approximation.</li>
        <li>Remaining lifetime of low objects: rough altitude-to-lifetime table, not a drag model.</li>
        <li>The default catalogue is <b>synthetic</b>, not real objects. Load a real TLE file (CelesTrak or Space-Track) with the “Load TLE file” button.</li>
        <li>Nothing here may be used for operational decisions.</li>
      </ul>`;

    $("#repCredit").innerHTML = ar ? `
      <ul>
        <li>فكرة الواجهة وتقسيمها وميزاتها مستوحاة من <b>OrbitSmith</b> (orbitsmith.net) لصاحبه Seita Iizuka، وقد وافق كتابيًا على استخدام التصميم ومجموعة الميزات كدليل بشرط ذكر OrbitSmith وتوثيق عمل الطالبة. الكود والهياكل والمحاكاة وهذه الصفحات كُتبت من الصفر في هذا المشروع.</li>
        <li>خوارزمية days-from-civil: Howard Hinnant. صورة الأرض: NASA Visible Earth — Blue Marble (visibleearth.nasa.gov/collection/1484/blue-marble).</li>
        <li>بيانات TLE الحقيقية (اختيارية): CelesTrak وSpace-Track.</li>
      </ul>` : `
      <ul>
        <li>The interface idea, layout and feature set are inspired by <b>OrbitSmith</b> (orbitsmith.net) by Seita Iizuka, who gave written permission to use the design and feature set as a guide on condition that OrbitSmith is credited and the student's own work is clearly documented. All code, data structures, the simulation and these pages were written from scratch for this project.</li>
        <li>days-from-civil algorithm: Howard Hinnant. Earth texture: NASA Visible Earth — Blue Marble (visibleearth.nasa.gov/collection/1484/blue-marble).</li>
        <li>Real TLE data (optional): CelesTrak and Space-Track.</li>
      </ul>`;
  }

  function init() {
    $("#expCat").onclick = () => { if (!Core.size()) return $("#expMsg").textContent = t("empty_cat"); download("madar_catalogue.csv", Core.exportCsv(), "text/csv"); $("#expMsg").textContent = ""; };
    $("#expConj").onclick = () => { if (!App.conj.items.length) return $("#expMsg").textContent = t("no_conj_export"); download("madar_conjunctions.csv", conjCsv(), "text/csv"); $("#expMsg").textContent = ""; };
    $("#expJson").onclick = () => {
      if (!App.conj.items.length) return $("#expMsg").textContent = t("no_conj_export");
      download("madar_conjunctions.json", JSON.stringify({ generatedUtc: fmtUtc(realNowMin()), windowHours: App.conj.windowH, thresholdKm: App.conj.thrKm, source: App.source, conjunctions: App.conj.items }, null, 2), "application/json");
      $("#expMsg").textContent = "";
    };
    $("#expPrint").onclick = () => window.print();
    document.addEventListener("langchange", render);
  }
  return { init, render };
})();
