// ---------------------------------------------------------------------------
//  core.js  --  loads the C++ core (WebAssembly) and wraps its C interface.
//  Every function below just forwards to C++ and decodes the JSON answer.
// ---------------------------------------------------------------------------
const Core = (() => {
  let x = null;
  const enc = new TextEncoder();
  const dec = new TextDecoder();

  function withStr(s, fn) {
    const b = enc.encode(s);
    const p = x.api_alloc(b.length + 1);
    const m = new Uint8Array(x.memory.buffer, p, b.length + 1);
    m.set(b);
    m[b.length] = 0;
    try { return fn(p); } finally { x.api_free(p); }
  }
  const text = () => dec.decode(new Uint8Array(x.memory.buffer, x.api_json_ptr(), x.api_json_len()));
  const json = () => JSON.parse(text());

  async function init() {
    let bytes;
    if (window.MADAR_WASM_B64) {
      const bin = atob(window.MADAR_WASM_B64);
      bytes = new Uint8Array(bin.length);
      for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    } else {
      bytes = await (await fetch("madar_core.wasm")).arrayBuffer();
    }
    const { instance } = await WebAssembly.instantiate(bytes, {
      wasi_snapshot_preview1: { fd_close: () => 0, fd_seek: () => 0, fd_write: () => 0 }
    });
    x = instance.exports;
    if (x._initialize) x._initialize();
  }

  const objArgs = (o) => [o.id, o.name, o.type, o.inc, o.raan, o.ecc, o.argp, o.ma, o.mm, o.radius || 0, o.epoch];

  return {
    init,
    // ---- catalogue ----
    loadDemo: (n, seed, epoch) => x.api_load_demo(n, seed, epoch),
    loadTle: (txt, replace) => { withStr(txt, p => x.api_load_tle(p, replace ? 1 : 0)); return json(); },
    size: () => x.api_size(),
    add: (o) => { withStr(o.name, p => x.api_add(o.id, p, o.type, o.inc, o.raan, o.ecc, o.argp, o.ma, o.mm, o.radius || 0, o.epoch)); return json(); },
    update: (o) => { withStr(o.name, p => x.api_update(o.id, p, o.type, o.inc, o.raan, o.ecc, o.argp, o.ma, o.mm, o.radius || 0, o.epoch)); return json(); },
    remove: (id) => { x.api_remove(id); return json(); },
    get: (id) => { x.api_get(id); return json(); },
    search: (q, limit = 8) => { withStr(q, p => x.api_search(p, limit)); return json(); },
    sorted: (key, asc, off, limit) => { x.api_sorted(key, asc ? 1 : 0, off, limit); return json(); },
    band: (lo, hi, limit = 50) => { x.api_altitude_band(lo, hi, limit); return json(); },
    stats: () => { x.api_stats(); return json(); },
    congestion: (c) => { x.api_congestion(c); return json(); },
    debrisSources: (n) => { x.api_debris_sources(n); return json(); },
    reentry: (n) => { x.api_reentry(n); return json(); },
    exportCsv: () => { x.api_export_csv(); return text(); },
    // ---- 3-D view ----
    positions: (tMin, filter) => {
      const n = x.api_compute_positions(tMin, filter);
      const pos = new Float32Array(x.memory.buffer, x.api_positions_ptr(), n * 3).slice();
      const flags = new Uint8Array(x.memory.buffer, x.api_flags_ptr(), n).slice();
      const ids = new Int32Array(x.memory.buffer, x.api_ids_ptr(), n).slice();
      return { n, pos, flags, ids };
    },
    positionsOnly: (tMin, filter, out) => {   // refresh coordinates without copying flags/ids
      const n = x.api_compute_positions(tMin, filter);
      const view = new Float32Array(x.memory.buffer, x.api_positions_ptr(), n * 3);
      out.set(view);
      return n;
    },
    orbitPath: (id, tMin, n = 180) => {
      const c = x.api_orbit_path(id, tMin, n);
      return new Float32Array(x.memory.buffer, x.api_positions_ptr(), c * 3).slice();
    },
    state: (id, tMin) => { x.api_state(id, tMin); return json(); },
    // ---- conjunctions ----
    screenBegin: (start, windowMin, stepSec, thrKm) => x.api_screen_begin(start, windowMin, stepSec, thrKm),
    screenAdvance: (steps) => x.api_screen_advance(steps) === 1,
    screenProgress: () => x.api_screen_progress(),
    screenFinish: (limit) => { x.api_screen_finish(limit); return json(); },
    pair: (a, b, start, windowMin) => { x.api_pair(a, b, start, windowMin); return json(); },
    // ---- lab ----
    lab: {
      avlReset: () => { x.api_lab_avl_reset(); },
      avlInsert: (k) => { x.api_lab_avl_insert(k); return json(); },
      avlRemove: (k) => { x.api_lab_avl_remove(k); return json(); },
      heapReset: () => x.api_lab_heap_reset(),
      heapPush: (v) => { x.api_lab_heap_push(v); return json(); },
      heapPop: () => { x.api_lab_heap_pop(); return json(); },
      hashReset: () => x.api_lab_hash_reset(),
      hashInsert: (k) => { x.api_lab_hash_insert(k); return json(); },
      hashErase: (k) => { x.api_lab_hash_erase(k); return json(); },
      hashFind: (k) => { x.api_lab_hash_find(k); return json(); },
      sort: (arr) => {
        const p = x.api_alloc(arr.length * 4 + 4);
        new Int32Array(x.memory.buffer, p, arr.length).set(arr);
        x.api_lab_sort(p, arr.length);
        x.api_free(p);
        return json();
      },
      bench: (what, reps, lo, hi) => {
        const t0 = performance.now();
        if (what === "hash") x.api_bench_hash(reps);
        else if (what === "hashScan") x.api_bench_linear(reps);
        else if (what === "band") x.api_bench_band_avl(reps, lo, hi);
        else x.api_bench_band_linear(reps, lo, hi);
        return performance.now() - t0;
      }
    }
  };
})();
