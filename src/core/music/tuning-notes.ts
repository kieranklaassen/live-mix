// What each tuning is and what it suits, in a sentence or two, with the pitch
// of each of its twelve keys as a person reads it. A menu, a page and an agent
// all say it from here, and the tests hold every number to what sounds.

import { KEY_TUNING_RATIOS, KEY_TUNINGS, type KeyTuningId, tuneKey } from './tuning'

export interface KeyTuningNote {
  /** What it is, and what it suits. */
  readonly about: string
  /**
   * How far each of the twelve keys sounds above the root: a ratio (`5/4`)
   * where the tuning is made of ratios, and cents (`386 c`) where it is not.
   * By ear counts from the root of the chord that sounds.
   */
  readonly keys: readonly string[]
}

const ABOUT: Readonly<Record<KeyTuningId, string>> = {
  equal:
    'Twelve even steps, so every key and every chord is as good as any other. For pieces that go through many keys.',
  'by-ear':
    'Every note is pure above the root of the chord that sounds, as singers tune, and the root of the piece stays where it is. For slow chords that change.',
  just: 'Pure fifths and pure thirds above the root, so the chord on it stands still. For drones and pieces that stay at home.',
  pythagorean:
    'Made of pure fifths alone, with major thirds that are wide and bright (81/64). For open fifths and single lines.',
  meantone: 'Pure major thirds, for fifths that are 5 c narrow. For chords in keys near the root.',
  slendro:
    'Five nearly even steps of a gamelan, on the keys of a major pentatonic. One representative set: every gamelan has its own. For gongs, bars and bells.',
  pelog:
    'Seven uneven steps of a gamelan, on the keys of a minor scale in order. One representative set: every gamelan has its own. For gongs, bars and bells.',
  rast: 'A third and a seventh that lie a quarter tone low, on a major scale. One representative set: players differ. For a melody over a drone.',
  bayati:
    'A second that lies a quarter tone low, on a minor scale. One representative set: players differ. For a melody over a drone.',
  'long-piano':
    'Pure thirds and fifths, with a flat seventh two pure fourths up (16/9). For a piano that rings long, and patterns that turn slowly over a low root.',
  blue: 'A flat third, a flat fifth and a flat seventh from the seventh overtone (7/6, 7/5, 7/4), beside a pure major third. For riffs, and for seventh chords that stand still.',
  sevens:
    'Made of threes and sevens alone, so it has no pure major third (5/4). It is not in order of pitch: a run up the keys turns back twice, at the fifth key above the root and at the tenth. For long tones and clusters on a piano.',
  neutral:
    'A third, a sixth and a seventh between major and minor (11/9, 18/11, 11/6). For slow melodies that are to be neither bright nor dark.',
  overtones:
    'Each key is an overtone of one low root, from the 16th to the 30th. For bright chords that melt into one tone over a drone.',
  undertones:
    'The overtones turned upside down: each key is a whole part of one high tone. Dark, with a pure fourth and a fifth that is 27 c wide. For low pads and bells.',
  well: 'Four of its fifths are 6 c narrow and the others pure, so all keys can be played and each has a colour: calm near the root, sharp far from it. For organs, plucked keys and pieces that wander.',
  'sixth-comma':
    'Fifths that are 4 c narrow and major thirds that are 7 c wide: about half way from Meantone to Equal. For chords in keys near the root.',
  'third-comma':
    'Pure minor thirds and pure major sixths, for fifths that are 7 c narrow. For soft minor chords near the root.',
  'five-equal':
    'Five even steps of 240 c, on the keys of a major pentatonic, so no note leans towards another. For bells, bars and patterns.',
  'seven-equal':
    'Seven even steps of 171 c, on the keys of a major scale, with thirds between major and minor. For bars, plucked strings and patterns.',
  hijaz:
    'A narrow step, a wide one and a narrow one under a pure fourth, on the keys 0 1 4 5 7 8 10 above the root. One representative set: players differ. For a melody over a drone.',
  saba: 'A low second and a fourth so low that it is nearly a major third, on the keys 0 2 3 4 7 8 10 above the root. One representative set: players differ. For a slow melody over a drone.',
  sikah:
    'A second, a third, a fourth, a sixth and a seventh that lie between the keys of a piano, on the keys of a minor scale. One representative set: players differ. For a melody over a drone.',
  shur: 'A low second and a third a little under the minor one, as singers were measured, on the keys of a minor scale with a raised fourth beside it. One representative set: players differ. For free, slow lines.',
}

/** What the twelve keys above the root sound at, as text. */
function keysOf(tuning: KeyTuningId): readonly string[] {
  const pure = tuning === 'by-ear' ? 'just' : tuning
  if (pure in KEY_TUNING_RATIOS) {
    return KEY_TUNING_RATIOS[pure as keyof typeof KEY_TUNING_RATIOS].split(' ')
  }
  return Array.from(
    { length: 12 },
    (_, key) => `${Math.round(100 * tuneKey(key, { tuning, root: 0 }))} c`,
  )
}

/** Every tuning told: what it is, what it suits, and where its twelve keys lie. */
export const KEY_TUNING_NOTES: Readonly<Record<KeyTuningId, KeyTuningNote>> = Object.fromEntries(
  KEY_TUNINGS.map((tuning) => [tuning, { about: ABOUT[tuning], keys: keysOf(tuning) }]),
) as Record<KeyTuningId, KeyTuningNote>
