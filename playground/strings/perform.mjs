import { parse, tempo, curve, clamp, rng } from './player.mjs'
import { scenes, voices, END } from './score.mjs'
export const when = tempo(scenes),
  SECONDS = when(END) + 2
// names of the ways in the devices
const WAYS = {
  section: {
    long: 'Long and joined',
    each: 'A bow for each',
    short: 'Short bows',
    throw: 'Thrown bows',
    tremble: 'Tremolo',
    pluck: 'Plucked',
  },
  solo: {
    long: 'Long bow',
    each: 'Long bow',
    short: 'Short strokes',
    throw: 'Thrown bow',
    tremble: 'Tremolo',
    pluck: 'Plucked',
  },
}
const lead = {
  v1: 0,
  sv: -0.006,
  v2: 0.006,
  va: 0.008,
  sa: 0,
  vc: 0.002,
  sc: -0.002,
  cb: -0.008,
  sb: -0.006,
}
export function perform(name, choicesOf) {
  const v = voices[name],
    solo = v.id !== 'string-section',
    kind = solo ? 'solo' : 'section',
    r = rng(name.charCodeAt(0) * 131 + name.charCodeAt(1)),
    notes = [],
    steps = [],
    K = {}
  const key = solo
    ? { dyn: 'swell', way: 'stroke', strokes: 'strokeRate' }
    : { dyn: 'swell', way: 'way', strokes: 'strokes' }
  for (const [k, x] of Object.entries(v.set)) steps.push([0, k, x])
  let off = 0
  const put = (k, t, x) => (K[k] ??= []).push([t, x])
  for (const s of [...v.segs].sort((a, b) => a.at - b.at)) {
    // No two voices swell as one: each comes to its top a little sooner or later than written, and breathes by itself.
    const heard = curve(s.dyn),
      soft = s.at < 32 || s.at >= 308 ? 1.45 : s.at >= 100 && s.at < 148 ? 1.35 : 1,
      ph = [r.u() * 6.3, r.u() * 6.3, r.u() * 6.3],
      slow = s.way === 'long' || s.way === 'tremble' ? 1 : 0.4
    const dyn = (x) => {
      const own = slow * (0.6 * Math.sin(x * 0.55 + ph[0]) + 0.4 * Math.sin(x * 1.31 + ph[1])),
        v = heard(clamp(x + 0.45 * own, s.dyn[0][0], s.dyn.at(-1)[0]))
      return clamp(
        (v < 0.6 ? v * (soft + ((1 - soft) * v) / 0.6) : v) *
          (1 + 0.13 * slow * Math.sin(x * 0.83 + ph[2])),
        0.02,
        1,
      )
    }
    const list = parse(s.text)
    let b = s.at,
      way = WAYS[kind][s.way]
    if (!choicesOf(v.id, key.way).includes(way)) way = WAYS[kind].short
    const total = list.reduce((a, x) => a + x.beats, 0),
      first = list.findIndex((x) => x.keys.length),
      t0 = when(s.at + list.slice(0, first).reduce((a, x) => a + x.beats, 0)) - 0.05
    steps.push([t0, key.way, way])
    if (!solo) steps.push([t0, 'fingers', s.fingers ?? 'Pressed'])
    if (solo) steps.push([t0, 'leftHand', s.way === 'each' ? 'Fresh bow' : 'Sings'])
    for (const k of ['attack', 'release', 'mute', 'slide'])
      steps.push([t0, k, s[k] ?? (k === 'slide' ? 0.2 : k === 'mute' ? 0 : 0.1)])
    if (s.strokes) steps.push([t0, key.strokes, s.strokes])
    const place = s.placeTo
        ? curve(s.placeTo)
        : (x) =>
            clamp(s.place + (s.place > 0.1 && s.place < 0.8 ? 0.22 * (dyn(x) - 0.5) : 0), 0, 1),
      vib = s.vibratoTo ? curve(s.vibratoTo) : (x) => clamp(s.vibrato * (0.3 + 1.0 * dyn(x)), 0, 1),
      press = (x) => clamp(s.press + 0.2 * (dyn(x) - 0.5), 0, 1)
    for (let x = s.at; x <= s.at + total; x += 0.25) {
      const t = Math.max(when(x) - 0.03, t0)
      put('place', t, place(x))
      put('vibrato', t, vib(x))
      put('press', t, press(x))
      if (!solo) put('swell', t, clamp(dyn(x) * 0.95, 0.03, 1))
    }
    list.forEach((n, i) => {
      const a = b,
        z = b + n.beats
      b = z
      if (!n.keys.length) return
      const next = list[i + 1],
        len = when(z) - when(a),
        long = s.way === 'long' || s.way === 'tremble',
        M = n.marks,
        quick = clamp(len / 0.35, 0.3, 1)
      off = 0.3 * off + (solo ? 0.0125 : 0.009) * clamp(r.g(), -2.2, 2.2) * (0.6 + 0.4 * quick)
      // the first of four is leant on and a little long, a high note a little stronger, the last of a line lighter
      const beat = a - scenes.findLast((c) => c.at <= a + 1e-6).at,
        on = Math.abs(beat - Math.round(beat)) < 0.01,
        strong = on ? (Math.round(beat) % (s.at >= 100 && s.at < 148 ? 3 : 4) === 0 ? 1 : 0.4) : 0
      const t = when(a) + lead[name] + off + (len < 0.2 ? (on ? 0 : 0.012 - 0.016 * (beat % 1)) : 0)
      const late =
        long && len > 0.9 ? 0.03 * Math.abs(r.g()) * (s.at < 32 || s.at >= 308 ? 2 : 1) : 0
      const same = next?.keys.length === 1 && n.keys.length === 1 && next.keys[0] === n.keys[0]
      let end = when(a + n.sounds)
      if (long)
        end += M.includes(',')
          ? -0.05 - 0.1 * Math.min(0.4, len)
          : next && next.keys.length && !same
            ? 0.05
            : same
              ? -0.03
              : -0.02
      else if (s.way === 'pluck') end += 0
      else end = when(a) + Math.min(len * 0.6, M.includes("'") ? 0.11 : 0.18)
      if (s.way === 'each') end = when(a + n.sounds) - 0.03
      const prev = list[i - 1]?.keys[0],
        leap = prev && n.keys[0] ? clamp((n.keys.at(-1) - prev) / 12, -0.6, 0.8) : 0
      const d = dyn(a),
        acc =
          0.06 * strong +
          0.05 * leap +
          (M.includes('>') ? 0.17 : 0) +
          0.045 * r.g() -
          (!on && len < 0.3 ? 0.05 + (Math.abs(beat % 0.5) < 0.01 ? 0 : 0.03) : 0) -
          (M.includes(',') && n.beats < 1 ? 0.06 : 0)
      n.keys.forEach((m, j) => {
        const o = {
          t: t + late + j * (s.way === 'pluck' && n.keys.length > 1 ? 0.018 : 0.002),
          end: Math.max(end, t + 0.05),
          m,
          gain: solo
            ? clamp(0.12 + 0.82 * d + 0.7 * acc, 0.05, 1)
            : clamp(
                0.66 + acc * 1.3 + (s.way === 'pluck' ? 0.35 * (d - 0.4) : 0),
                0.2,
                s.way === 'pluck' ? 0.9 : 1,
              ),
        }
        if (solo && s.way === 'long' && len > 0.3) {
          // one line of touch: the phrase, and in it each note leans and lets go a little
          const amp = 0.5 + 0.5 * r.u(),
            top = 0.3 + 0.35 * r.u(),
            t1 = o.t,
            L = len
          o.press = (tt) => {
            const u = clamp((tt - t1) / L, 0, 1),
              x = a + (z - a) * u
            const arch =
              u < top
                ? Math.sin((0.5 * Math.PI * u) / top)
                : Math.cos(((0.5 * Math.PI * (u - top)) / (1 - top)) * 0.8)
            return clamp(
              dyn(x) * (0.92 + 0.16 * amp * (arch - 0.6)) + 0.35 * acc * (1 - u) + 0.02,
              0.02,
              1,
            )
          }
        }
        notes.push(o)
      })
    })
    if (Math.abs(total - (s.len ?? total)) > 1e-6) throw Error('length')
    s.total = total
  }
  const knobs = Object.entries(K).map(([k, pts]) => {
    let i = 0
    pts.sort((a, b) => a[0] - b[0])
    return {
      key: k,
      f: (t) => {
        while (i < pts.length - 2 && t >= pts[i + 1][0]) i++
        const [a, x] = pts[i],
          [b, y] = pts[i + 1]
        return b - a > 1 ? (t < b ? x : y) : x + (y - x) * clamp((t - a) / (b - a || 1), 0, 1)
      },
    }
  })
  return { id: v.id, notes, knobs, steps }
}
