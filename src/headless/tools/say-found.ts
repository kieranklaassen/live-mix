// What is said of a search beside the sounds that it found: how many more takes there are of
// one, what a field of the call left out, and what to ask next where nothing was found.
// What is said over them of what is not there is in ./say-missing.ts.

import { isRefusal } from '../../library/search-refused'
import { asTyped } from '../../library/spelled'
import { stem } from '../../library/words'
import { listed } from '../names'
import { counted, quoted } from '../say'
import { type Found } from './look'

export const ASK_FOLDERS = 'sound_folders tells what there is in the library.'

/** A list with what it is a list of. */
export const headed = (heading: string, lines: readonly string[]): string =>
  [heading, ...lines.map((line) => `- ${line}`)].join('\n')

/** How many more takes there are of the sound that a line tells of, which is the last one told. */
export const takesSaid = (more = 0): string =>
  more === 0 ? '' : `, ${counted(more, 'more take')} with a higher "limit"`

/** What a field of the call leaves out though it is what was asked for: how many by each. */
export function leftBySaid(left: readonly (readonly [field: string, more: number])[]): string[] {
  const said = left
    .filter(([, more]) => more > 0)
    .map(([field, more], i) => {
      const fits = i > 0 ? '' : ` more that ${more === 1 ? 'fits' : 'fit'}`
      return `"${field}" leaves out ${more}${fits}`
    })
  return said.length === 0 ? [] : [`${listed(said)}.`]
}

/** Words that nothing meets, wherever there was something to look at. */
export function unmetIn({ own, bank }: Found): readonly string[] {
  const [first, ...others] = [own, bank].filter((looked) => looked?.isAny)
  return first?.unused.filter((word) => others.every((each) => each?.unused.includes(word))) ?? []
}

/** Whether two words are one for whoever reads them: a "wood block" is a "woodblock", and a "snare roll" is a "roll". */
function isOneWord(one: string, other: string): boolean {
  const [these, those] = [one, other].map((each) => each.split(/[ -]/).map(stem))
  const isIn = (some: readonly string[], all: readonly string[]) =>
    some.every((each) => all.includes(each))
  return these.join('') === those.join('') || isIn(these, those) || isIn(those, these)
}

/**
 * Says which words of a request nothing meets, as they were typed there, but for those that were
 * `told` already. What was refused is left out all the same, but what is told of may have some in
 * it where no name says that it has none.
 */
export function unmet(found: Found, text = '', told: readonly string[] = []): string[] {
  const typed = asTyped(text)
  const isTold = (word: string): boolean =>
    told.some((each) => each === word || (!isRefusal(word) && isOneWord(typed(each), typed(word))))
  const words = [
    ...new Set(
      unmetIn(found)
        .filter((word) => !isTold(word))
        .map((word) => (isRefusal(word) ? word : typed(word))),
    ),
  ]
  const said = (start: string, those: readonly string[] = []): string[] =>
    those.length > 0 ? [`${start} ${listed(those.map(quoted))}.`] : []
  return [
    ...said(
      'Nothing has to do with',
      words.filter((word) => !isRefusal(word)),
    ),
    ...said('Nothing says that it has', words.filter(isRefusal)),
  ]
}

/** What to ask next, where nothing has anything to do with what was asked for. */
export const askNext = ({ own, bank }: Found): string =>
  [
    ...(own ? [ASK_FOLDERS] : []),
    ...(bank ? ['A "kind" alone lists what comes with Live Mix.'] : []),
  ].join(' ')
