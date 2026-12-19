// What is said of a recording that has something else in it than single notes:
// drums, several notes at once, or both. That goes first, whatever else is wrong
// with its strokes. What was found in each is plain data here.

import { describe, expect, it } from 'vitest'

import { madeSound, type Making } from '../../library/__tests__/made-sounds'
import { type FoundStroke, type FoundStrokes } from '../../library/instruments/strokes'
import { besideSaid, noisesSaid, noneSaid } from '../tools/instrument-none'

const RATE = 44100
const SECONDS = 8

const asked = (path: string, heard: Making['heard'] = {}) => {
  const sound = madeSound(path, { seconds: SECONDS, heard })
  return { asked: sound.name, name: 'attic', sound }
}

/** A stroke that is kept, on its key. */
const keptOn = (key: number, atSec: number, rung = false): FoundStroke => ({
  atSec,
  kept: {
    ...{ key, rung, isSure: true, isBare: false },
    rest: { before: rung ? -12 : -40, beside: -90, all: rung ? -12 : -40 },
    stroke: {
      ...{ silent: false, from: atSec * RATE, to: (atSec + 1) * RATE },
      ...{ db: -20, soonDb: -20, loudestDb: -14, note: { value: key, sure: 0.9 } },
      ...{ bends: 0, ringsSec: 1 },
    },
  },
})

const left = (why: NonNullable<FoundStroke['left']>, ...atSec: number[]): FoundStroke[] =>
  atSec.map((sec) => ({ atSec: sec, left: why }))

const found = (over: Partial<FoundStrokes>): FoundStrokes => ({
  ...{ plays: 'line', sure: 0.9, strokes: [], struck: [], drums: [], ...over },
})

const HATS = [
  { drum: 'hat', times: 16 },
  { drum: 'kick', times: 6 },
  { drum: 'snare', times: 4 },
]
const KICK = { drum: 'kick', fromSec: 1.28, toSec: 1.6 } as const
const SNARE = { drum: 'snare', fromSec: 2.1, toSec: 2.4 } as const
const HAT = { drum: 'hat', fromSec: 0.32, toSec: 0.41 } as const
const A_BEAT = { family: { value: 'beat', sure: 0.8 } } as const

/** Where the strokes of a minute of drums are, in seconds. */
const MANY = Array.from({ length: 60 }, (_, i) => 3 + i)

const CALLED = 'Loops/Attic Beat 92bpm.wav'
const UNCALLED = 'Evening/third take.wav'

describe('a loop of drums', () => {
  const kit = (name: string): string =>
    JSON.stringify({
      name: 'attic',
      drums: {
        kick: { sound: name, from: 1.28, to: 1.6 },
        snare: { sound: name, from: 2.1, to: 2.4 },
        hat: { sound: name, from: 0.32, to: 0.41 },
      },
    })
  /** Where the tones of its drums are read as chords, and hardly so. */
  const its = found({
    ...{ plays: 'chords', sure: 0.1, struck: HATS, drums: [KICK, SNARE, HAT] },
    strokes: [...left('short', 0, 0.3, 0.6), ...left('unsure', 1, 2), ...left('beside', 3)],
  })

  it('is told as that, by what is heard in it and what the library has for it, with a kit of it', () => {
    expect(noneSaid(asked(CALLED, A_BEAT), its)).toBe(
      `"Attic Beat 92bpm" is a drum loop, and "of" makes an instrument of notes. Hats, kicks and snares are heard in it, and the library has it as a beat at 92 beats a minute by its name. A kit of what is struck by itself in it is ${kit('Attic Beat 92bpm')}`,
    )
  })

  it('is told as that by its sound and by its name, each for what it says', () => {
    expect(noneSaid(asked('Evening/Attic Take 92bpm.wav', A_BEAT), its)).toContain(
      ' the library has it as a beat by its sound and at 92 beats a minute by its name. ',
    )
  })

  it('is told as that by its sound alone, where its name says nothing', () => {
    expect(noneSaid(asked(UNCALLED, A_BEAT), its)).toBe(
      `"third take" is a drum loop, and "of" makes an instrument of notes. Hats, kicks and snares are heard in it, and the library has it as a beat by its sound. A kit of what is struck by itself in it is ${kit('third take')}`,
    )
  })

  it('is one as well where a drum of it rings on for so long that it is kept as a note', () => {
    const rings = { ...its, plays: 'line', sure: 0.4, strokes: [keptOn(36, 0), keptOn(36, 2)] }
    expect(noneSaid(asked(UNCALLED, A_BEAT), found({ ...rings, plays: 'line' }))).toMatch(
      /^"third take" is a drum loop/,
    )
  })

  it('is one as well where hardly any of its strokes is kept, on whatever keys, as in a minute of it', () => {
    const strokes = [keptOn(36, 0), keptOn(43, 2), ...left('short', ...MANY)]
    const minute = found({ ...its, plays: 'line', sure: 0.4, strokes })
    expect(noneSaid(asked(UNCALLED, A_BEAT), minute)).toMatch(/^"third take" is a drum loop/)
    expect(noneSaid(asked(CALLED, A_BEAT), { ...minute, sure: 0.9 })).toMatch(
      /^"Attic Beat 92bpm" is a drum loop/,
    )
    // With notes that are sure it is told as both, and what is kept is no instrument either.
    expect(noneSaid(asked(UNCALLED, A_BEAT), { ...minute, sure: 0.9 })).toMatch(
      /^drums and notes sound at once in "third take": hats, kicks and snares are heard over its notes/,
    )
  })

  it('that no kit can be made of is told so, with what tells a drum by its times', () => {
    const told = (over: Partial<FoundStrokes>): string | undefined =>
      noneSaid(asked(CALLED, A_BEAT), { ...its, drums: [], ...over })
        ?.split('. ')
        .slice(-3)
        .join('. ')
    const times =
      'A drum of it is told by its times: {"drums":{"kick":{"sound":"Attic Beat 92bpm","from":0.5,"to":0.9}}}'
    expect(told({})).toBe(
      `Kicks and snares are heard in it, and the library has it as a beat at 92 beats a minute by its name. None of them is struck by itself, so no kit comes of it as it is. ${times}`,
    )
    expect(told({ struck: [] })).toBe(
      `The library has it as a beat at 92 beats a minute by its name. No stroke of a drum can be told from the others in it, so no kit comes of it as it is. ${times}`,
    )
  })
})

describe('the drums of a loop', () => {
  const told = (struck: FoundStrokes['struck'], ...drums: FoundStrokes['drums']): string =>
    noneSaid(asked(CALLED), found({ plays: 'strokes', struck, drums }))
      ?.split(' of notes. ')
      .at(-1) ?? ''

  it('are told without a number, the commonest first', () => {
    expect(told(HATS, KICK, SNARE, HAT)).toMatch(/^Hats, kicks and snares are heard in it/)
    expect(told([...HATS].reverse(), KICK, SNARE, HAT)).toMatch(/^Snares, kicks and hats are /)
  })

  it('are only told where a stroke of the loop is one by itself, but for its kicks and snares', () => {
    const struck = [...HATS, { drum: 'open hat', times: 2 }, { drum: 'cymbal', times: 1 }]
    expect(told(struck, KICK, SNARE)).toMatch(/^Kicks and snares are heard in it/)
    const open = { drum: 'open hat', fromSec: 3, toSec: 3.3 } as const
    expect(told(struck, KICK, SNARE, HAT, open)).toMatch(
      /^Hats, kicks, snares and open hats are heard in it/,
    )
    // A hat that every other drum is struck with is told as what there is of it.
    expect(told([{ drum: 'hat', times: 16 }])).toMatch(/^Drums are heard in it/)
  })

  it('that the kit has none of are told beside it: a kick, a snare, a hat or a tom', () => {
    expect(told(HATS, KICK, HAT)).toMatch(
      / A kit of what is struck by itself in it has no snare, since no stroke of it is surely one by itself: \{.*\}$/,
    )
    expect(told(HATS, SNARE)).toContain(' has no kick and no hat, since no stroke of it is ')
    const struck = [...HATS, { drum: 'tom', times: 2 }]
    expect(told(struck, KICK, SNARE, HAT)).toContain(' has no tom, since no stroke of it is ')
    const open = { drum: 'open hat', fromSec: 3, toSec: 3.3 } as const
    expect(told(HATS, KICK, SNARE, open)).toContain(' in it is {"name":"attic","drums":{"kick":')
    // One that is not heard in it either is not missed.
    expect(told(HATS.slice(1), KICK, SNARE)).toContain(' in it is {"name":"attic","drums":{"kick":')
  })
})

describe('what is taken for a beat by its sound', () => {
  it('and has notes and no drums is told what is wrong with each of its notes, as a line of a bass', () => {
    const line = found({ sure: 0.4, strokes: left('short', 0, 0.2, 0.4) })
    expect(noneSaid(asked(UNCALLED, A_BEAT), line)).toMatch(/^no note of "third take" is struck/)
  })

  it('and has drums over notes that are sure is told as both, and as no loop of drums', () => {
    const line = found({ sure: 0.6, struck: HATS, strokes: left('short', 0, 0.2, 0.4) })
    expect(noneSaid(asked(UNCALLED, A_BEAT), line)).toMatch(
      /^drums and notes sound at once in "third take": kicks and snares are heard over its notes/,
    )
  })

  it('and has more than one key that is kept makes an instrument', () => {
    const line = found({ sure: 0.4, struck: HATS, strokes: [keptOn(36, 0), keptOn(43, 2)] })
    expect(noneSaid(asked(CALLED, A_BEAT), line)).toBeUndefined()
  })

  it('and has a few keys that are kept out of many strokes makes an instrument where no drums are in it', () => {
    const kept = [keptOn(36, 0), keptOn(43, 2)]
    const line = found({ sure: 0.4, strokes: [...kept, ...left('short', ...MANY)] })
    expect(noneSaid(asked(UNCALLED, A_BEAT), line)).toBeUndefined()
    // So does a rehearsal, whose notes are on more keys than the drums of it have tones.
    const keys = [36, 38, 40, 43].map((key, i) => keptOn(key, i))
    const over = found({ struck: HATS, strokes: [...keys, ...left('short', ...MANY, ...MANY)] })
    expect(noneSaid(asked(UNCALLED, A_BEAT), over)).toBeUndefined()
  })
})

describe('a recording of several notes at once', () => {
  const several = (name: string): string =>
    `several notes sound at once in "${name}". A recording of single notes, each with some time to ring, gives an instrument`

  it('is told so, whatever else is wrong with its strokes', () => {
    const chord = found({
      ...{ plays: 'chords', sure: 0.9 },
      strokes: [...left('short', 0), ...left('unsure', 7.7)],
    })
    expect(noneSaid(asked(UNCALLED), chord)).toBe(several('third take'))
    // Its lowest note can be read by itself, with the others still sounding in it.
    const low = { ...chord, strokes: [...left('short', 0), keptOn(43, 0.3, true)] }
    expect(noneSaid(asked(UNCALLED), low)).toBe(several('third take'))
    const read = found({ strokes: [...left('several', 0, 2), ...left('short', 4)] })
    expect(noneSaid(asked(UNCALLED), read)).toBe(several('third take'))
  })

  it('is not told so where a tune is only read as chords for how its notes ring on', () => {
    const tune = { plays: 'chords', sure: 0.2 } as const
    const short = found({ ...tune, strokes: left('short', 0, 0.2, 0.4) })
    expect(noneSaid(asked(UNCALLED), short)).toBe(
      'no note of "third take" is struck by itself for long enough. 3 of the 3 strokes of "third take" are left out: 3 are over too soon (at 0, 0.2, 0.4 s). A recording of single notes, each with some time to ring, gives an instrument',
    )
  })

  it('that has some by themselves makes an instrument of those, and is told so beside it', () => {
    const { sound, ...its } = asked(UNCALLED)
    const some = found({
      ...{ plays: 'chords', sure: 0.7 },
      strokes: [keptOn(60, 0), ...left('several', 1, 2), keptOn(64, 3)],
    })
    expect(noneSaid({ ...its, sound }, some)).toBeUndefined()
    expect(besideSaid(sound, some)).toBe(
      'Several notes sound at once in "third take" for the most part.',
    )
    const one = found({ strokes: [keptOn(60, 0), ...left('several', 1), keptOn(64, 3)] })
    expect(besideSaid(sound, one)).toBeUndefined()
  })
})

describe('drums over notes', () => {
  const song = found({ sure: 0.6, struck: HATS, strokes: left('short', 0, 0.3, 0.6) })

  it('are told as what they are, with a kit of those that are struck by themselves', () => {
    expect(noneSaid(asked(UNCALLED), { ...song, drums: [KICK, SNARE, HAT] })).toBe(
      'drums and notes sound at once in "third take": hats, kicks and snares are heard over its notes. A recording of single notes, each with some time to ring, gives an instrument. A kit of what is struck by itself in it is {"name":"attic","drums":{"kick":{"sound":"third take","from":1.28,"to":1.6},"snare":{"sound":"third take","from":2.1,"to":2.4},"hat":{"sound":"third take","from":0.32,"to":0.41}}}',
    )
    expect(noneSaid(asked(UNCALLED), { ...song, drums: [HAT] })).toMatch(
      / A kit of what is struck by itself in it has no kick and no snare, since no stroke of it is surely one by itself: \{"name":"attic","drums":\{"hat":\{"sound":"third take","from":0.32,"to":0.41\}\}\}$/,
    )
  })

  it('are told to make no kit where each has a note or another drum in it', () => {
    expect(noneSaid(asked(UNCALLED), song)).toBe(
      'drums and notes sound at once in "third take": kicks and snares are heard over its notes. A recording of single notes, each with some time to ring, gives an instrument. Each of its drums is struck with another one or over a note, so no kit comes of it as it is',
    )
  })

  it('are told beside an instrument of the notes that are by themselves', () => {
    const { sound } = asked(UNCALLED)
    const some = { ...song, strokes: [keptOn(60, 0), keptOn(64, 3)] }
    expect(noneSaid(asked(UNCALLED), some)).toBeUndefined()
    expect(besideSaid(sound, some)).toBe(
      'Drums are heard over the notes of "third take" (kicks and snares), and a key has those that are struck while its note sounds.',
    )
    const hats = { ...some, struck: [{ drum: 'hat', times: 16 }] }
    expect(besideSaid(sound, hats)).toMatch(/^Drums are heard over the notes of "third take", and /)
    expect(noneSaid(asked(UNCALLED), { ...hats, strokes: song.strokes })).toMatch(
      /^drums and notes sound at once in "third take"\. A recording of single notes, /,
    )
    // One stroke of a string can be heard as a drum, and that is no reason to say so.
    const plucked = { ...some, struck: [{ drum: 'kick', times: 2 }] }
    expect(besideSaid(sound, plucked)).toBeUndefined()
  })
})

describe('a beat that notes are heard in, and no drums over them', () => {
  const line = found({ strokes: [keptOn(36, 0), keptOn(43, 2)] })

  it('is told as what the library has it for, beside the instrument of its notes', () => {
    expect(noneSaid(asked(UNCALLED, A_BEAT), line)).toBeUndefined()
    expect(besideSaid(asked(UNCALLED, A_BEAT).sound, line)).toBe(
      'The library has "third take" as a beat by its sound: where drums are struck over its notes, its keys have those as well.',
    )
    expect(besideSaid(asked(CALLED).sound, line)).toContain(' as a beat by its name: ')
  })

  it('is not told so where the library has something else for it, or the drums are told already', () => {
    expect(besideSaid(asked(UNCALLED).sound, line)).toBeUndefined()
    const over = { ...line, struck: HATS }
    expect(besideSaid(asked(UNCALLED, A_BEAT).sound, over)).toMatch(/^Drums are heard over the /)
  })
})

describe('what is taken for a noise', () => {
  const noise = (atSec: number, key: number, sign: object): FoundStroke => ({
    ...{ atSec, left: 'noise' },
    stray: {
      ...{ key, from: atSec * RATE, to: (atSec + 0.8) * RATE },
      sign: sign as NonNullable<FoundStroke['stray']>['sign'],
    },
  })
  const FAR = { under: 29, softer: 17.6 }

  it('is told with its second, with what tells it and with the call that takes it in all the same', () => {
    const its = asked(UNCALLED)
    const told = noisesSaid(its, found({ strokes: [keptOn(67, 0), noise(5.2, 38, FAR)] }), RATE)
    expect(told).toEqual([
      'What is heard at 5.2 s of "third take" is taken for a noise and left out, since it lies 29 half steps under all others and is 18 dB softer: {"from":"attic","change":{"notes":{"D2":{"sound":"third take","from":5.2,"to":6}}}} takes it in all the same.',
    ])
    const rumble = found({ strokes: [noise(5.2, 38, { share: 0.12 })] })
    expect(noisesSaid(its, rumble, RATE)[0]).toContain('since no more than 12 % of it is a note:')
    expect(noisesSaid(its, found({}), RATE)).toEqual([])
  })

  it('is told by its second alone past the first two', () => {
    const told = (count: number): string[] =>
      noisesSaid(
        asked(UNCALLED),
        found({ strokes: [1, 2, 3, 4].slice(0, count).map((at) => noise(at, 38, FAR)) }),
        RATE,
      )
    expect(told(2)).toHaveLength(2)
    expect(told(3).at(-1)).toBe('So is what is heard at 3 s.')
    expect(told(4).at(-1)).toBe('So are those that are heard at 3 and 4 s.')
  })
})
