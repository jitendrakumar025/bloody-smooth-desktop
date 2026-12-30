// Puts other words in the language files: node bench/reword.js FILE, with lines "lang | English | translation".
const fs = require('fs'), dir = __dirname + '/../app/words/', en = fs.readFileSync(dir + 'en.txt', 'utf8').split('\n')
for (const line of fs.readFileSync(process.argv[2], 'utf8').split('\n').filter(Boolean)) {
  const [lang, key, text] = line.split(' | ').map(s => s.trim()), at = en.indexOf(key)
  if (at < 0 || !text) { console.log('not there:', line); continue }
  const file = dir + lang + '.txt', all = fs.readFileSync(file, 'utf8').split('\n'); all[at] = text; fs.writeFileSync(file, all.join('\n'))
}
