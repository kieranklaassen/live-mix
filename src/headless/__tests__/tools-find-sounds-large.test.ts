// A library of thousands of sounds, of which many lie right in the folder that was named.
// To ask a library which folders it has is to look at each of them on its disk and to
// count what is in it. So however many sounds there are, that is asked as often as where
// there are few.

import { describe, expect, it, vi } from 'vitest'
import { type JsonObject } from '../../core/json'
import { findSoundsTool } from '../tools/find-sounds'
import { soundFoldersTool } from '../tools/sound-folders'
import { callTool, type HeadlessTool } from '../tools/tool'
import { type Filed, hostOf, libraryOf, listed } from './tools-support'

vi.setConfig({ testTimeout: 60_000 })

/** So many kicks right in the folder that was named, a series for each letter. */
const kicks = (count: number): Filed[] =>
  Array.from({ length: count }, (_, i) =>
    listed(`Kick ${'ABCDEFGH'[i % 8]} ${1 + Math.floor(i / 8)}.wav`, { number: i, seconds: 0.4 }),
  )

/** How often a call asks a library with so many sounds which folders it has. */
async function asksWith(count: number, tool: HeadlessTool, args: JsonObject): Promise<number> {
  let asks = 0
  const its = libraryOf({ '/sounds': kicks(count) })
  const folders = () => {
    asks += 1
    return its.folders()
  }
  const answer = await callTool(tool, args, hostOf({ library: { ...its, folders } }))
  if (answer.failed) throw new Error(answer.text)
  return asks
}

describe('a library with many sounds right in the folder that was named', () => {
  it.each<[string, HeadlessTool, JsonObject]>([
    ['a search', findSoundsTool, { text: 'kick', from: 'library', limit: 5 }],
    ['a search in a folder', findSoundsTool, { text: 'kick', in: 'sounds', limit: 5 }],
    ['a search with a field', findSoundsTool, { text: 'kick', seconds: [2, 3], limit: 5 }],
  ])('is asked for its folders no more often than one with few: %s', async (_, tool, args) => {
    const few = await asksWith(16, tool, args)
    expect(few).toBeGreaterThan(0)
    expect(await asksWith(160, tool, args)).toBe(few)
  })

  it('is asked no more often where a folder is named that is not there', async () => {
    const asks = async (count: number): Promise<number> => {
      let times = 0
      const its = libraryOf({ '/sounds': kicks(count) })
      const folders = () => {
        times += 1
        return its.folders()
      }
      const host = hostOf({ library: { ...its, folders } })
      const answer = await callTool(soundFoldersTool, { in: 'soundz' }, host)
      expect(answer.text).toContain('Was "sounds" meant?')
      return times
    }
    expect(await asks(160)).toBe(await asks(16))
  })
})
