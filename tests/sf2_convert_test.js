const fs = require("fs"), path = require("path");
const page = fs.readFileSync(path.join(__dirname, "..", "source", "web_page.html"), "utf8");
const a = page.indexOf("function safeName("), b = page.indexOf("function put(");
const c = page.indexOf("function sf2Convert(buf){"), d = page.indexOf("\n})();", c);
eval(page.slice(a, b) + page.slice(c, d));
const out = process.argv[2], bank = path.join(out, "rompler", "My SoundFonts");
fs.mkdirSync(bank, { recursive: true });
const lines = [], seen = {};
let fails = 0;
for (const f of process.argv.slice(3)) {
  const buf = fs.readFileSync(f);
  let insts;
  try { insts = sf2Convert(buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.length)); }
  catch (e) { console.log(path.basename(f) + ": ERROR " + e.message); fails++; continue; }
  let bytes = 0;
  for (const it of insts) {
    if (seen[it.name]) continue; seen[it.name] = 1;
    const dir = path.join(bank, it.name); fs.mkdirSync(dir, { recursive: true });
    fs.writeFileSync(path.join(dir, "zones.txt"), it.zones.map((z, k) => "z" + (k + 1) + ".wav " + z.line).join("\n") + "\n");
    it.zones.forEach((z, k) => { fs.writeFileSync(path.join(dir, "z" + (k + 1) + ".wav"), z.wav); bytes += z.wav.length; });
    if (it.zones.reduce((s, z) => s + z.wav.length, 0) > 1.6 * 1048576) { console.log("  " + it.name + ": over 1.5 MB"); fails++; }
    lines.push(it.name + "|SF2|" + it.env);
  }
  console.log(path.basename(f) + ": " + insts.length + " instruments, " + (bytes / 1048576).toFixed(2) + " MB");
}
fs.writeFileSync(path.join(bank, "bank.txt"), "# DS-FL bank: My SoundFonts\n# folder|group|attack|decay|sustain|release|tone\n" + lines.join("\n") + "\n");
console.log(fails ? "SF2 CONVERT: " + fails + " FAILED" : "SF2 CONVERT OK (" + lines.length + " instruments)");
process.exit(fails ? 1 : 0);
