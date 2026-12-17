# MADAR — Orbital Space Debris Tracker

**Course:** Data Structures (CF216) · **University:** Innovation University, Faculty of Computers & IT
**Language:** C++17 (core, console app, tests) · WebAssembly + WebGL (browser front end)

## Team

| # | Name | University ID | Group | Role |
|---|------|---------------|-------|------|
| 1 | Haneen Mostafa Ibrahim | 25030059 | G2 | |
| 2 | Shahd Hossam Mohamed | 25030277 | G2 | |
| 3 | Mariam Ahmed Fathy | 25030088 | G16 | Team leader |

> The same names also appear on the in-app *Report & Export* page (they come from `web/js/config.js`).

## What it is

A tracker for objects orbiting the Earth (active satellites, debris, rocket bodies). It shows them in 3-D, predicts
close approaches (conjunctions), estimates collision probability, ranks the most crowded orbits and debris sources
and lists objects about to re-enter. The point of the project is the **data structures that make this fast**:

| Structure (all hand-written, `src/`) | Used for | Time |
|---|---|---|
| **AVL tree** `avl_tree.hpp` (augmented with max-apogee per node) | index of every object by perigee/apogee altitude; band queries, conjunction pre-filter, orbital congestion | insert/delete/find O(log n); range query O(log n + k) |
| **Hash table with rehashing** `hash_table.hpp` | NORAD id → object; the 3-D cell grid of the conjunction sweep; grouping debris by parent event | O(1) average; rehash amortised O(1) |
| **Binary heap (priority queue)** `binary_heap.hpp` | serves the conjunction with the highest collision probability first | push/pop O(log n) |
| **QuickSort** `sorting.hpp` (median-of-three, insertion sort for small ranges) | every sorted table, debris ranking, re-entry list | O(n log n) average |
| **Dynamic array** `dynarray.hpp` | replacement for `std::vector` | amortised O(1) push |

No ready-made container or sort (`std::vector`, `std::map`, `std::sort`, …) is used for the data structures above.
`std::string` is used only for text.

## How to run

### 1. Web application (the main demo)
Double-click **`web/index.html`** (Chrome, Edge or Firefox). Nothing to install: the compiled C++ core is embedded in
`web/js/wasm_data.js`.

* The default catalogue is **synthetic demonstration data** (clearly labelled *DEMO DATA* in the header).
* To use real objects: download a TLE file from <https://celestrak.org/NORAD/elements/> (for example
  `gp.php?GROUP=active&FORMAT=tle`) and press **LOAD TLE FILE**.
* The Earth picture is `web/assets/earth.jpg` (equirectangular map). It is also embedded in `web/js/earth_data.js`, so it shows
  even when `index.html` is opened by double-click. If you replace the picture, regenerate that file (see `tools/embed_earth.py`).
  Without any picture the globe is drawn procedurally.

### 2. Console application
```
make console
./build/madar            # synthetic data
./build/madar my.tle     # real TLE file
```
Menu: add / delete / edit / search / sort / altitude query / conjunction screening / collision probability /
statistics / load TLE.

### 3. Unit tests (20,000+ checks)
```
make test
```

### 4. Rebuilding the WebAssembly core (optional)
Needs clang with the `wasm32-wasi` target (e.g. [wasi-sdk](https://github.com/WebAssembly/wasi-sdk)):
```
make web WASI_SDK=/path/to/wasi-sdk
```

## Folder map

```
src/            C++ core  (dynarray, avl_tree, hash_table, binary_heap, sorting, orbit, catalog,
                           conjunction, demo_data, wasm_api, main = console app)
tests/          test_all.cpp  – unit tests for every structure and the engine
web/            browser app (index.html, js/, css/, madar_core.wasm)
docs/           report (PDF), presentation (PDF), report.html (source of the PDF), screenshots, test transcripts
tools/          helper scripts (embed wasm, run console test cases)
Makefile
```

## Features checklist (course requirements)

| Requirement | Where |
|---|---|
| C++ | `src/`, `tests/` |
| Runnable program with data entry, validation, add / search / edit / delete / display | console app and web *Catalog* page |
| At least two data structures actually used | AVL tree, hash table, heap, QuickSort (see table above) |
| Time and space complexity explained, with the reason for each choice | report, *Data Structures Lab → Complexity table*, comments at the top of every header |
| Functions / classes, not everything in `main()` | `Catalog`, `ScreeningSession`, `AltitudeAVL`, `HashTable`, … |
| Exceptional cases (empty structure, missing item, bad input) | unit tests + `docs/test_outputs.txt` |
| Tests with real outputs | `make test`, `docs/test_outputs.txt` |
| No ready-made functions hiding the structures | all structures written by hand |
| Arabic / English UI | language button in the web app |

## Honest limits

* **Orbit model:** two-body motion plus the first-order J2 drift — **not SGP4**. No drag, no Sun/Moon gravity.
  Good enough to show the data structures and compare objects over a few days, not for real operations.
* **Collision probability** is an educational estimate (Gaussian position error, small-hard-body formula).
* **Re-entry lifetime** is a rough altitude table, not a drag model.
* The built-in catalogue is **generated**; a few objects named `TEST-ENCOUNTER-n` are deliberately placed on crossing
  orbits so the screening has something to find.
* The number of conjunctions found depends strongly on the catalogue size and the window (it is not proportional): the
  synthetic mega-constellation shells can produce many sub-kilometre pairs for some sizes. The default demo size is 2000
  objects, the same as the console application and `docs/test_outputs.txt`.
* "Recent re-entries" needs a live decay feed and is therefore not available offline.

## Credits

* The interface idea, layout and feature set are inspired by **OrbitSmith** (<https://orbitsmith.net>) by Seita Iizuka,
  who gave written permission to use the layout and feature set as a guide, on condition that OrbitSmith is credited and
  that our own work is clearly documented as ours. All code, data structures, the simulation and the pages in this
  repository were written from scratch for this project.
* `days_from_civil` date algorithm: Howard Hinnant. Earth map picture: NASA Visible Earth, *Blue Marble* collection (<https://visibleearth.nasa.gov/collection/1484/blue-marble>).
* Real orbital data (optional): CelesTrak and Space-Track.
