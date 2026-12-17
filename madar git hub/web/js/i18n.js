// ---------------------------------------------------------------------------
//  i18n.js  --  English / Arabic strings and a tiny translation helper.
//  Static text uses data-i18n="key" attributes; dynamic text calls t("key").
// ---------------------------------------------------------------------------
const STRINGS = {
  en: {
    nav_tracker: "TRACKER", nav_catalog: "CATALOG", nav_lab: "DATA STRUCTURES LAB", nav_report: "REPORT & EXPORT",
    live: "SIMULATED CLOCK", demo_badge: "DEMO DATA", tle_badge: "TLE DATA",
    search_ph: "Search by name or NORAD ID...",
    tracked: "TRACKED OBJECTS", tracked_sub_demo: "Synthetic demonstration catalogue (not real objects)",
    tracked_sub_tle: "Loaded from your TLE file",
    conj: "ACTIVE CONJUNCTIONS", conj_sub: "Predicted close approaches in the next {h} h (< {km} km)",
    conj_none: "No close approaches found in this window.", conj_running: "Screening... {p}%",
    conj_empty_cat: "The catalogue is empty - nothing to screen.",
    show_more: "Show more", show_less: "Show less",
    pc_title: "COLLISION PROBABILITY", obj1: "OBJECT 1 (NORAD ID OR NAME)", obj2: "OBJECT 2 (NORAD ID OR NAME)",
    window: "TIME WINDOW", d1: "1 day", d3: "3 days", d7: "7 days", d30: "30 days", compute: "COMPUTE PROBABILITY",
    how: "How is this calculated?",
    how_body: "Both objects are propagated every 10 seconds over the window (two-body motion + J2 drift). Every local minimum of their distance is refined with a golden-section search to get the time of closest approach (TCA) and the miss distance d. The probability of each approach is Pc = R²/(2σ²) · exp(−d²/(2σ²)) with R = sum of the object radii and σ = combined position uncertainty (0.5 km + 1 km per day of element age, per object). The cumulative value is 1 − Π(1 − Pcᵢ). This is an educational estimate, not an operational one.",
    pc_min_sep: "Closest sampled distance", pc_approaches: "Close approaches (< 1000 km)", pc_max: "Highest Pc", pc_cum: "Cumulative Pc",
    pc_events: "Refined approaches", pc_none: "No close approach below 1000 km in this window.",
    err_pick: "Enter two objects (NORAD id or name).", err_notfound: "Object not found: {q}",
    congestion: "ORBITAL CONGESTION", cong_line: "{c} {lo}-{hi} km: {n} objects, density {d}/km³",
    cong_line_nb: "most crowded {lo}-{hi} km band: {n} objects",
    debris: "MAJOR DEBRIS SOURCES", debris_frag: "fragments", debris_none: "No debris groups in the catalogue.",
    reentry: "REENTRY WATCH", upcoming: "Upcoming", recent: "Recent", reentry_count: "{n} low-orbit objects ranked by estimated lifetime",
    reentry_none: "No objects in very low orbits.", reentry_recent: "A list of recent decays needs a live decay feed (Space-Track TIP), which is not available offline.",
    reentry_note: "Lifetime is a rough altitude-based estimate, not a drag-model prediction.",
    large: "LARGE", orbit_dist: "ORBIT DISTRIBUTION", sources: "DATA SOURCES",
    sources_demo: "Synthetic demo generator (src/demo_data.cpp)", sources_tle: "TLE file loaded by the user",
    sources_credit: "Layout inspired by OrbitSmith (orbitsmith.net), used with its creator's permission.",
    f_all: "ALL OBJECTS", f_active: "ACTIVE SATS", f_debris: "DEBRIS ONLY", f_rb: "ROCKET BODIES", f_const: "CONSTELLATIONS",
    disclaimer: "For educational purposes only. Simplified orbit model (two-body + J2), not SGP4. Do not use for operational decisions.",
    load_tle: "LOAD TLE FILE", regen: "REGENERATE DEMO", pause: "PAUSE", play: "PLAY", now: "NOW",
    selected: "SELECTED OBJECT", close: "Close", edit_in_catalog: "Edit in catalogue", id: "NORAD ID", name: "NAME", type: "TYPE",
    class: "ORBIT CLASS", alt_now: "ALTITUDE NOW", speed: "SPEED", period: "PERIOD", inc: "INCLINATION", ecc: "ECCENTRICITY",
    perigee: "PERIGEE", apogee: "APOGEE", min: "min", km: "km", kms: "km/s",
    t_ACTIVE: "Active satellite", t_DEBRIS: "Debris", t_ROCKET_BODY: "Rocket body",
    level_LOW: "LOW", level_MEDIUM: "MEDIUM", level_HIGH: "HIGH", level_CRITICAL: "CRITICAL",
    cong_LOW: "LOW", cong_MODERATE: "MODERATE", "cong_MODERATE-HIGH": "MODERATE-HIGH", cong_HIGH: "HIGH", cong_SEVERE: "SEVERE",
    in_: "in", ago: "ago", go_tca: "Go to closest approach", miss: "miss", rel: "rel. speed",
    cat_title: "OBJECT CATALOGUE", cat_sub: "Every operation below is executed by the C++ core (hash table, AVL tree, QuickSort).",
    add_obj: "ADD OBJECT", edit: "Edit", del: "Delete", save: "SAVE", cancel: "CANCEL", confirm_del: "Delete object {id}?",
    search_cat_ph: "Find by NORAD id (hash table, O(1)) or name (scan)", sort_by: "Sort by", asc: "Ascending", desc: "Descending",
    col_id: "ID", col_name: "NAME", col_type: "TYPE", col_class: "CLASS", col_perigee: "PERIGEE km", col_apogee: "APOGEE km", col_period: "PERIOD min", col_inc: "INC °",
    page: "Page", of: "of", prev: "Prev", next: "Next", empty_cat: "The catalogue is empty. Add an object or load data.",
    band_title: "ALTITUDE BAND QUERY (AVL interval tree)", band_from: "From km", band_to: "To km", band_go: "QUERY",
    band_result: "{n} objects occupy {lo}-{hi} km  (answered in {ms} ms)", op_time: "operation time",
    op_added: "Object added.", op_updated: "Object updated.", op_deleted: "Object deleted.",
    f_id: "NORAD ID", f_name: "Name", f_type: "Type", f_inc: "Inclination (°) 0-180", f_raan: "RAAN (°) 0-360", f_ecc: "Eccentricity 0-0.95",
    f_argp: "Arg. of perigee (°)", f_ma: "Mean anomaly (°)", f_mm: "Mean motion (rev/day) 0.5-17", f_radius: "Radius (m, optional)",
    sorted_in: "sorted in {ms} ms by manual QuickSort",
    lab_title: "DATA STRUCTURES LAB", lab_sub: "Small live instances of the same C++ structures used by the tracker. Operate them and watch what happens.",
    avl: "AVL TREE", avl_desc: "Self-balancing binary search tree. In the tracker it indexes every object by perigee altitude and answers 'who flies between X and Y km?'.",
    hash: "HASH TABLE", hash_desc: "Separate chaining with automatic REHASHING when the load factor passes 0.75. In the tracker it maps NORAD id → object and builds the collision grid.",
    heap: "BINARY HEAP (PRIORITY QUEUE)", heap_desc: "Array-based max-heap. In the tracker it serves the conjunction with the highest collision probability first.",
    qs: "QUICKSORT", qs_desc: "Hand-written, median-of-three pivot, insertion sort for tiny ranges. Used for every sorted table and ranking.",
    insert: "INSERT", remove: "DELETE", find: "FIND", push: "PUSH", pop: "POP MAX", sortit: "SORT", reset: "RESET", random: "RANDOM FILL",
    value_ph: "integer", list_ph: "numbers separated by commas", step: "Step", of_: "of", partition_pivot: "pivot placed at index {p} (range {lo}-{hi})",
    size: "size", height: "height", rotations: "rotations", buckets: "buckets", load: "load factor", rehashes: "rehashes", swaps: "swaps",
    log_rot: "{k} rotation at {pivot}", log_norot: "no rotation needed",
    bench_title: "WHY THESE STRUCTURES?  (live benchmark on the loaded catalogue)", bench_run: "RUN BENCHMARK",
    bench_hash: "Find an object by id", bench_band: "Objects in an altitude band", bench_smart: "smart structure", bench_scan: "plain linear scan",
    bench_faster: "× faster", bench_objs: "objects",
    cx_title: "COMPLEXITY TABLE", cx_ds: "Structure / operation", cx_time: "Time", cx_space: "Space", cx_why: "Why we chose it",
    rep_title: "REPORT & EXPORT", rep_sub: "Everything the course asks you to hand in is explained or generated here.",
    rep_team: "TEAM", rep_export: "EXPORT", exp_cat: "Catalogue (CSV)", exp_conj: "Conjunction report (CSV)", exp_json: "Conjunction report (JSON)", exp_print: "Print / save as PDF",
    rep_ds: "DATA STRUCTURES USED", rep_model: "ORBIT MODEL AND LIMITS", rep_credit: "CREDITS",
    no_conj_export: "Run the screening first (Tracker page).",
    err_file: "Could not read the file.", tle_loaded: "Loaded {n} objects ({r} rejected, {d} duplicates).", tle_none: "No valid TLE sets found in that file.",
    toast_demo: "Generated {n} synthetic objects.",
    h6: "6 h", h12: "12 h", h24: "24 h", h72: "72 h", k1: "< 1 km", k5: "< 5 km", k10: "< 10 km",
    pc_ph1: "e.g. 900001 / DEMOSTAR-0001", pc_ph2: "e.g. 900002 / DEMO STATION",
    so_id: "ID", so_name: "Name", so_alt: "Altitude", so_period: "Period", so_inc: "Inclination",
    conj_word: "CONJUNCTION", heo_other: "HEO / Other", bad_int: "enter an integer"
  },
  ar: {
    nav_tracker: "التتبع", nav_catalog: "الكتالوج", nav_lab: "معمل هياكل البيانات", nav_report: "التقرير والتصدير",
    live: "ساعة المحاكاة", demo_badge: "بيانات تجريبية", tle_badge: "بيانات TLE",
    search_ph: "ابحث بالاسم أو رقم NORAD...",
    tracked: "الأجسام المتتبَّعة", tracked_sub_demo: "كتالوج تجريبي مُولَّد (ليست أجسامًا حقيقية)",
    tracked_sub_tle: "محمَّلة من ملف TLE الخاص بك",
    conj: "الاقترابات النشطة", conj_sub: "اقترابات متوقعة خلال {h} ساعة (أقل من {km} كم)",
    conj_none: "لا توجد اقترابات في هذه الفترة.", conj_running: "جارٍ الفحص... {p}%",
    conj_empty_cat: "الكتالوج فارغ - لا شيء للفحص.",
    show_more: "عرض المزيد", show_less: "عرض أقل",
    pc_title: "احتمال التصادم", obj1: "الجسم 1 (رقم NORAD أو الاسم)", obj2: "الجسم 2 (رقم NORAD أو الاسم)",
    window: "المدة الزمنية", d1: "يوم", d3: "3 أيام", d7: "7 أيام", d30: "30 يومًا", compute: "احسب الاحتمال",
    how: "كيف يُحسب؟",
    how_body: "يُحاكى مدارا الجسمين كل 10 ثوانٍ خلال المدة (حركة الجسمين + انجراف J2). كل حدّ أدنى محلي للمسافة بينهما يُدقَّق بالبحث بالقطع الذهبي لإيجاد زمن أقرب اقتراب (TCA) ومسافة التجاوز d. احتمال كل اقتراب: Pc = R²/(2σ²) · exp(−d²/(2σ²)) حيث R مجموع نصفي القطرين و σ عدم اليقين المركّب في الموضع (0.5 كم + 1 كم لكل يوم من عمر البيانات لكل جسم). القيمة التراكمية = 1 − Π(1 − Pcᵢ). هذا تقدير تعليمي وليس تشغيليًا.",
    pc_min_sep: "أقرب مسافة مُقاسة", pc_approaches: "اقترابات (أقل من 1000 كم)", pc_max: "أعلى Pc", pc_cum: "Pc التراكمي",
    pc_events: "الاقترابات المدقَّقة", pc_none: "لا يوجد اقتراب أقل من 1000 كم في هذه المدة.",
    err_pick: "أدخل جسمين (رقم NORAD أو الاسم).", err_notfound: "الجسم غير موجود: {q}",
    congestion: "ازدحام المدارات", cong_line: "{c} من {lo} إلى {hi} كم: {n} جسم، الكثافة {d}/كم³",
    cong_line_nb: "أكثر نطاق ازدحامًا {lo}-{hi} كم: {n} جسم",
    debris: "أكبر مصادر الحطام", debris_frag: "قطعة", debris_none: "لا توجد مجموعات حطام في الكتالوج.",
    reentry: "مراقبة إعادة الدخول", upcoming: "قادمة", recent: "حديثة", reentry_count: "{n} جسم في مدار منخفض مرتبة حسب العمر المقدَّر",
    reentry_none: "لا توجد أجسام في مدارات منخفضة جدًا.", reentry_recent: "قائمة السقوط الحديث تحتاج بثًا مباشرًا (Space-Track TIP) وهو غير متاح دون اتصال.",
    reentry_note: "العمر المتبقي تقدير تقريبي حسب الارتفاع وليس نموذج سحب.",
    large: "كبير", orbit_dist: "توزيع المدارات", sources: "مصادر البيانات",
    sources_demo: "مولّد بيانات تجريبية (src/demo_data.cpp)", sources_tle: "ملف TLE حمّله المستخدم",
    sources_credit: "التصميم مستوحى من OrbitSmith (orbitsmith.net) باستخدام إذن من صانعه.",
    f_all: "كل الأجسام", f_active: "الأقمار الفعّالة", f_debris: "الحطام فقط", f_rb: "أجسام الصواريخ", f_const: "الكوكبات",
    disclaimer: "لأغراض تعليمية فقط. نموذج مداري مبسّط (جسمان + J2) وليس SGP4. لا تستخدمه في قرارات تشغيلية.",
    load_tle: "تحميل ملف TLE", regen: "توليد بيانات تجريبية", pause: "إيقاف", play: "تشغيل", now: "الآن",
    selected: "الجسم المحدد", close: "إغلاق", edit_in_catalog: "تعديل في الكتالوج", id: "رقم NORAD", name: "الاسم", type: "النوع",
    class: "فئة المدار", alt_now: "الارتفاع الآن", speed: "السرعة", period: "زمن الدورة", inc: "الميل", ecc: "الانحراف المركزي",
    perigee: "الحضيض", apogee: "الأوج", min: "د", km: "كم", kms: "كم/ث",
    t_ACTIVE: "قمر فعّال", t_DEBRIS: "حطام", t_ROCKET_BODY: "جسم صاروخ",
    level_LOW: "منخفض", level_MEDIUM: "متوسط", level_HIGH: "مرتفع", level_CRITICAL: "حرج",
    cong_LOW: "منخفض", cong_MODERATE: "متوسط", "cong_MODERATE-HIGH": "متوسط-مرتفع", cong_HIGH: "مرتفع", cong_SEVERE: "شديد",
    in_: "بعد", ago: "منذ", go_tca: "اذهب إلى أقرب اقتراب", miss: "تجاوز", rel: "السرعة النسبية",
    cat_title: "كتالوج الأجسام", cat_sub: "كل عملية هنا تُنفَّذ بواسطة نواة C++ (جدول التجزئة، شجرة AVL، QuickSort).",
    add_obj: "إضافة جسم", edit: "تعديل", del: "حذف", save: "حفظ", cancel: "إلغاء", confirm_del: "حذف الجسم {id}؟",
    search_cat_ph: "بحث برقم NORAD (جدول تجزئة، O(1)) أو بالاسم (مسح)", sort_by: "الترتيب حسب", asc: "تصاعدي", desc: "تنازلي",
    col_id: "الرقم", col_name: "الاسم", col_type: "النوع", col_class: "الفئة", col_perigee: "الحضيض كم", col_apogee: "الأوج كم", col_period: "الدورة د", col_inc: "الميل °",
    page: "صفحة", of: "من", prev: "السابق", next: "التالي", empty_cat: "الكتالوج فارغ. أضف جسمًا أو حمّل بيانات.",
    band_title: "استعلام نطاق الارتفاع (شجرة AVL)", band_from: "من كم", band_to: "إلى كم", band_go: "استعلام",
    band_result: "{n} جسم في النطاق {lo}-{hi} كم  (الإجابة في {ms} ms)", op_time: "زمن العملية",
    op_added: "تمت إضافة الجسم.", op_updated: "تم تعديل الجسم.", op_deleted: "تم حذف الجسم.",
    f_id: "رقم NORAD", f_name: "الاسم", f_type: "النوع", f_inc: "الميل (°) من 0 إلى 180", f_raan: "RAAN (°) من 0 إلى 360", f_ecc: "الانحراف المركزي 0-0.95",
    f_argp: "زاوية الحضيض (°)", f_ma: "الشذوذ المتوسط (°)", f_mm: "الحركة المتوسطة (دورة/يوم) 0.5-17", f_radius: "نصف القطر (م، اختياري)",
    sorted_in: "رُتّبت في {ms} ms بـ QuickSort المكتوبة يدويًا",
    lab_title: "معمل هياكل البيانات", lab_sub: "نسخ صغيرة حيّة من نفس هياكل C++ المستخدمة في التتبع. جرّبها وشاهد ما يحدث.",
    avl: "شجرة AVL", avl_desc: "شجرة بحث ثنائية ذاتية التوازن. في التطبيق تفهرس كل جسم بارتفاع الحضيض وتجيب عن: من يطير بين X وY كم؟",
    hash: "جدول التجزئة", hash_desc: "تسلسل منفصل مع إعادة تجزئة تلقائية عندما يتجاوز معامل التحميل 0.75. في التطبيق يربط رقم NORAD بالجسم ويبني شبكة التصادم.",
    heap: "كومة ثنائية (طابور أولوية)", heap_desc: "كومة عظمى مبنية على مصفوفة. في التطبيق تخدم الاقتراب صاحب أعلى احتمال تصادم أولًا.",
    qs: "QUICKSORT", qs_desc: "مكتوبة يدويًا، محور وسيط من ثلاثة، وترتيب بالإدراج للمدى الصغير. تُستخدم لكل جدول مرتب وكل ترتيب.",
    insert: "إدراج", remove: "حذف", find: "بحث", push: "إضافة", pop: "إخراج الأكبر", sortit: "رتّب", reset: "مسح", random: "ملء عشوائي",
    value_ph: "عدد صحيح", list_ph: "أرقام مفصولة بفواصل", step: "الخطوة", of_: "من", partition_pivot: "وُضع المحور في الفهرس {p} (المدى {lo}-{hi})",
    size: "الحجم", height: "الارتفاع", rotations: "التدويرات", buckets: "الخانات", load: "معامل التحميل", rehashes: "إعادات التجزئة", swaps: "التبديلات",
    log_rot: "تدوير {k} عند {pivot}", log_norot: "لا حاجة لتدوير",
    bench_title: "لماذا هذه الهياكل؟  (قياس حي على الكتالوج المحمَّل)", bench_run: "شغّل القياس",
    bench_hash: "إيجاد جسم برقمه", bench_band: "أجسام في نطاق ارتفاع", bench_smart: "الهيكل الذكي", bench_scan: "مسح خطي عادي",
    bench_faster: "× أسرع", bench_objs: "جسم",
    cx_title: "جدول التعقيد", cx_ds: "الهيكل / العملية", cx_time: "الزمن", cx_space: "المساحة", cx_why: "سبب الاختيار",
    rep_title: "التقرير والتصدير", rep_sub: "كل ما تطلبه المادة في التسليم مشروح أو مُولَّد هنا.",
    rep_team: "الفريق", rep_export: "تصدير", exp_cat: "الكتالوج (CSV)", exp_conj: "تقرير الاقترابات (CSV)", exp_json: "تقرير الاقترابات (JSON)", exp_print: "طباعة / حفظ PDF",
    rep_ds: "هياكل البيانات المستخدمة", rep_model: "النموذج المداري وحدوده", rep_credit: "الشكر والمصادر",
    no_conj_export: "شغّل الفحص أولًا (صفحة التتبع).",
    err_file: "تعذّرت قراءة الملف.", tle_loaded: "تم تحميل {n} جسم ({r} مرفوض، {d} مكرر).", tle_none: "لا توجد مجموعات TLE صالحة في الملف.",
    toast_demo: "تم توليد {n} جسم تجريبي.",
    h6: "6 ساعات", h12: "12 ساعة", h24: "24 ساعة", h72: "72 ساعة", k1: "أقل من 1 كم", k5: "أقل من 5 كم", k10: "أقل من 10 كم",
    pc_ph1: "مثال: 900001 / DEMOSTAR-0001", pc_ph2: "مثال: 900002 / DEMO STATION",
    so_id: "الرقم", so_name: "الاسم", so_alt: "الارتفاع", so_period: "زمن الدورة", so_inc: "الميل",
    conj_word: "اقتراب", heo_other: "HEO / أخرى", bad_int: "أدخل عددًا صحيحًا"
  }
};

const I18N = {
  lang: "en",
  set(lang) {
    this.lang = lang;
    document.documentElement.lang = lang;
    document.documentElement.dir = lang === "ar" ? "rtl" : "ltr";
    try { localStorage.setItem("madar.lang", lang); } catch (e) {}
    document.querySelectorAll("[data-i18n]").forEach(el => { el.textContent = t(el.dataset.i18n); });
    document.querySelectorAll("[data-i18n-ph]").forEach(el => { el.placeholder = t(el.dataset.i18nPh); });
    document.querySelectorAll("[data-i18n-title]").forEach(el => { el.title = t(el.dataset.i18nTitle); });
    document.dispatchEvent(new CustomEvent("langchange"));
  },
  init() {
    let l = (navigator.language || "").toLowerCase().startsWith("ar") ? "ar" : "en";
    try { const saved = localStorage.getItem("madar.lang"); if (saved) l = saved; } catch (e) {}
    this.set(l);
  }
};

function t(key, vars) {
  let s = (STRINGS[I18N.lang] && STRINGS[I18N.lang][key]) || STRINGS.en[key] || key;
  if (vars) for (const k in vars) s = s.split("{" + k + "}").join(vars[k]);
  return s;
}
