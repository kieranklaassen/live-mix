// Sixty requests as a maker types them, asked of a library that was made up for it. For
// each it is held how many of the first five are what was asked for. A change that helps
// one request and spoils another is seen here, and so is one that only moves things about.

import { describe, expect, it, vi } from 'vitest'
import { findSoundsTool } from '../tools/find-sounds'
import { callTool } from '../tools/tool'
import { ASKED, bedOf, markOf } from './bed-support'
import { hostOf, libraryOf } from './tools-support'

vi.setConfig({ testTimeout: 60_000 })

const FIRST = 5
const { disk, truthOf } = bedOf()
const library = libraryOf(disk)
const host = hostOf({ library })

/** What the first five are of what was asked for, the best first. */
async function marksOf(text: string): Promise<readonly ('yes' | 'half' | 'no')[]> {
  const asked = ASKED.find((one) => one.text === text)
  const answer = await callTool(findSoundsTool, { text, from: 'library', limit: FIRST }, host)
  const { library: hits } = answer.data as unknown as { library: readonly { id: string }[] }
  return hits.map(({ id }) => (asked ? markOf(asked, truthOf(library.get(id))) : 'no'))
}

/**
 * How many of the first five are right at least, for each request in its order. Of the takes of
 * one sound two stand among the first five at most, so where a pack has nothing else that was
 * asked for, two is all that there can be.
 */
const LEAST: readonly number[] = [
  // Single drums.
  ...[5, 4, 4, 5, 5, 5, 5, 5, 5, 5, 4, 3],
  // Loops.
  ...[5, 4, 5, 5, 2, 5, 2, 3, 2, 2, 4, 2],
  // What is played.
  ...[2, 5, 4, 1, 3, 2, 2, 3, 4, 2, 2, 0, 3, 0],
  // What is made with a synth.
  ...[4, 4, 2, 2, 5, 2, 4, 4],
  // Voices.
  ...[2, 1, 4, 4, 1],
  // Places, doings and effects.
  ...[3, 5, 4, 2, 4, 5, 3, 5, 5],
]

describe('sixty requests to a library that was made up for them', () => {
  it('knows what each of its entries is', async () => {
    const all = (await library.search({ limit: Infinity })).hits.map(({ entry }) => entry)
    expect(all.length).toBeGreaterThan(600)
    expect(all.filter((entry) => truthOf(entry) === '').map(({ name }) => name)).toEqual([])
    expect(LEAST).toHaveLength(ASKED.length)
  })

  it('has what was asked for among the first five of each, as often as is written here', async () => {
    const less: string[] = []
    const all = { yes: 0, first: 0, any: 0 }
    for (const [i, { text }] of ASKED.entries()) {
      const marks = await marksOf(text)
      const right = marks.filter((mark) => mark === 'yes').length
      if (right < LEAST[i]) less.push(`${text}: ${right} of ${LEAST[i]}`)
      all.yes += right
      if (marks.at(0) === 'yes') all.first += 1
      if (right > 0) all.any += 1
    }
    expect(less).toEqual([])
    expect(all.yes).toBeGreaterThanOrEqual(204)
    expect(all.first).toBeGreaterThanOrEqual(58)
    expect(all.any).toBeGreaterThanOrEqual(58)
  })
})
