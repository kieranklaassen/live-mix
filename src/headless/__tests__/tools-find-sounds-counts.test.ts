// The numbers in an answer: how many more takes of a sound there are, and how many more a
// field of the call left out. Whoever reads one asks again as the answer says, and then has to
// get just so many. So each number here is held against the list that the other call brings.

import { describe, expect, it, vi } from 'vitest'
import { type JsonObject } from '../../core/json'
import { findSoundsTool } from '../tools/find-sounds'
import { callTool } from '../tools/tool'
import { type Filed, hostOf, libraryOf, listed } from './tools-support'

vi.setConfig({ testTimeout: 60_000 })

type Asking = (args: JsonObject) => Promise<{ text: string; own: string[] }>

/** A library with these files, to be asked more than once. */
function asking(files: readonly Filed[]): Asking {
  const host = hostOf({ library: libraryOf({ '/sounds': files }) })
  return async (args) => {
    const answer = await callTool(findSoundsTool, { from: 'library', ...args }, host)
    if (answer.failed) throw new Error(answer.text)
    const { library: own } = answer.data as unknown as { library: { name: string }[] }
    return { text: answer.text, own: own.map(({ name }) => name) }
  }
}
const numbered = (paths: readonly string[], seconds: number, from = 1): Filed[] =>
  paths.map((path, i) => listed(`${path}.wav`, { number: from + i, seconds }))
/** Names with a number at their end, from 01 on. */
const series = (path: string, count: number): string[] =>
  Array.from({ length: count }, (_, i) => `${path} ${String(i + 1).padStart(2, '0')}`)
const isOf = (sound: string) => (name: string) => name.startsWith(sound)
/** The line of the last take of a sound that is told, which says how many more there are. */
const lineOf = (text: string, sound: string): string =>
  text
    .split('\n')
    .filter((line) => line.includes(`"${sound}`))
    .at(-1) ?? ''

describe('how many more takes there are', () => {
  // Ten sounds of a kick, each with twenty-five takes, and each in a folder of its own.
  const SOUNDS = [
    ...['Alder', 'Birch', 'Cedar', 'Dogwood', 'Elm', 'Fir', 'Hazel', 'Ivy', 'Juniper', 'Larch'],
  ]
  const ask = asking(
    numbered(
      SOUNDS.flatMap((name) => series(`Kicks/${name}/Kick ${name}`, 25)),
      0.4,
    ),
  )

  it('is how many a higher limit brings, and how many its folder does', async () => {
    const { text, own } = await ask({ text: 'kick', limit: 5 })
    const sound = own[0].replace(/ \d+$/, '')
    const before = own.filter(isOf(sound)).length
    const said =
      /, (\d+) more takes? with a higher "limit", and (\d+) with this folder as "in" too$/.exec(
        lineOf(text, sound),
      )
    expect(said).not.toBeNull()
    const [higher, inFolder] = (said ?? []).slice(1).map(Number)
    const forty = await ask({ text: 'kick', limit: 40 })
    expect(forty.own.filter(isOf(sound)).length - before).toBe(higher)
    const folder = sound.replace('Kick ', '')
    const there = await ask({ text: 'kick', limit: 40, in: folder })
    expect(there.own.filter(isOf(sound)).length - before).toBe(inFolder)
    // All of them lie there, and forty of two hundred and fifty are few of each.
    expect(inFolder).toBe(25 - before)
    expect(higher).toBeLessThan(inFolder)
  })

  it('is said without a higher limit where there is none, and without the folder in that', async () => {
    const forty = await ask({ text: 'kick', limit: 40 })
    const sound = forty.own[0].replace(/ \d+$/, '')
    const before = forty.own.filter(isOf(sound)).length
    expect(lineOf(forty.text, sound)).toMatch(
      new RegExp(`, ${25 - before} more takes with this folder as "in"$`),
    )
    const there = await ask({ text: 'kick', limit: 5, in: 'Alder' })
    expect(there.text).toMatch(/, 20 more takes with a higher "limit"$/m)
    expect(there.text).not.toContain('as "in"')
  })
})

describe('how many more a field leaves out', () => {
  it('is how many come without it, also those that only go for what was asked', async () => {
    const ask = asking([
      ...numbered(['FX/Metal Scrape Alder', 'FX/Copper Metal Birch'], 1),
      ...numbered(
        ['FX/Metal Scrape Cedar', 'FX/Copper Metal Dogwood', 'FX/Slow Scrape Elm'],
        30,
        3,
      ),
    ])
    const asked = { text: 'metal scraping' }
    const { text, own } = await ask({ ...asked, seconds: [0.5, 2] })
    const { own: all } = await ask(asked)
    const more = all.filter((name) => !own.includes(name)).length
    expect(more).toBe(3)
    expect(text).toContain(`"seconds" leaves out ${more} more that fit.`)
  })

  it('is the least there are where the other list ends at its limit', async () => {
    const ask = asking([
      ...numbered(series('Stabs/Chord Stab Alder', 2), 0.5),
      ...numbered(
        ['Birch', 'Cedar', 'Dogwood', 'Elm', 'Fir', 'Hazel'].map(
          (name) => `Stabs/Chord Stab ${name}`,
        ),
        3,
        3,
      ),
    ])
    const asked = { text: 'chord stab', limit: 4 }
    const { text, own } = await ask({ ...asked, seconds: [0.4, 0.6] })
    const { own: all } = await ask(asked)
    expect(own).toHaveLength(2)
    expect(all).toHaveLength(4)
    const more = all.filter((name) => !own.includes(name)).length
    expect(text).toContain(`"seconds" leaves out at least ${more} more that fit.`)
  })
})
