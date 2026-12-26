// The nine stems into one room and one level. node mix.mjs stems out.wav
import { readWav, wav, device, R } from './player.mjs'
const [, , dir, out] = process.argv
const L = { v1: [0, 0], v2: [0, 0], va: [0, 0], vc: [0, 0], cb: [0, 0], sv: [-3, -0.22], sa: [-3, 0.1], sc: [-3, 0.2], sb: [-3, 0.35] }
const db = (x) => 10 ** (x / 20); let m
for (const [k, [g, pan]] of Object.entries(L)) { const p = readWav(`${dir}/${k}.wav`); m ??= [new Float32Array(p[0].length), new Float32Array(p[0].length)]; const l = db(g) * Math.cos((1 + pan) * Math.PI / 4) * 1.414, r = db(g) * Math.sin((1 + pan) * Math.PI / 4) * 1.414; for (let i = 0; i < m[0].length; i++) { m[0][i] += p[0][i] * l; m[1][i] += p[1][i] * r } }
let top = 0; for (const c of m) for (const x of c) top = Math.max(top, Math.abs(x)); wav(out, m, 0.89 / top); console.log('gain', (20 * Math.log10(0.89 / top)).toFixed(1))
