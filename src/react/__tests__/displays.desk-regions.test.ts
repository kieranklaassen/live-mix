// The balance of a whole desk as the displays draw it before a sound, held to
// what the seven compiled desks do to one that is hardly there: in each place,
// at the whole of Amount and at half of it.

import { describe, expect, it } from 'vitest'

import { STOCK_WASM_DEVICES } from '../../dsp'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { BROADCAST_REGIONS } from '../components/displays/broadcast-desk-law'
import { CASSETTE_REGIONS } from '../components/displays/cassette-desk-law'
import { CLUB_REGIONS } from '../components/displays/club-mixer-law'
import {
  REGION_METERS,
  regionsAtRest,
  regionsDb,
  type DeskRegions,
} from '../components/displays/desk-regions'
import { GLUE_REGIONS } from '../components/displays/glue-desk-law'
import { IRON_REGIONS } from '../components/displays/iron-desk-law'
import { PUNCH_REGIONS } from '../components/displays/punch-desk-law'
import { VALVE_REGIONS } from '../components/displays/valve-desk-law'
import { type DisplayView } from '../components/plate-display'

const [RATE, BLOCK] = [48000, 128]
const DESKS: readonly [string, DeskRegions][] = [
  ['iron-desk', IRON_REGIONS],
  ['valve-desk', VALVE_REGIONS],
  ['punch-desk', PUNCH_REGIONS],
  ['glue-desk', GLUE_REGIONS],
  ['cassette-desk', CASSETTE_REGIONS],
  ['club-mixer', CLUB_REGIONS],
  ['broadcast-desk', BROADCAST_REGIONS],
]

describe('the balance of a desk before a sound', () => {
  it.each(DESKS)('is that of the device: %s', async (id, desk) => {
    const { params, meters } = STOCK_WASM_DEVICES.find((one) => one.id === id) ?? {}
    if (!params || !meters) throw new Error(`no desk ${id}`)
    for (const values of [0, 1, 2].flatMap((place) => [
      { place, amount: 1 },
      { place, amount: 0.5 },
    ])) {
      const loaded = await loadWasmDevice(id, RATE)
      for (const [name, value] of Object.entries(values)) loaded.set(params[name], value)
      for (let done = 0; done < RATE; done += BLOCK)
        loaded.processBlock(
          Array.from({ length: BLOCK }, (_, i) => 1e-4 * Math.sin((done + i) * 0.1309)),
        )
      const view = {
        value: (name: string) => (values as Record<string, number>)[name],
      } as unknown as DisplayView
      const drawn = regionsAtRest(view, desk)
      REGION_METERS.forEach((name, region) => {
        const read = loaded.device.device_meter?.(meters[name].id) ?? NaN
        expect(Math.abs(read - drawn[region]), `${name} at ${JSON.stringify(values)}`).toBeLessThan(
          0.06,
        )
      })
    }
  })

  it('adds up as sounds do: nothing for nothing, one gain for all, and each in its own region', () => {
    const desk = IRON_REGIONS
    for (const hz of [20, 200, 2000, 20000]) {
      expect(regionsDb(hz, desk, [0, 0, 0, 0])).toBeCloseTo(0, 9)
      expect(regionsDb(hz, desk, [3, 3, 3, 3])).toBeCloseTo(3, 6)
    }
    expect(regionsDb(20, desk, [6, 0, 0, 0])).toBeGreaterThan(5.5)
    expect(regionsDb(2000, desk, [6, 0, 0, 0])).toBeLessThan(0.3)
    expect(regionsDb(20000, desk, [0, 0, 0, 6])).toBeGreaterThan(5.5)
  })
})
