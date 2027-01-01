// Makes app/words_table.blood from the files in app/words, and tells what is wrong with them.
//   node bench/words.js          checks and makes the table
//   node bench/words.js new      also writes the texts of the code into app/words/en.txt, one for each line
// en.txt has the English texts. Every other file has the same number of lines, and each says what the line of en.txt says.
const fs = require('fs'), path = require('path');
const app = path.join(__dirname, '..', 'app'), dir = path.join(app, 'words');
const tongues = ['en', 'cs', 'de', 'es', 'fr', 'it', 'hu', 'pl', 'pt', 'vi', 'tr', 'ru', 'ja', 'zh-hans', 'zh-hant', 'ko'];
const forms = { cs: 3, pl: 3, ru: 3, de: 2, es: 2, fr: 2, it: 2, pt: 2 };

// ---- The texts in the code ----
const found = new Set();
const plain = s => s.replace(/\\u\{([0-9a-fA-F]+)\}/g, (_, h) => String.fromCodePoint(parseInt(h, 16))).replace(/\\(["\\])/g, '$1').replace(/\$\$/g, '$');
for (const f of fs.readdirSync(app)) {
  if (!f.endsWith('.blood') || ['words.blood', 'tongue.blood', 'words_table.blood'].includes(f) || f.endsWith('_tests.blood')) continue;
  const s = fs.readFileSync(path.join(app, f), 'utf8');
  for (const m of s.matchAll(/\b(t|tr|said)\("((?:[^"\\]|\\.)*)"/g)) if (!m[2].includes('${')) found.add(plain(m[2]));
  for (const m of s.matchAll(/"((?:[^"\\]|\\.)*\{0\}(?:[^"\\]|\\.)*)"/g)) if (!m[1].includes('$') && !m[1].includes('\\u{e}')) found.add(plain(m[1]));
  // A text between its marks, as in the C files below.
  for (const m of s.matchAll(/\\u\{e\}([^"\\$]+)\\u\{(?:f|10)\}/g)) found.add(m[1]);
  for (const m of s.matchAll(/smooth\.keys\("((?:[^"\\]|\\.)*)"\)/g)) for (const k of plain(m[1]).split(/[+]/)) { const w = k.trim(); if (w.length > 1 && !/^(F\d+|1…9)$/.test(w)) found.add(w + '@key'); }
}
found.add('{0}%');
for (const f of fs.readdirSync(path.join(app, 'native'))) {
  if (!f.endsWith('.c')) continue;
  const s = fs.readFileSync(path.join(app, 'native', f), 'utf8');
  for (const m of s.matchAll(/words_wide\("([^"]*)"\)/g)) found.add(m[1]);
  for (const m of s.matchAll(/\\016([^"\\]*)\\(?:017|020)/g)) if (!/[%"]/.test(m[1])) found.add(m[1]);
  for (const m of s.matchAll(/\/\* word \*\/ L?"([^"]*)"/g)) found.add(m[1]);
}
const days = /const DAYS: \[str; \d+\] = \[([^\]]*)\]/.exec(fs.readFileSync(path.join(app, 'tongue.blood'), 'utf8'))[1];
for (const m of days.matchAll(/"([^"]*)"/g)) found.add(m[1]);

const read = t => fs.readFileSync(path.join(dir, t + '.txt'), 'utf8').replace(/\r/g, '').replace(/\n$/, '').split('\n');
if (process.argv[2] === 'new') {
  fs.mkdirSync(dir, { recursive: true });
  const old = fs.existsSync(path.join(dir, 'en.txt')) ? read('en') : [];
  const kept = old.filter(k => found.has(k)), more = [...found].filter(k => !old.includes(k));
  // Lines that are not needed any more go in every language.
  for (const t of tongues.slice(1)) if (fs.existsSync(path.join(dir, t + '.txt'))) { const v = read(t); fs.writeFileSync(path.join(dir, t + '.txt'), old.map((k, i) => found.has(k) ? v[i] : null).filter(x => x != null).join('\n') + '\n'); }
  fs.writeFileSync(path.join(dir, 'en.txt'), kept.concat(more).join('\n') + '\n');
  console.log(kept.length + ' texts stay, ' + more.length + ' are new');
}

// ---- The words ----
let bad = 0;
const say = s => { if (bad++ < 60) console.log(s); };
const en = read('en');
for (const k of found) if (!en.includes(k)) say('not in en.txt: ' + k);
en.forEach((k, i) => { if (!found.has(k)) say('nobody needs line ' + (i + 1) + ': ' + k); if (en.indexOf(k) !== i) say('twice: ' + k); });
const order = en.map((k, i) => i).sort((a, b) => Buffer.compare(Buffer.from(en[a]), Buffer.from(en[b])));
const slots = s => [...new Set(s.match(/\{\d\}/g) || [])].sort().join('');
const lines = {};
for (const t of tongues.slice(1)) {
  if (!fs.existsSync(path.join(dir, t + '.txt'))) { say('no file for ' + t); lines[t] = en; continue; }
  const v = lines[t] = read(t);
  if (v.length !== en.length) say(t + ' has ' + v.length + ' lines instead of ' + en.length);
  en.forEach((k, i) => {
    const w = v[i];
    if (!w) return say(t + ' ' + (i + 1) + ' is empty: ' + k);
    const parts = w.replace(/^\d~/, '').split('¦');
    for (const p of parts) if (slots(p) !== slots(k)) say(t + ' ' + (i + 1) + ' has other places: ' + k + ' = ' + w);
    if (parts.length > 1 && parts.length !== forms[t]) say(t + ' ' + (i + 1) + ' has ' + parts.length + ' forms: ' + w);
    if (k.includes('¦') && forms[t] && parts.length !== forms[t]) say(t + ' ' + (i + 1) + ' needs ' + forms[t] + ' forms: ' + w);
    if (/@/.test(w)) say(t + ' ' + (i + 1) + ' has an @: ' + w);
    if (/^\s|\s$/.test(w)) say(t + ' ' + (i + 1) + ' has a space at its end: ' + w);
  });
}
// All words of all languages in one text, and where each of them begins.
const c = s => s.replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\$/g, '$$$$');
let at = 0;
const ats = [0], rows = [];
for (const t of tongues) for (const i of order) { const w = (t === 'en' ? en : lines[t])[i] || en[i]; ats.push(at += Buffer.byteLength(w)); rows.push(c(w)); }
fs.writeFileSync(path.join(app, 'words_table.blood'), '/// Made by bench/words.js from the files in app/words. Do not change it here.\nnamespace smooth.tongue\n\nconst WORDS: u64 = ' + en.length + '\nconst ALL: str = "' + rows.join('') + '"\nconst AT: [u32; ' + ats.length + '] = [' + ats.join(', ') + ']\n');
console.log(en.length + ' texts, ' + (bad ? bad + ' things are wrong' : 'all right in ' + tongues.length + ' languages'));
process.exit(bad ? 1 : 0);
