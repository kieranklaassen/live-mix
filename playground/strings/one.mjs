import fs from 'node:fs'
import { render, wav } from './player.mjs'
import { perform, SECONDS } from './perform.mjs'
const choices = (id, key) =>
  JSON.parse(fs.readFileSync(`w/${id}.json`)).params.find((p) => p.key === key).choices
const name = process.argv[2],
  dir = process.argv[3] ?? 'stems',
  p = perform(name, choices),
  out = await render(p.id, 'w', p, SECONDS)
fs.mkdirSync(dir, { recursive: true })
wav(`${dir}/${name}.wav`, out)
console.log(
  name,
  'done',
  SECONDS.toFixed(1),
  's, peak',
  out[0].reduce((m, x) => Math.max(m, Math.abs(x)), 0).toFixed(3),
  p.notes.length,
  'notes',
)
