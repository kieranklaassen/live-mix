// The factory bank: instrument presets, effect chains and sounds to paint
// with, all made of the stock devices. Everything here is data plus two
// renderers, so a host can list the bank before audio starts and render a
// preview or a sound only when someone asks for it.

import { type KeyTuning, tuneKey } from '../../core/music/tuning'
import { type Patch, type PatchCategory } from '../../core/devices/patch'
import { type PlanarAudio } from '../../core/render/encode'
import {
  type Phrase,
  madePhrase,
  peakOf,
  renderPatch,
  type RenderPatchOptions,
} from '../patch-render'
import { tuningOf } from '../tuning-of'
import { FACTORY_CHAINS } from './chains'
import { type GeneratedSound } from './generate'
import { transposePatch, transposePhrase, transposeWords } from './key'
import { KIT_LEVEL_DB } from './kits'
import { wholeCycles } from './parts'
import {
  CHAIN_PREVIEW_PATCH,
  CHAIN_PREVIEW_PHRASE,
  PREVIEW_SECONDS,
  previewPhrase,
} from './phrases'
import { FACTORY_PRESETS } from './presets'
import { FACTORY_SOUNDS } from './sounds'
import { factoryTempo, patchAtTempo, phraseAtTempo, tempoRatio } from './tempo'
import { type FactoryChain, type FactoryPreset, type FactorySound } from './types'
import { type SoundVariation } from './vary'
import { playAndVarySound, playSound, type WayPlaying } from './ways'

export { FACTORY_CHAINS } from './chains'
export {
  CHAIN_PREVIEW_PATCH,
  CHAIN_PREVIEW_PHRASE,
  FACTORY_PHRASES,
  PREVIEW_SECONDS,
  previewPhrase,
} from './phrases'
export { FACTORY_PRESETS } from './presets'
export {
  FACTORY_CHAIN_PACK_SIZE,
  FACTORY_PACKS,
  FACTORY_PACK_SIZE,
  FACTORY_SET_SIZE,
  FACTORY_SOUND_PACK_SIZE,
  factoryPack,
  loadFactoryPacks,
} from './packs'
export { loadFactoryPackChains } from './chain-packs'
export { loadFactoryPackSounds } from './sound-packs'
export { FACTORY_SOUNDS } from './sounds'
export {
  CHORD_COLOURS,
  FACTORY_HOME_KEY,
  FACTORY_MODES,
  PITCH_CLASS_NAMES,
  chordName,
  chordTakes,
  chordTones,
  factoryTranspose,
  keyChord,
  pitchClassName,
  relativeMajorRoot,
  transposePatch,
  transposePhrase,
  transposeWords,
  type ChordColour,
  type FactoryKey,
  type FactoryMode,
  type KeyChord,
} from './key'
export {
  GENERATED_KINDS,
  generateSound,
  type GenerateSoundOptions,
  type GeneratedKind,
  type GeneratedSound,
} from './generate'
export { KIT_INSTRUMENTS, KIT_LEVEL_DB, isKitInstrument } from './kits'
export {
  FACTORY_TEMPO_RANGE,
  factoryTempo,
  patchAtTempo,
  phraseAtTempo,
  tempoRatio,
  type TimedParams,
} from './tempo'
export {
  VARIATION_KINDS,
  VARIATION_LIMITS,
  chordMoves,
  describeVariant,
  soundDegree,
  variationAmounts,
  varySound,
  type SoundVariation,
  type VariantChanges,
  type VariationKind,
  type VariedPlaying,
} from './vary'
export {
  TAKE_ORDERS,
  WAYS,
  WAY_FAMILIES,
  describeTake,
  hasWays,
  lentNotes,
  playAndVarySound,
  playSound,
  takeOrder,
  wayTakes,
  waysFor,
  type TakeChanges,
  type TakeOrder,
  type TakeOrderOptions,
  type WayFamily,
  type WayPlaying,
  type WayRow,
  type WayTakes,
} from './ways'
export {
  type FactoryChain,
  type FactoryChainCategory,
  type FactoryPack,
  type FactoryPackShelf,
  type FactoryPhraseName,
  type FactoryPreset,
  type FactoryPresetCategory,
  type FactorySound,
} from './types'

/** Instrument preset groups in browser order. */
export const FACTORY_PRESET_CATEGORIES: readonly PatchCategory[] = [
  { id: 'pad', label: 'Pads' },
  { id: 'keys', label: 'Keys' },
  { id: 'bass', label: 'Bass' },
  { id: 'bell', label: 'Bells' },
  { id: 'string', label: 'Strings' },
  { id: 'plucked', label: 'Plucked' },
  { id: 'wind', label: 'Wind' },
  { id: 'voice', label: 'Voices' },
  { id: 'organ', label: 'Organs' },
  { id: 'drone', label: 'Drones' },
  { id: 'texture', label: 'Textures' },
  { id: 'drum', label: 'Drums' },
]

/** Effect chain groups in browser order. */
export const FACTORY_CHAIN_CATEGORIES: readonly PatchCategory[] = [
  { id: 'space', label: 'Space' },
  { id: 'echo', label: 'Echo' },
  { id: 'tape', label: 'Tape' },
  { id: 'motion', label: 'Motion' },
  { id: 'texture', label: 'Texture' },
  { id: 'pitch', label: 'Pitch' },
  { id: 'master', label: 'Master' },
]

/** Peak level every rendered preview and factory sound is brought to, in dBFS. */
export const FACTORY_PEAK_DB = -6

export function factoryPreset(id: string): FactoryPreset | undefined {
  return FACTORY_PRESETS.find((preset) => preset.id === id)
}

export function factoryChain(id: string): (typeof FACTORY_CHAINS)[number] | undefined {
  return FACTORY_CHAINS.find((chain) => chain.id === id)
}

export function factorySound(id: string): FactorySound | undefined {
  return FACTORY_SOUNDS.find((sound) => sound.id === id)
}

/** What a host passes through to `renderPatch`: where and how to run the devices. */
export type FactoryRenderOptions = Pick<
  RenderPatchOptions,
  'sampleRate' | 'describe' | 'compile' | 'sliceMs' | 'signal'
> & {
  /** What a sample instrument plays when the recipe names no source of its own. */
  sample?: PlanarAudio
}

/** How a factory sound is rendered: where to run the devices, and in which key. */
export type FactorySoundRenderOptions = FactoryRenderOptions & {
  /**
   * Semitones the sound is moved from the bank's own key, as
   * `factoryTranspose(key)` gives them (default 0: C major and the other
   * white-key modes).
   */
  transpose?: number
  /**
   * The tempo to play the sound at, beats per minute, for a sound that keeps
   * time (one with a `bpm` of its own; see `soundAtTempo`). Absent, the tempo
   * it is written at. Nothing to a sound with no beat to it.
   */
  bpm?: number
  /**
   * Which variant of the sound to render (`varySound`): the same recipe
   * played differently, decided by a seed and an amount for each kind of
   * difference (chords, speed, pattern, touch). Absent, or at 0 in every
   * kind, the sound as written. A sound made from another one plays the
   * variant on that other sound as written.
   */
  vary?: SoundVariation
  /**
   * Which way the sound is played, and which take of it (`playSound`): the
   * way writes the notes of the take. With `vary` as well, the variant
   * gives its chord and its touch (`playAndVarySound`): every take of the
   * way stands on the chord the variant puts the sound as written on, and
   * the variant's speed and pattern are not read. Absent, a way the table
   * does not have, or a way with nothing to play on this sound: the sound
   * as written, or its variant. A factory sound is written on the white
   * keys and its key is `transpose`: `plays.key` is not read.
   */
  plays?: WayPlaying
  /**
   * The piece's tuning (`tuneKey`), applied to the notes once they are in the
   * key and before a steady tone is nudged to whole cycles, so it loops whole
   * at its tuned pitch. Absent or Equal, the notes as written. A patch with a
   * tuning of its own is played in that one, on the root given here, and where
   * none is given on the bank's C moved by `transpose`. A kit's notes and those
   * of a sound made from another one are not tuned; the sound it is made from
   * is.
   */
  keyTuning?: KeyTuning
}

/** How a generated sound is rendered: where to run the devices, and played which way. */
export type GeneratedSoundRenderOptions = FactoryRenderOptions & {
  /**
   * Which way the sound is played, and which take of it (`playSound`), in
   * the sound's own key unless `plays.key` names another. Absent, the sound
   * as it was generated.
   */
  plays?: WayPlaying
  /**
   * The piece's tuning (`tuneKey`). A steady sound is nudged to whole cycles
   * again at its tuned pitches; its pure fifth is the tuning's fifth. A patch
   * with a tuning of its own is played in that one, on the root given here, and
   * where none is given on that of the sound's key.
   */
  keyTuning?: KeyTuning
}

/**
 * A preset's audition: its category's phrase played on it, eight seconds
 * with the tail, at the bank's peak level.
 */
export function renderPresetPreview(
  preset: FactoryPreset,
  options: FactoryRenderOptions = {},
): Promise<PlanarAudio> {
  return renderPatch(preset, {
    ...options,
    phrase: previewPhrase(preset),
    durationSec: PREVIEW_SECONDS,
    fadeOutSec: 0.25,
    normalizePeakDb: FACTORY_PEAK_DB,
  })
}

/** Seconds of the input a chain preview plays before leaving the chain to ring out. */
export const CHAIN_PREVIEW_INPUT_SECONDS = 6

export interface ChainPreviewOptions extends FactoryRenderOptions {
  /**
   * The sound to run through the chain, at the render's sample rate: its
   * first six seconds are used. Without one a dry electric piano plays.
   */
  input?: PlanarAudio
}

/**
 * A chain's audition: a dry sound through it, eight seconds with the tail,
 * at the bank's peak level.
 */
export async function renderChainPreview(
  chain: FactoryChain,
  options: ChainPreviewOptions = {},
): Promise<PlanarAudio> {
  const { input: given, ...render } = options
  const sampleRate = given?.sampleRate ?? render.sampleRate
  const dry =
    given ??
    (await renderPatch(CHAIN_PREVIEW_PATCH, {
      ...render,
      phrase: CHAIN_PREVIEW_PHRASE,
      durationSec: CHAIN_PREVIEW_INPUT_SECONDS,
    }))
  const frames = Math.round(CHAIN_PREVIEW_INPUT_SECONDS * dry.sampleRate)
  // A long sound is cut with a short fade, so the chain's tail is heard on
  // its own instead of a click.
  const fade = Math.min(frames, Math.round(0.05 * dry.sampleRate))
  const input: PlanarAudio = {
    sampleRate: dry.sampleRate,
    channels: dry.channels.map((channel) => {
      if (channel.length <= frames) return channel
      const cut = channel.slice(0, frames)
      for (let i = 0; i < fade; i += 1) cut[frames - 1 - i] *= i / fade
      return cut
    }),
  }
  return renderPatch(chain, {
    ...render,
    sampleRate,
    input,
    durationSec: PREVIEW_SECONDS,
    fadeOutSec: 0.25,
    normalizePeakDb: FACTORY_PEAK_DB,
  })
}

/**
 * A factory sound moved by `semitones`: its notes, the devices that are set
 * to a pitch, and its name and description ("Low drone D" is "Low drone F"
 * three up). Its id and number stay, so it is the same sound to whatever
 * refers to it. A sound made from another one keeps its own notes, since the
 * sound it plays is the one that moves; so does a sound played on a kit, whose
 * keys are drums: the kit's tuning is what moves.
 */
export function transposeFactorySound(sound: FactorySound, semitones: number): FactorySound {
  if (semitones === 0) return sound
  const patch = typeof sound.patch === 'string' ? factoryPreset(sound.patch) : sound.patch
  const name = sound.words ? transposeWords(sound.words.name, semitones) : sound.name
  const description = sound.words
    ? transposeWords(sound.words.description, semitones)
    : sound.description
  return {
    ...sound,
    name,
    description,
    ...(patch ? { patch: { ...transposePatch(patch, semitones), name, description } } : {}),
    phrase:
      sound.source === undefined && !sound.kit
        ? transposePhrase(sound.phrase, semitones)
        : sound.phrase,
  }
}

/**
 * A sound that keeps time, played at `bpm`: every note as many beats in and
 * as many beats long as it is written, the sound as many beats long, and any
 * echo or LFO in its patch still on the beat. Its `bpm` is then the tempo it
 * is played at. The audio is not stretched: a hit rings as long as it did,
 * and only what lies between the hits changes. A loop's crossfade is never
 * made longer than it is written, so a slow loop does not blur at its seam.
 * A sound with no `bpm` of its own comes back as it is, the same object, as
 * does any sound asked for at the tempo it is written at.
 */
export function soundAtTempo(sound: FactorySound, bpm: number | undefined): FactorySound {
  const ratio = tempoRatio(sound.bpm, bpm)
  if (ratio === 1 || sound.bpm === undefined || bpm === undefined) return sound
  const patch = typeof sound.patch === 'string' ? factoryPreset(sound.patch) : sound.patch
  return {
    ...sound,
    bpm: factoryTempo(bpm),
    ...(patch ? { patch: patchAtTempo(patch, ratio, sound.timedParams) } : {}),
    phrase: phraseAtTempo(sound.phrase, ratio),
    durationSec: sound.durationSec * ratio,
    ...(sound.skipSec === undefined ? {} : { skipSec: sound.skipSec * ratio }),
    ...(sound.loopCrossfadeSec === undefined
      ? {}
      : { loopCrossfadeSec: sound.loopCrossfadeSec * Math.min(1, ratio) }),
  }
}

/** The peak of audio in dBFS, and the bank's peak for silence, which has none. */
function peakDbOf(audio: PlanarAudio): number {
  const peak = peakOf(audio.channels)
  return peak > 0 ? 20 * Math.log10(peak) : FACTORY_PEAK_DB
}

/**
 * A phrase's notes in `keyTuning`, and for a steady tone that loops every
 * `loopSec`, each moved to a whole number of cycles of the loop at that pitch.
 */
function settledPhrase(phrase: Phrase, keyTuning?: KeyTuning, loopSec?: number): Phrase {
  if (!keyTuning && loopSec === undefined) return phrase
  return {
    notes: phrase.notes.map((note) => {
      const tuned = keyTuning ? tuneKey(note.note, keyTuning) : note.note
      return { ...note, note: loopSec === undefined ? tuned : wholeCycles(tuned, loopSec) }
    }),
  }
}

/** A patch whose notes are at their tuned pitches already, so that nothing tunes them again. */
const tunedAlready = (patch: Patch): Patch =>
  patch.tuning === undefined ? patch : { ...patch, tuning: undefined }

const pitchClass = (note: number): number => ((Math.round(note) % 12) + 12) % 12

/**
 * Render a factory sound: its phrase on its patch, looped without a seam
 * when the recipe asks for it, in the bank's own key or `transpose`
 * semitones from it, and for a sound that keeps time at the tempo it is
 * written at or at `bpm`, as it is written or as a take of a way (`plays`)
 * or a variant (`vary`). A sound made from another one (a granular cloud of
 * the piano) renders that one first, in the same key.
 */
export async function renderFactorySound(
  sound: FactorySound,
  options: FactorySoundRenderOptions = {},
): Promise<PlanarAudio> {
  const { transpose = 0, vary, plays, bpm, keyTuning, ...render } = options
  // Played and varied as it is written, on the white keys and at its own
  // tempo, and moved into the key and to the tempo afterwards.
  const inKey = soundAtTempo(
    transposeFactorySound(
      playAndVarySound(sound, plays && { ...plays, key: undefined }, vary),
      transpose,
    ),
    bpm,
  )
  const patch = typeof inKey.patch === 'string' ? factoryPreset(inKey.patch) : inKey.patch
  if (!patch)
    throw new Error(`live-mix: factory sound "${sound.id}" names a preset that does not exist`)
  // A sound made from one part of a kit (a swell of the crash) has no kit of its own to take a
  // level from: it is brought to the peak of the part it is made from.
  const fromPart = Boolean(inKey.kitLevel) && sound.source !== undefined
  const lift =
    inKey.kitLevel && !fromPart ? KIT_LEVEL_DB[patch.instrument?.deviceId ?? ''] : undefined
  if (inKey.kitLevel && !fromPart && lift === undefined)
    throw new Error(`live-mix: factory sound "${sound.id}" keeps the level of a kit that has none`)
  let sample = render.sample
  if (sound.source !== undefined) {
    const source = factorySound(sound.source)
    if (!source || source.source !== undefined) {
      throw new Error(`live-mix: factory sound "${sound.id}" has no plain source "${sound.source}"`)
    }
    sample = await renderFactorySound(source, { ...render, transpose, keyTuning })
  }
  // A sound made from another one keeps its own notes, as it does in another key.
  // What the patch's note maker makes of them is tuned, and not what goes into it.
  const played = madePhrase(
    patch,
    inKey.phrase,
    (inKey.skipSec ?? 0) + inKey.durationSec + (inKey.loopCrossfadeSec ?? 0),
  )
  const phrase = settledPhrase(
    played,
    sound.source === undefined
      ? tuningOf(patch, keyTuning ?? { tuning: 'equal', root: pitchClass(transpose) })
      : undefined,
    inKey.tuning === 'whole-cycles' ? inKey.durationSec : undefined,
  )
  return renderPatch(tunedAlready(patch), {
    ...render,
    sample,
    phrase,
    made: true,
    durationSec: inKey.durationSec,
    skipSec: inKey.skipSec,
    loopCrossfadeSec: inKey.loopCrossfadeSec,
    loopFold: inKey.loopFold,
    wholeFramePasses: inKey.wholeFramePasses,
    // A sound that keeps time is laid beside others that do: what its devices delay it by is taken out.
    alignLatency: inKey.bpm !== undefined,
    fadeOutSec: inKey.loopCrossfadeSec ? 0 : (inKey.fadeOutSec ?? 0.05),
    // A sound that keeps time and ends is often loudest in its last moments, where the fade is
    // (a rise that stops on a bar line), and one made from a kit's part is as loud as that part:
    // both are brought to their level as the fades leave them. Every other sound takes its peak
    // before the fades, as every render did before these.
    peakAfterFades: fromPart || (inKey.bpm !== undefined && !inKey.loopCrossfadeSec),
    // One part of a kit keeps the kit's balance, and a sound made from one ends up as loud as
    // that part; everything else is brought to the bank's peak.
    ...(lift !== undefined
      ? { gainDb: lift }
      : { normalizePeakDb: fromPart && sample ? peakDbOf(sample) : FACTORY_PEAK_DB }),
  })
}

/**
 * Render a generated sound (`generateSound`): its phrase on its patch, looped
 * without a seam when it is one that loops, at the bank's peak level. With
 * `plays`, a take of it played a way, in its own key.
 */
export function renderGeneratedSound(
  sound: GeneratedSound,
  options: GeneratedSoundRenderOptions = {},
): Promise<PlanarAudio> {
  const { plays, keyTuning, ...render } = options
  const played = playSound(sound, plays && { ...plays, key: plays.key ?? sound.key }).phrase
  const tuning = tuningOf(sound.patch, keyTuning ?? { tuning: 'equal', root: sound.key.root })
  // Its steady tones were nudged to whole cycles at their equal pitches: the
  // tuning drops that nudge, so it is laid again on the tuned ones.
  const steady = sound.steady && played === sound.phrase ? sound.durationSec : undefined
  const phrase = tuning ? settledPhrase(played, tuning, steady) : played
  return renderPatch(tunedAlready(sound.patch), {
    ...render,
    phrase,
    durationSec: sound.durationSec,
    skipSec: sound.skipSec,
    loopCrossfadeSec: sound.loopCrossfadeSec,
    fadeOutSec: sound.loopCrossfadeSec ? 0 : (sound.fadeOutSec ?? 0.05),
    normalizePeakDb: FACTORY_PEAK_DB,
  })
}
