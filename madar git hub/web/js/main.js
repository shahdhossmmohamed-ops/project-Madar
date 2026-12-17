// ---------------------------------------------------------------------------
//  main.js  --  start-up, page navigation, toast.
// ---------------------------------------------------------------------------
function toast(msg, bad) {
  const el = $("#toast");
  el.textContent = msg; el.className = "toast" + (bad ? " bad" : ""); el.hidden = false;
  clearTimeout(toast.t);
  toast.t = setTimeout(() => { el.hidden = true; }, 3200);
}

function showPage(name) {
  $$(".page").forEach(p => p.classList.toggle("active", p.id === "page-" + name));
  $$("#nav button[data-page]").forEach(b => b.classList.toggle("active", b.dataset.page === name));
  document.body.classList.toggle("nonglobe", name !== "tracker");
  if (name === "catalog") Catalog.render();
  if (name === "report") Report.render();
}

async function main() {
  try {
    I18N.init();
    $("#bootMsg").textContent = "Loading C++ core (WebAssembly)...";
    await Core.init();
    const globe = new Globe($("#globe"));
    const C = window.MADAR_CONFIG;
    globe.loadTexture([window.MADAR_EARTH_DATA, C.earthTexture].concat(C.earthTextureFallbackUrls || []));
    initTracker(globe);
    Catalog.init(); Lab.init(); Report.init();

    $$("#nav button[data-page]").forEach(b => b.onclick = () => showPage(b.dataset.page));
    $("#langBtn").onclick = () => { I18N.set(I18N.lang === "ar" ? "en" : "ar"); $("#langBtn").textContent = I18N.lang === "ar" ? "English" : "العربية"; };
    $("#langBtn").textContent = I18N.lang === "ar" ? "English" : "العربية";

    loadDemo(+$("#demoSize").value);
    Report.render();
    $("#boot").classList.add("gone");
    setTimeout(() => $("#boot").remove(), 700);
  } catch (e) {
    console.error(e);
    $("#bootMsg").innerHTML = "⚠ " + String(e.message || e) + "<br><small>Open the browser console for details.</small>";
  }
}
window.addEventListener("DOMContentLoaded", main);
