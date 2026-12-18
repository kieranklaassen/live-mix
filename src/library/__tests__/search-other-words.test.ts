// Searches in other words than those of the names, and for a thing with what is said of it.
// What is called by the word itself comes before what says the same, and that before what is
// only near. A thing comes before what only has the word beside it.

import { describe, expect, it } from 'vitest'
import { searchLibrary, type SearchHit, type SoundQuery } from '../search'
import { type LibraryEntry } from '../types'
import { findInstruments, madeSound, type Making } from './made-sounds'

type Made = readonly [path: string, making?: Making]

function shelfOf(made: readonly Made[]) {
  const sounds = made.map(([path, making], number) => madeSound(path, { number, ...making }))
  const instruments = findInstruments(sounds)
  const all = new Map<string, LibraryEntry>([...sounds, ...instruments].map((one) => [one.id, one]))
  return { sounds: () => sounds, instruments: () => instruments, get: (id: string) => all.get(id) }
}

const hitsOf = (query: SoundQuery | string, ...made: readonly Made[]): readonly SearchHit[] =>
  searchLibrary(shelfOf(made), {
    limit: 50,
    ...(typeof query === 'string' ? { text: query } : query),
  }).hits

const names = (query: SoundQuery | string, ...made: readonly Made[]): string[] =>
  hitsOf(query, ...made).map(({ entry }) => entry.name)

/** A sound that is struck or played once, and one that goes round. */
const once = (path: string, seconds = 0.4): Made => [`${path}.wav`, { seconds }]
const loop = (path: string, seconds = 8): Made => [
  `${path}.wav`,
  { seconds, heard: { loop: { value: true, sure: 0.9 }, onsetsSec: [0, 1, 2, 3, 4, 5, 6, 7] } },
]

describe('what is said in other words', () => {
  it.each([
    ['plucked violin', 'Violin Plucked Cedar', 'Violin Pizz Birch', 'Violin Arco Alder'],
    ['muted trumpet', 'Trumpet Muted Cedar', 'Trumpet Sordino Birch', 'Trumpet Open Alder'],
    ['snare with a room', 'Snare Room Cedar', 'Snare Verb Birch', 'Snare Dry Alder'],
    ['female vocal', 'Female Vocal Cedar', 'Vocal Diva Birch', 'Male Vocal Alder'],
  ])('comes after the word itself and before what says the opposite: "%s"', (text, ...asked) => {
    const [itself, same, opposite] = asked.map((name) => once(`One/${name}`, 1.5))
    expect(names(text, opposite, same, itself)).toEqual(asked)
  })

  it('goes for the thing where it says the same, and not where it is only near', () => {
    const [street, city, crowd] = hitsOf(
      'street',
      once('One/Crowd Alder', 20),
      once('One/City Birch', 20),
      once('One/Street Cedar', 20),
    )
    expect([street, city, crowd].map(({ entry }) => entry.name)).toEqual([
      'Street Cedar',
      'City Birch',
      'Crowd Alder',
    ])
    expect(city.meets).toBeGreaterThanOrEqual(0.7)
    expect(crowd.meets).toBeLessThan(0.7)
    expect(crowd.meets).toBeGreaterThanOrEqual(0.5)
  })

  it('is told by the word that it is said by', () => {
    const found = searchLibrary(shelfOf([once('One/Walking Alder', 9)]), { text: 'footsteps' })
    expect(found.hits[0].why).toContain('named walk')
    // And the word that was asked for is not missing then.
    expect(found.unused).toEqual([])
  })

  it('is found joined to another word, and where somebody slipped', () => {
    const made = [once('One/Basslick Alder', 3), once('One/Saxaphone Birch', 3)] as const
    expect(names('bass lick', ...made)[0]).toBe('Basslick Alder')
    expect(names('saxophone', ...made)[0]).toBe('Saxaphone Birch')
    expect(names('saxaphone', once('One/Sax Cedar', 3), ...made)).toContain('Sax Cedar')
  })
})

describe('how many play', () => {
  const [section, plain, solo] = ['Violin Section Alder', 'Violins Birch', 'Violin Solo Cedar'].map(
    (name) => once(`One/${name}`, 3),
  )

  it('is a section before what says nothing of it, and a solo last', () => {
    expect(names('string section', plain, solo, section)[0]).toBe('Violin Section Alder')
    expect(names('string section', plain, solo, section).at(-1)).toBe('Violin Solo Cedar')
  })

  it('is one alone before that, and a section last', () => {
    expect(names('solo violin', plain, section, solo)[0]).toBe('Violin Solo Cedar')
    expect(names('solo violin', plain, section, solo).at(-1)).toBe('Violin Section Alder')
  })
})

describe('an instrument with a way to play it', () => {
  const stab = once('One/Trumpet Stab Alder', 0.6)
  const short = once('One/Trumpet Staccato Birch', 0.6)
  const brass = once('One/Brass Stab Cedar', 0.6)
  const long = once('One/Trumpet Long Dogwood', 6)
  const synth = once('One/Synth Stab Elm', 0.6)

  it('is first what is both, by the word or by one that says the same', () => {
    expect(names('trumpet stab', synth, long, brass, short, stab).slice(0, 2)).toEqual([
      'Trumpet Stab Alder',
      'Trumpet Staccato Birch',
    ])
  })

  it('is then the same way on another of its family, before what is played so of another', () => {
    const found = names('trumpet stab', synth, long, brass, short, stab)
    expect(found.indexOf('Brass Stab Cedar')).toBeLessThan(found.indexOf('Synth Stab Elm'))
  })
})

describe('a thing with something said of what stands beside it', () => {
  it('comes before that other thing, whose words it shares', () => {
    const made = [
      once('One/House Kick Alder'),
      once('One/Clap Birch'),
      once('One/House Clap Cedar'),
      loop('One/House Track Dogwood'),
    ]
    expect(names('clap for a house track', ...made).slice(0, 2)).toEqual([
      'House Clap Cedar',
      'Clap Birch',
    ])
  })

  it('is told before what has only the words beside the thing, however many those are', () => {
    const made = [once('One/Old Vinyl Filter Noise Alder', 9), once('One/Chord Stab Birch', 1)]
    expect(names('vinyl chords with a filter', ...made)[0]).toBe('Chord Stab Birch')
  })
})

describe('a loop', () => {
  const [whole, top, fill, bare] = [
    'Drum Loop Alder 120bpm',
    'Drum Loop Alder Top 120bpm',
    'Drum Loop Alder Fill 120bpm',
    'Drum Loop Alder No Kick 120bpm',
  ].map((name) => loop(`Loops/${name}`))

  it('is the whole of it before its parts, whatever order they lie in', () => {
    expect(names('drum loop', top, fill, bare, whole)[0]).toBe('Drum Loop Alder 120bpm')
  })

  it.each([
    ['top loop', 'Drum Loop Alder Top 120bpm'],
    ['drum fill', 'Drum Loop Alder Fill 120bpm'],
    ['drum loop without a kick', 'Drum Loop Alder No Kick 120bpm'],
  ])('is a part of it where that is asked for, and loses nothing by it: "%s"', (text, part) => {
    const [first] = hitsOf(text, whole, top, fill, bare)
    expect(first.entry.name).toBe(part)
    expect(first.score).toBeGreaterThan(0.9)
  })

  it('is also what goes on without a beat, where that is a sound of the world or a noise', () => {
    const rain = once('Field/Rain Alder', 40)
    const crackle = once('Field/Vinyl Crackle Birch', 12)
    const drop = once('Field/Rain Drop Cedar', 0.3)
    const pad = once('Pads/Rain Pad Dogwood', 12)
    const asLoop = { loop: true, type: 'sound' } as const
    expect(names({ text: 'rain', ...asLoop }, rain, drop, pad)).toEqual(['Rain Alder'])
    expect(names({ text: 'vinyl crackle', ...asLoop }, crackle, drop)).toEqual([
      'Vinyl Crackle Birch',
    ])
  })
})

describe('one hit', () => {
  /** Four notes that an instrument is made of. */
  const notes = ['C2', 'C3', 'C4', 'C5'].map((note, i): Made => [
    `Subs/Sub ${note}.wav`,
    { seconds: 0.5, heard: { pitch: { value: 36 + 12 * i, sure: 0.9 } } },
  ])

  it('is one recording before an instrument and before a loop of it', () => {
    const made = [...notes, loop('Loops/Sub Loop Alder'), once('One/Sub Birch')]
    expect(shelfOf(made).instruments()).toHaveLength(1)
    expect(names('sub', ...made)[0]).toBe('Sub Birch')
  })
})

describe('a whole name that is typed as it is', () => {
  const kicks = ['C2', 'C3', 'C4', 'C5'].map((note, i): Made => [
    `Kicks/Moss Kick ${note}.wav`,
    { seconds: 0.4, heard: { pitch: { value: 36 + 12 * i, sure: 0.9 } } },
  ])

  it('comes first, though it is a recording of an instrument', () => {
    const made = [once('Drums/Moss Kick Alder'), ...kicks]
    expect(shelfOf(made).instruments()).toHaveLength(1)
    const [first] = hitsOf('moss kick c3', ...made)
    expect(first.entry.name).toBe('Moss Kick C3')
    expect(first.isNamed).toBe(true)
    expect(first.meets).toBe(1)
  })

  it('is no whole name where a word is missing: that is the name of the instrument alone', () => {
    const found = hitsOf('moss kick', ...kicks)
    expect(found).toHaveLength(5)
    expect(found[0].entry.type).toBe('instrument')
    expect(found.map(({ isNamed }) => isNamed === true)).toEqual([true, false, false, false, false])
  })
})
