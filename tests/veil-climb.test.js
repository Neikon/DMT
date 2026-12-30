// Tests for climbToMenu in motion/dmtmotion/contents/code/main.js.
// Extracts the real function from the source (brace matching) instead of
// testing a copy, so a change in main.js breaks this test.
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

let byId;
const mk = (id, parent, veil, modal = false) => ({
    id, modal, veil, parent,
    transientFor() { return parent ? byId.get(parent) || null : null; }
});
const cases = [
    // chain of three popups in ascending stacking order -> topmost parent
    { wins: [["a", null, true], ["b", "a", true], ["c", "b", true]], start: "c", expect: "a", expectIndex: 0 },
    // parent below surface in stacking order -> climb
    { wins: [["c", null, true], ["b", "c", true]], start: "b", expect: "c", expectIndex: 0 },
    // parent above surface in stacking order -> do not climb
    { wins: [["b", "a", true], ["a", null, true]], start: "b", expect: "b", expectIndex: 0 },
    // parent is not a veil surface -> do not climb
    { wins: [["a", null, false], ["b", "a", true]], start: "b", expect: "b", expectIndex: 1 },
    // parent not in the stacking list -> do not climb
    { wins: [["b", "ghost", true]], start: "b", expect: "b", expectIndex: 0 },
    // no parent
    { wins: [["a", null, true]], start: "a", expect: "a", expectIndex: 0 },
    // modal surface -> do not climb
    { wins: [["a", null, true], ["b", "a", true, true]], start: "b", expect: "b", expectIndex: 1 },
    // gap between parent and surface -> climb over the gap
    { wins: [["a", null, true], ["x", null, false], ["b", "a", true]], start: "b", expect: "a", expectIndex: 0 },
    // parent is the surface itself (same index) -> do not climb, do not loop forever
    { wins: [["a", "a", true]], start: "a", expect: "a", expectIndex: 0 },
];
let failures = 0;
for (const c of cases) {
    byId = new Map(c.wins.map(([id, p, v, m]) => [id, mk(id, p, v, m)]));
    const wins = c.wins.map(([id]) => byId.get(id));
    const { surface, surfaceIndex } = climbToMenu(wins, byId.get(c.start), (w) => w && w.veil);
    const ok = surface.id === c.expect && surfaceIndex === c.expectIndex;
    console.log(`${ok ? "PASS" : "FAIL"} start=${c.start} got=${surface.id}@${surfaceIndex} expect=${c.expect}@${c.expectIndex}`);
    if (!ok) failures++;
}
process.exit(failures ? 1 : 0);
