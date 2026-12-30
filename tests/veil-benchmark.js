// Benchmark for the Veil popup climb (#106 / #120).
// Compares the pre-#106 loop (indexOf(parent) and indexOf(surface) per
// iteration) against the real climbToMenu extracted from main.js, over a
// stacking order of N windows with a popup chain of depth D. Reports
// median times and fails only if the new code is clearly slower.
"use strict";
const fs = require("fs");
const path = require("path");

const source = fs.readFileSync(
    path.join(__dirname, "..", "motion", "dmtmotion", "contents", "code", "main.js"), "utf8");
const start = source.indexOf("function climbToMenu(");
if (start < 0) throw new Error("climbToMenu not found in main.js");
let depth = 0, end = start;
for (; end < source.length; end++) {
    if (source[end] === "{") depth++;
    else if (source[end] === "}") { depth--; if (!depth) break; }
}
const climbToMenu = new Function(`"use strict";\n${source.slice(start, end + 1)}\nreturn climbToMenu;`)();

// Pre-#106 loop, transcribed from the original updateVeil.
function climbOld(windows, surface, isVeil) {
    while (surface && !surface.modal && isVeil(surface)) {
        const parent = surface.transientFor();
        const parentIndex = windows.indexOf(parent);
        if (parentIndex < 0 || parentIndex >= windows.indexOf(surface) || !isVeil(parent))
            break;
        surface = parent;
    }
    return surface;
}

function buildStack(n, chainDepth) {
    // chainDepth popups at the bottom of the stack, each transient of the
    // previous one; the remaining windows are plain normal windows above.
    const byId = new Map();
    const windows = [];
    for (let i = 0; i < chainDepth; i++) {
        const w = { id: `popup-${i}`, veil: true, parent: i ? `popup-${i - 1}` : null,
                    transientFor() { return this.parent ? byId.get(this.parent) : null; } };
        byId.set(w.id, w); windows.push(w);
    }
    for (let i = chainDepth; i < n; i++)
        windows.push({ id: `win-${i}`, veil: false, transientFor() { return null; } });
    return { windows, top: byId.get(`popup-${chainDepth - 1}`) };
}

function median(samples) {
    const sorted = [...samples].sort((a, b) => a - b);
    return sorted[Math.floor(sorted.length / 2)];
}
function timeIt(fn, runs, reps) {
    const samples = [];
    for (let r = 0; r < runs; r++) {
        const t0 = performance.now();
        for (let i = 0; i < reps; i++) fn();
        samples.push((performance.now() - t0) / reps);
    }
    return median(samples);
}

let failures = 0;
for (const n of [100, 500, 1000]) {
    const { windows, top } = buildStack(n, Math.min(n, 200));
    const isVeil = (w) => w && w.veil;
    const oldMs = timeIt(() => climbOld(windows, top, isVeil), 11, 200);
    const newMs = timeIt(() => climbToMenu(windows, top, isVeil), 11, 200);
    const ok = newMs <= oldMs * 1.2;
    console.log(`${ok ? "PASS" : "FAIL"} N=${n} depth=${Math.min(n, 200)} old=${oldMs.toFixed(3)}ms new=${newMs.toFixed(3)}ms ratio=${(newMs / oldMs).toFixed(2)}`);
    if (!ok) failures++;
}
process.exit(failures ? 1 : 0);
