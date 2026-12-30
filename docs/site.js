// Without this file the page still shows everything, only the keys and the two buttons do nothing.
const root = document.documentElement
const system = matchMedia('(prefers-color-scheme: light)')
const isLight = () => root.dataset.theme ? root.dataset.theme === 'light' : system.matches

// The pictures exist in both themes.
const themeButton = document.getElementById('theme')
function applyTheme() {
  for (const s of document.querySelectorAll('source')) s.media = isLight() ? 'all' : 'not all'
  themeButton.textContent = isLight() ? 'Dark' : 'Light'
  themeButton.setAttribute('aria-label', isLight() ? 'Use the dark theme' : 'Use the light theme')
}
themeButton.hidden = false
themeButton.onclick = () => {
  root.dataset.theme = isLight() ? 'dark' : 'light'
  try { localStorage.setItem('theme', root.dataset.theme) } catch {}
  applyTheme()
}
system.addEventListener('change', applyTheme)
applyTheme()

// Keys and what they open.
const stage = document.getElementById('stage')
const tabs = [...document.querySelectorAll('[role=tab]')]
function show(tab) {
  for (const t of tabs) {
    t.setAttribute('aria-selected', t === tab)
    t.tabIndex = t === tab ? 0 : -1
  }
  const name = tab.dataset.picture
  const img = stage.querySelector('img')
  stage.querySelector('source').srcset = `images/${name}-light.png`
  img.src = `images/${name}-dark.png`
  img.alt = tab.dataset.alt
  stage.dataset.shows = name
  stage.setAttribute('aria-labelledby', tab.id)
  document.getElementById('stage-text').textContent = tab.dataset.text
}
tabs.forEach((tab, i) => {
  tab.onclick = () => show(tab)
  tab.onkeydown = e => {
    const to = { ArrowRight: i + 1, ArrowLeft: i - 1, Home: 0, End: tabs.length - 1 }[e.key]
    if (to === undefined) return
    e.preventDefault()
    const next = tabs[(to + tabs.length) % tabs.length]
    next.focus()
    show(next)
  }
})

// The two folder windows, drawn alike, open after the times that were measured.
const files = ['#8abf3a', '#dc8433', '#ee4a78', '#a32bc9', '#4d55f0', '#1c93c9', '#2cc07c', '#dc8433']
const drawing = `<svg viewBox="0 0 640 360" aria-hidden="true"><rect class="f-back" width="640" height="360"/><path class="f-head" d="M0 0h640v64H0z"/>
<rect class="f-back" x="14" y="10" width="130" height="24" rx="6"/><rect class="f-back" x="110" y="40" width="330" height="17" rx="5"/><rect class="f-back" x="452" y="40" width="174" height="17" rx="5"/>
<g class="inside">${[0, 1, 2, 3, 4, 5].map(i => `<rect class="f-line" x="22" y="${88 + i * 32}" width="${[86, 104, 72, 94, 80, 100][i]}" height="9" rx="4.5"/>`).join('')}
${files.map((c, i) => `<rect x="${186 + i % 4 * 110}" y="${86 + (i >> 2) * 122}" width="88" height="62" rx="3" fill="${c}"/><rect class="f-line" x="${200 + i % 4 * 110}" y="${160 + (i >> 2) * 122}" width="60" height="8" rx="4"/>`).join('')}</g></svg>`
const windows = [...document.querySelectorAll('.window')]
for (const w of windows) w.innerHTML = drawing
const buttons = document.querySelector('.race-buttons')
buttons.hidden = false
let running = 0
buttons.onclick = e => {
  const slow = Number(e.target.dataset.slow)
  if (!slow) return
  const run = ++running
  for (const w of windows) w.parentElement.className = ''
  // A short pause first, so that the eye sees both places empty.
  const start = performance.now() + 500
  requestAnimationFrame(function step(now) {
    if (run !== running) return
    let open = 0
    for (const w of windows) {
      const t = (now - start) / slow
      w.parentElement.className = t >= w.dataset.full ? 'ready' : t >= w.dataset.shell ? 'shell' : ''
      if (t < w.dataset.full) open++
    }
    if (open) requestAnimationFrame(step)
  })
}

// The clock in the bar.
const day = document.getElementById('day'), time = document.getElementById('time')
function tick() {
  const now = new Date()
  day.textContent = `${now.toLocaleDateString('en', { weekday: 'short' })} ${now.getDate()}`
  time.textContent = now.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' })
  setTimeout(tick, 60000 - now % 60000)
}
document.querySelector('.clock').hidden = false
tick()
