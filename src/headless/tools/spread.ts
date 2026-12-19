// In which order the sounds of a library are told of. The best comes first, but whoever chooses
// wants to see what there is to choose between, so what lies in one folder or is one of a
// series is set back by each of those that was told of before it.

import { type SearchHit } from '../../library/search'
import { type ToolLibrary } from './library'
import { foldersOf } from './named'
import { type Beside, type Rejected, seriesOf } from './rejected'
import { Takes, takesOf } from './takes'

/** What meets a request over this is the very thing. Under it is what only goes for that. */
export const VERY = 0.7

/** How much a sound is set back by each before it that lies in its folder, and by each of its series. */
const OF_ONE_FOLDER = 0.02
const OF_ONE_SERIES = 0.05
/** More than any score and all that a sound can be set back by. */
const OVER = 10
/**
 * What fits as well as another is by no more than this less what was asked for. So much two
 * sounds differ that are only named in another way, or filed with less doubt.
 */
const AS_WELL = 0.08
/** What sets a take back that has to wait: it comes after all else that fits as well. */
const WAITS = OVER / 2

/** How much a sound is set back by what was rejected beside it. That is no more than the best score, however much it was. */
export function setBack({ folder, series }: Beside): number {
  return Math.min(1, OF_ONE_FOLDER * folder + OF_ONE_SERIES * series)
}

/** Where a hit lies, and which sound it is a take of. */
export interface Lies {
  readonly folder: string
  readonly takes: string
}
/** The hits in their order, each with that. It is worked out once, since there can be thousands of them. */
export type Lying = ReadonlyMap<SearchHit, Lies>

export function lyingOf(library: ToolLibrary, hits: readonly SearchHit[]): Lying {
  const folderIn = foldersOf(library)
  return new Map(
    hits.map((hit) => {
      const folder = folderIn(hit.entry)
      return [hit, { folder, takes: takesOf(folder, hit.entry.name) }]
    }),
  )
}

/**
 * The best first, but not eight numbers of one series where others are as good:
 * whoever chooses wants to see what there is to choose between. What lies beside
 * something that was rejected comes later, as if that had been told before it.
 *
 * Nothing comes in that way that is less what was asked for than what it is told before. A loop
 * is no other choice where one stroke was wanted, nor is a sound in another key, or a short one
 * for a long one. Where nothing fits as well, the takes of one sound are told one after another.
 */
export function spread(lying: Lying, limit: number, rejected: Rejected): SearchHit[] {
  const told = new Map<string, number>()
  const left = new Set(
    [...lying].map(([hit, { folder, takes }]) => {
      const { entry, score, meets, away } = hit
      // What is only of the same kind comes after the thing itself, and what is away after all that is here.
      const kind = (away ? 0 : 2 * OVER) + (meets >= VERY ? OVER : 0)
      const rank = kind + score - setBack(rejected.beside(entry))
      const series = seriesOf(entry.name)
      return {
        ...{ hit, rank, takes },
        ...{ folder: `in ${folder}`, series: `as ${series}` },
      }
    }),
  )
  const before = (name: string): number => told.get(name) ?? 0
  const takes = new Takes()
  const chosen: SearchHit[] = []
  while (chosen.length < limit && left.size > 0) {
    let [first] = left
    for (const each of left) if (each.rank > first.rank) first = each
    const { rank: highest, hit: its } = first
    let best = first
    let most = -Infinity
    for (const each of left) {
      const { hit, rank, folder, series } = each
      // Whether it fits as well as the best of those that are left.
      if (rank < highest - AS_WELL || (its.met & ~hit.met) !== 0) continue
      const waits = takes.isFull(each.takes) ? WAITS : 0
      const now = rank - waits - OF_ONE_FOLDER * before(folder) - OF_ONE_SERIES * before(series)
      if (now > most) [best, most] = [each, now]
    }
    left.delete(best)
    takes.tell(best.takes)
    chosen.push(best.hit)
    for (const name of [best.folder, best.series]) told.set(name, before(name) + 1)
  }
  return chosen
}
