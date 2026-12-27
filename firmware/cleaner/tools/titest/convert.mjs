// SPDX-License-Identifier: GPL-3.0-only
// convert.mjs PAGE.html SET_DIR OUT_DIR: each test's single through that page's own converter: OUT/NNN.raw (256 bytes, and
// the 28 of its page C that the engine reads by themselves, where that page makes them)
import fs from "fs"; const [,, page, set, out] = process.argv; fs.mkdirSync(out, { recursive: true });
const h = fs.readFileSync(page, "utf8"), i = h.indexOf("const BK = (() => {"), j = h.indexOf("module.exports = BK;", i);
const BK = new Function("module", h.slice(i, j + 20) + "\nreturn BK;")({ exports: {} });
for (const f of fs.readdirSync(set + "/syx")) {
  const b = new Uint8Array(fs.readFileSync(set + "/syx/" + f)), r = BK.parseFile(b, f);
  if (BK.tiMap && !r.singles[0].tix) BK.tiMap(r, b, { fb: 1, tape: 1, rv: 1, wtl: 1 });
  fs.writeFileSync(`${out}/${f.slice(0, 3)}.raw`, [...r.singles[0].data, ...(r.singles[0].tix || [])].length > 256 ? Uint8Array.from([...r.singles[0].data, ...r.singles[0].tix]) : r.singles[0].data);
}
