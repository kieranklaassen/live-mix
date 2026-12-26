// Turns a written part into what a player does: when, how strong, how the knobs move.
import fs from 'node:fs'
export const R = 48000
const N = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 }
export const midi = (n) => {
  const [, l, a, o] = /^([A-G])([b#]?)(\d)$/.exec(n)
  return N[l] + (a === 'b' ? -1 : a === '#' ? 1 : 0) + 12 * (+o + 1)
}
export const hz = (m) => 440 * 2 ** ((m - 69) / 12)
export const clamp = (x, a, b) => Math.min(b, Math.max(a, x))
export function rng(seed) {
  let s = seed >>> 0
  const u = () => {
    s = (s + 0x6d2b79f5) >>> 0
    let t = Math.imul(s ^ (s >>> 15), 1 | s)
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296
  }
  return { u, g: () => Math.sqrt(-2 * Math.log(1 - u() * 0.9999)) * Math.cos(2 * Math.PI * u()) }
}
/** points [[x, y], ...] joined by smooth curves; two points at one x are a step */
export const curve = (pts) => (x) => {
  if (x <= pts[0][0]) return pts[0][1]
  for (let i = pts.length - 2; i >= 0; i--)
    if (x >= pts[i][0]) {
      const [a, p] = pts[i],
        [b, q] = pts[i + 1]
      if (b <= a || x >= b) {
        if (x >= b && i < pts.length - 2) continue
        return q
      }
      const u = (x - a) / (b - a)
      return p + (q - p) * u * u * (3 - 2 * u)
    }
  return pts.at(-1)[1]
}
/** "D4+F4/2> E4 -/1": notes, beats after a slash (kept until the next), marks: > accent, ' short, , a breath after, ~ slide into the next, = tied on (no gap) */
export function parse(text) {
  const out = []
  let beats = 1
  for (const w of text.replace(/\|/g, ' ').trim().split(/\s+/)) {
    const m = /^([A-G#b0-9+-]+?)([>'^,~*]*)(?:\/([\d.]+))?([>'^,~*]*)$/.exec(w)
    if (!m) throw Error('cannot read ' + w)
    if (m[3]) beats = +m[3]
    out.push({ keys: m[1] === '-' ? [] : m[1].split('+').map(midi), beats, marks: m[2] + m[4] })
  }
  // a written breath is taken from the note, never from the bar
  out.forEach((n, i) => {
    const rest = out[i + 1] && !out[i + 1].keys.length ? out[i + 1].beats : 0,
      whole = (x) => Math.abs(x * 4 - Math.round(x * 4)) < 1e-6
    n.sounds = n.beats
    if (n.marks.includes(',') && !whole(n.beats) && !whole(n.beats + rest))
      n.beats = Math.ceil(n.beats * 2) / 2
  })
  return out
}
export function tempo(sections) {
  // sections: [{at, bpm, shape: [[beat, factor]]}] in beats from the start
  const r = rng(77),
    T = [0.6],
    step = 1 / 64
  let drift = 0
  const shape = sections.map((s) =>
    curve(
      s.shape ?? [
        [0, 1],
        [1, 1],
      ],
    ),
  )
  const end = sections.at(-1).at + 80
  for (let i = 0; i < end / step; i++) {
    const b = i * step
    let k = sections.length - 1
    while (sections[k].at > b + 1e-9) k--
    if (i % 64 === 0) drift = 0.5 * drift + 0.016 * r.g()
    T.push(
      T[i] +
        (((60 / sections[k].bpm) * step) / shape[k](b - sections[k].at)) * (1 + drift) +
        (Math.abs(b - (sections[k + 1]?.at ?? 1e9) + step) < 1e-9 ? (sections[k].wait ?? 0) : 0),
    )
  }
  return (b) => {
    const x = b / step,
      i = Math.floor(x)
    return T[i] + (T[i + 1] - T[i]) * (x - i)
  }
}
export async function device(id, dir) {
  const m = JSON.parse(fs.readFileSync(`${dir}/${id}.json`)),
    { instance } = await WebAssembly.instantiate(fs.readFileSync(`${dir}/${id}.wasm`), {})
  const d = instance.exports
  d._initialize?.()
  d.device_init(R, d.device_max_block_frames())
  const index = new Map(m.params.map((p, i) => [p.key, i])),
    names = new Map(m.params.map((p) => [p.key, p.choices]))
  const set = (k, v) => {
    if (!index.has(k)) throw Error(id + ' has no ' + k)
    if (typeof v === 'string') {
      v = names.get(k).indexOf(v)
      if (v < 0) throw Error(id + ' ' + k + ' cannot be that')
    }
    d.device_set_param(index.get(k), v)
  }
  m.params.forEach((p, i) => d.device_set_param(i, p.default))
  return { d, set, has: (k) => index.has(k), v: (p, n) => new Float32Array(d.memory.buffer, p, n) }
}
const AX = { bend: 0, press: 1, slide: 2 }
/** notes [{t, end, m, gain, press?: t => v, slide?, bend?}], knobs [{key, f: t => v}], steps [[t, key, value]] */
export async function render(id, dir, { notes, knobs, steps }, sec) {
  const h = await device(id, dir),
    ev = []
  notes.forEach((n, i) => {
    ev.push([n.t, 2, i])
    ev.push([n.end, 1, i])
  })
  steps.forEach((s) => ev.push([s[0], 0, s]))
  ev.sort((a, b) => a[0] - b[0] || a[1] - b[1])
  const T = Math.floor(sec * R),
    L = new Float32Array(T),
    Q = new Float32Array(T),
    live = new Set()
  let e = 0
  for (let t = 0; t < T; t += 128) {
    if ((t / 128) % 4 === 0) for (const { key, f } of knobs) h.set(key, f(t / R))
    for (; e < ev.length && ev[e][0] * R <= t; e++) {
      const [, what, x] = ev[e]
      if (what === 0) h.set(x[1], x[2])
      else if (what === 1) {
        h.d.device_note_off(x + 1)
        live.delete(x)
      } else {
        h.d.device_note_on(x + 1, hz(notes[x].m), notes[x].gain)
        live.add(x)
        for (const a of ['press', 'slide', 'bend'])
          if (notes[x][a]) h.d.device_note_finger(x + 1, AX[a], notes[x][a](t / R))
      }
    }
    if ((t / 128) % 2 === 0)
      for (const x of live)
        for (const a of ['press', 'slide', 'bend'])
          if (notes[x][a]) h.d.device_note_finger(x + 1, AX[a], notes[x][a](t / R))
    const n = Math.min(128, T - t)
    h.d.device_process(n)
    L.set(h.v(h.d.device_out_left(), n), t)
    Q.set(h.v(h.d.device_out_right(), n), t)
  }
  return [L, Q]
}
export function wav(file, p, gain = 1) {
  const n = p[0].length,
    b = Buffer.alloc(44 + n * 8)
  b.write('RIFF', 0)
  b.writeUInt32LE(36 + n * 8, 4)
  b.write('WAVEfmt ', 8)
  b.writeUInt32LE(16, 16)
  b.writeUInt16LE(3, 20)
  b.writeUInt16LE(2, 22)
  b.writeUInt32LE(R, 24)
  b.writeUInt32LE(R * 8, 28)
  b.writeUInt16LE(8, 32)
  b.writeUInt16LE(32, 34)
  b.write('data', 36)
  b.writeUInt32LE(n * 8, 40)
  for (let i = 0; i < n; i++) {
    b.writeFloatLE(p[0][i] * gain, 44 + i * 8)
    b.writeFloatLE(p[1][i] * gain, 48 + i * 8)
  }
  fs.writeFileSync(file, b)
}
export function readWav(file) {
  const b = fs.readFileSync(file),
    n = (b.length - 44) / 8,
    f = new Float32Array(b.buffer.slice(b.byteOffset + 44, b.byteOffset + b.length)),
    L = new Float32Array(n),
    Q = new Float32Array(n)
  for (let i = 0; i < n; i++) {
    L[i] = f[2 * i]
    Q[i] = f[2 * i + 1]
  }
  return [L, Q]
}
