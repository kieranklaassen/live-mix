import { readFileSync, writeFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'

import { format, resolveConfig } from 'prettier'
import { expect, it } from 'vitest'

import { KEY_TUNING_GROUPS, KEY_TUNING_LABELS } from '../tuning'
import { KEY_TUNING_NOTES } from '../tuning-notes'

// The tables of docs/tuning.md are written from what the code says of each tuning:
//   UPDATE_DOCS=1 npx vitest run src/core/music/__tests__/tuning-page.test.ts
const PAGE = fileURLToPath(new URL('../../../../docs/tuning.md', import.meta.url))
const START = '<!-- tunings: start -->'
const END = '<!-- tunings: end -->'

const TABLES = KEY_TUNING_GROUPS.map(({ label, tunings }) =>
  [
    `### ${label}`,
    '',
    '| Name | Id | What it is, and what it suits | Its twelve keys |',
    '| --- | --- | --- | --- |',
    ...tunings.map((id) => {
      const { about, keys } = KEY_TUNING_NOTES[id]
      return `| ${KEY_TUNING_LABELS[id]} | \`${id}\` | ${about} | ${keys.join(', ')} |`
    }),
  ].join('\n'),
).join('\n\n')

it('docs/tuning.md has every tuning as the code tells it', async () => {
  const text = readFileSync(PAGE, 'utf8')
  const [from, to] = [text.indexOf(START), text.indexOf(END)]
  expect(from).toBeGreaterThan(0)
  expect(to).toBeGreaterThan(from)
  const page = `${text.slice(0, from)}${START}\n\n${TABLES}\n\n${text.slice(to)}`
  const wanted = await format(page, { ...(await resolveConfig(PAGE)), parser: 'markdown' })
  if (process.env.UPDATE_DOCS && wanted !== text) writeFileSync(PAGE, wanted)
  else expect(text, 'run with UPDATE_DOCS=1').toBe(wanted)
})
