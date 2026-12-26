// The truth of the Step Line display: its rows against the list the device
// plays, the notes it works out ahead and the opening of its pen against the
// compiled device, what it keeps of a round, and its two handles.

import { readFileSync } from 'node:fs'
import { describe, expect, it } from 'vitest'

import { STEP_LINE_METERS, STEP_LINE_PARAMS } from '../../dsp/devices/step-line.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import { REACH_OCTAVES, STEP_LINE_FACES, filterY } from '../components/displays/step-line'
import * as law from '../components/displays/step-line-law'
import { lineState } from '../components/displays/step-line-played'
import { lineLayout } from '../components/displays/step-line-staff'
import * as harness from './display-harness'

const { LINE_ROWS, chordNote, lineSettings, nextKey, playLine, stepSeconds, toSemitones } = law
const { displaySize, drawDisplay, drawnPaths, runDisplay, testSignal, viewOf } = harness
const { display } = STEP_LINE_FACES['step-line']
const params = STEP_LINE_PARAMS
type Name = keyof typeof params
type Values = Partial<Record<Name, number>>
const settings = (values: Values = {}) =>
  lineSettings((name) => values[name as Name] ?? params[name as Name].default)
const meters = Object.keys(STEP_LINE_METERS)
const CHORD = [73.4162, 110, 174.6141]
const chord = CHORD.map(toSemitones)

/** The device with these keys down from its first sample, and a way to let it run and to read it. */
async function played(values: Values, keys: readonly number[] = CHORD) {
  const loaded = await loadWasmDevice('step-line', 48000)
  const { device } = loaded
  for (const [name, value] of Object.entries(values)) loaded.set(params[name as Name], value)
  keys.forEach((hz, id) => device.device_note_on?.(id + 1, hz, 0.7))
  let done = 0
  return {
    until: (seconds: number) => {
      for (; done < seconds * 48000; done += 32) device.device_process(32)
    },
    read: (name: string) => device.device_meter?.(meters.indexOf(name)) ?? 0,
  }
}

describe('the notes of a row', () => {
  it('are the ones in the list the device plays', () => {
    const source = readFileSync('cpp/devices/step-line/rows.h', 'utf8')
    const [, list] = source.split('kRows[kNumRows]')
    const [, ...rows] = list.split(/\n {4}\/\/ (?=[A-Z][a-z ]+[:.])/)
    expect(rows).toHaveLength(LINE_ROWS.length)
    rows.forEach((words, i) => {
      const { name, steps, swing } = LINE_ROWS[i]
      const calls = [...words.matchAll(/(play|slide|hold|rest)\(([^)]*)\)/g)]
      const read = calls.map(([, kind, said]) => {
        const [offset = 0, accent = 0, chance = 1] = said ? said.split(',').map(parseFloat) : []
        return { kind, offset, accent, chance }
      })
      expect(steps, name).toEqual(read)
      expect(words.startsWith(name)).toBe(true)
      expect(words).toContain(`{${steps.length}, ${swing.toFixed(1)}f,`)
    })
  })

  it('are worked out ahead as the device takes them, whichever way it goes through the chord', async () => {
    for (const play of [1, 2, 3, 4]) {
      const values: Values = { play, row: 5, rate: 150, glide: 0, offTune: 0, wobble: 0 }
      const device = await played(values)
      let at = law.ORDER_START
      for (let step = 0; step < 32; step += 2) {
        device.until((step + 0.5) * stepSeconds(settings(values)))
        const key = (at = nextKey(play, chord, at))
        const note = chordNote(chord, key.rank, key.octave, LINE_ROWS[5].steps[step % 16].offset)
        const heard = toSemitones(device.read('pitchNow'))
        expect(heard, `play ${play}, step ${step}`).toBeCloseTo(note, 2)
      }
    }
  })

  it('open and close as the device does from its second round, within a quarter of an octave and a tenth of the level', async () => {
    for (const more of [{ row: 0 }, { row: 3, wobble: 0.5 }, { row: 6, envAmount: -0.4 }]) {
      const values = { play: 1, rate: 60, wobble: 0, offTune: 0, decay: 0.5, ...more }
      const set = settings(values)
      const notes = LINE_ROWS[more.row].steps.map(({ kind, offset }) =>
        kind === 'play' || kind === 'slide' ? chordNote(chord, 0, 0, offset) : null,
      )
      const seconds = stepSeconds(set)
      const events = law.rowEvents(set, notes)
      const round = notes.length * seconds
      const line = playLine(set, events, round, { round })
      const device = await played(values)
      for (let share = 0.2; share < 4; share += 0.3) {
        device.until(round + share * seconds)
        const near = line.find((point) => point.at >= share * seconds) ?? line[0]
        const open = Math.log2(device.read('cutoffNow') / device.read('pitchNow'))
        expect(Math.abs(near.open - open), `row ${more.row} at ${share}`).toBeLessThan(0.25)
        const loud = Math.abs(0.76 * near.level - device.read('levelNow'))
        expect(loud, `row ${more.row} at ${share}`).toBeLessThan(0.1)
      }
    }
  })
})

describe('the round', () => {
  const notes = CHORD.map((frequency, id) => ({ id, frequency, gain: 0.7, age: 1, released: null }))
  const heard = (seconds: number, state = lineState()) => {
    const values: Values = { play: 1, row: 7, rate: 60 }
    const at = (time: number) => Math.floor(time / 0.25)
    const drawn = runDisplay(display, params, seconds, { values, notes, state }, (time) => ({
      signal: testSignal(),
      meters: {
        ...{ levelNow: 0.4, cutoffNow: 900, strikes: at(time), besideNow: at(time) },
        ...{ step: (at(time) % 4) + 1, pitchNow: CHORD[at(time) % 4 === 3 ? 1 : 0] },
      },
    }))
    return { state, drawn }
  }

  it('is kept with the three before it, each note as far beside its pitch as it was', () => {
    const { state } = heard(4.1)
    expect(state.past[0].map((note) => note.beside)).toEqual([12, 8, 4])
    expect(state.notes[0]?.beside).toBe(16)
    expect(state.notes[3]?.pitch).toBeCloseTo(chord[1], 5)
  })

  it('has what sounds in the accent up to now', () => {
    const { drawn } = heard(0.85)
    const { staff } = lineLayout(displaySize(display), 1, 4)
    const now = staff.x + 10 + 0.83 * (staff.w - 12)
    const inside = ([x, y]: [number, number]) => x < staff.x + staff.w && y < staff.y + staff.h
    const lit = drawnPaths(drawn).filter(({ colour }) => colour === PLAIN_COLOURS.accent)
    const places = lit.flatMap(({ points }) => points).filter(inside)
    const right = Math.max(...places.map(([x]) => x))
    expect(right).toBeLessThanOrEqual(now + 3)
    expect(right).toBeGreaterThan(now - 8)
  })
})

it('begins anew in a row that is shorter than the one it was in', () => {
  const state = lineState()
  const notes = CHORD.map((frequency, id) => ({ id, frequency, gain: 0.7, age: 1, released: null }))
  const run = (row: number, step: number) =>
    runDisplay(display, params, 0.2, {
      ...{ state, notes, signal: testSignal(), values: { play: 1, row } },
      meters: { step, levelNow: 0.4, cutoffNow: 900, strikes: step, pitchNow: CHORD[0] },
    })
  const lengths = LINE_ROWS.map(({ steps }) => steps.length)
  const [long, short] = [Math.max(...lengths), Math.min(...lengths)]
  expect(long).toBeGreaterThan(short)
  run(lengths.indexOf(long), long)
  run(lengths.indexOf(short), 1)
  expect(state.step).toBe(0)
})

it('keeps the line a hand has played when it falls silent', () => {
  const state = lineState()
  const run = (pitchNow: number, levelNow: number) => {
    const meters = { pitchNow, levelNow, cutoffNow: 900, strikes: 1 }
    runDisplay(display, params, 0.5, { state, meters, signal: testSignal() })
    return [state.clock, state.hand.length]
  }
  expect(run(110, 0.5)[1]).toBeGreaterThan(10)
  const line = [state.clock, state.hand.length]
  expect(run(0, 0)).toEqual(line)
})

it('has Cutoff and Env amount on the rail of the filter, and a drag moves them by octaves', () => {
  const view = viewOf(display, params)
  const [cutoff, reach] = display.handles?.(view) ?? []
  const { filter } = lineLayout(view, 0)
  const octave = filterY(200, filter) - filterY(400, filter)
  expect(cutoff.y).toBeCloseTo(filterY(params.cutoff.default, filter), 5)
  expect(cutoff.drag(cutoff.x, cutoff.y - octave).cutoff).toBeCloseTo(2 * params.cutoff.default, 3)
  expect(cutoff.y - reach.y).toBeCloseTo(params.envAmount.default * REACH_OCTAVES * octave, 5)
  expect(reach.drag(reach.x, reach.y + octave).envAmount).toBeCloseTo(0.38 - 1 / REACH_OCTAVES, 5)
  expect(drawDisplay(display, params).words()).toContain('By hand')
})
