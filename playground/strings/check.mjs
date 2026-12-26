import { scenes, voices, END } from './score.mjs'; import { parse } from './player.mjs'; import { when, SECONDS } from './perform.mjs'
for (const s of scenes) console.log(s.name, when(s.at).toFixed(1))
console.log('end', SECONDS.toFixed(1))
for (const [n, v] of Object.entries(voices)) for (const s of v.segs) { const t = parse(s.text).reduce((a, x) => a + x.beats, 0), bars = s.text.split('|').map((b) => { try { return parse(b).reduce((a, x) => a + x.beats, 0) } catch { return '?' } }); console.log(n, s.at, s.way, t.toFixed(2), '->', (s.at + t).toFixed(2)) }
