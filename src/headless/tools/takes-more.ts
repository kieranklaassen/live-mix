// How to get at more takes of a sound than an answer tells of. A number is said only where it
// was counted in the very list that the other call brings: the same call with the highest
// limit, and that one in the folder that the line names. A folder of hundreds has more takes
// than any call tells of, and then no more is promised than what comes.

import { type SearchHit } from '../../library/search'
import { LIMITS } from './find-limits'
import { type ToolLibrary } from './library'
import { compared, placesOf } from './named'
import { placeSaid } from './say-entry'
import { type Lying } from './spread'

/** How many more takes of a sound another call brings. */
export interface More {
  /** With a higher limit. */
  readonly higher: number
  /** With that and the folder it lies in, where those are more. */
  readonly inFolder: number
}

/** What is told of some of the hits, no more than so many. */
type Tell = (its: Lying, most: number) => readonly SearchHit[]

/** What of the hits lies in the folder that is said with one of them, or in one below that. */
function besideOf(library: ToolLibrary, lying: Lying, hit: SearchHit): Lying {
  const said = compared(placeSaid(lying.get(hit)?.folder ?? '').split('/'))
  const [place] = placesOf(library, hit.entry)
  const isTop = place !== undefined && !place.path.includes('/')
  // Thousands of sounds lie in a few hundred folders.
  const known = new Map<string, boolean>()
  const isIn = (folder: string): boolean => {
    let is = known.get(folder)
    if (is === undefined) {
      is = `${compared(folder.split('/'))}/`.includes(`${said}/`)
      known.set(folder, is)
    }
    return is
  }
  const isBeside = ({ entry }: SearchHit, folder: string): boolean =>
    isTop ? placesOf(library, entry).some((each) => each.folder === place.folder) : isIn(folder)
  return new Map([...lying].filter(([each, { folder }]) => isBeside(each, folder)))
}

/** Counts the takes that other calls bring of what is told of, by the id of the last that is told of each. */
export function moreTakes(
  library: ToolLibrary,
  lying: Lying,
  told: readonly SearchHit[],
  { tell, limit, isWithin }: { tell: Tell; limit: number; isWithin: boolean },
): ReadonlyMap<string, More> {
  const isTold = new Set(told)
  const takesOf = (hit: SearchHit): string | undefined => lying.get(hit)?.takes
  const last = new Map(told.map((hit) => [takesOf(hit), hit]))
  const all = new Map<string, number>()
  for (const [hit, { takes }] of lying) {
    if (last.has(takes) && !isTold.has(hit)) all.set(takes, (all.get(takes) ?? 0) + 1)
  }
  if (all.size === 0) return new Map()
  const countIn = (hits: readonly SearchHit[], takes: string): number =>
    hits.filter((hit) => !isTold.has(hit) && takesOf(hit) === takes).length
  const most = limit < LIMITS.most ? tell(lying, LIMITS.most) : told
  return new Map(
    [...last].flatMap(([takes, hit]): [string, More][] => {
      const many = takes === undefined ? 0 : (all.get(takes) ?? 0)
      if (takes === undefined || many === 0) return []
      const higher = countIn(most, takes)
      const isAll = higher === many || isWithin
      const there = isAll ? [] : tell(besideOf(library, lying, hit), LIMITS.most)
      return [[hit.entry.id, { higher, inFolder: Math.max(higher, countIn(there, takes)) }]]
    }),
  )
}
