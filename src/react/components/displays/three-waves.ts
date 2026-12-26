// The display of Three Waves: three waves of light at dusk, and the filter as
// the sun behind them.
//
// Each oscillator is a thick wave in its own shape, as long as its interval
// makes it and as high as it is loud. They lie over one another and make one
// body, brighter where they meet, and they drift against each other as their
// tuning does: the device reports how many hertz each is off its interval, and
// that is how fast it goes by. The waves have gone through the filter, by the
// four poles the device has, so a low sun leaves long round swells and a high
// one brings out the edges, with the ripple a resonance leaves after each.
//
// The sun stands at the cutoff, on a scale of octaves from the foot of the
// waves to the top of the sky. A note throws it up as far as Contour says and
// it sinks back; its halo is the resonance, and once the filter sings it is
// all halo. Where the third oscillator moves the filter it stands in a pillar
// of light, as long as the way it is moved. Under a pushed mixer the waves get
// thick, and thicker the further the mixer gives way. Noise is spray off the
// crests.
//
// At the right are two points on the sun's own scale that can be dragged:
// where it rests for a middle key (Cutoff, with Resonance on the wheel), and
// how far a note throws it from there (Contour).
//
// The arithmetic is in `three-waves-law.ts`, the drawing in
// `three-waves-sea.ts`.

import {
  INK,
  clamp,
  clipped,
  fillRect,
  ground,
  handle,
  hzText,
  rule,
  text,
  type Box,
} from '../display-kit'
import {
  plateDisplay,
  type DisplayHandle,
  type DisplayHold,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { levelFoot, meanOutShare, pitchName } from './instrument-parts'
import { THREE_MIDDLE_C, THREE_PARAMS, threeCorner, threeSettings } from './three-waves-law'
import {
  HIGH_HZ,
  LOW_HZ,
  drawSpray,
  drawSun,
  drawWave,
  followThree,
  glow,
  octavePx,
  sunOf,
  threeLayout,
  threeSunY,
  type ThreeState,
} from './three-waves-sea'

const LEVEL_SEC = 1

function threeHandles(view: DisplayView): [DisplayHandle, DisplayHandle] {
  const set = threeSettings((name) => view.value(name))
  const { stage } = threeLayout(view)
  const x = stage.x + stage.w - 6
  const rest = threeSunY(threeCorner(set, THREE_MIDDLE_C, 0), stage)
  const top = threeSunY(threeCorner(set, THREE_MIDDLE_C, 1), stage)
  return [
    {
      key: 'cutoff',
      name: 'Cutoff',
      x,
      y: rest,
      // A point moves from the setting it was taken at, so one that lies off the picture does not jump.
      drag: (_x, toY, hold: DisplayHold = {}) => {
        const cutoff = (hold.cutoff ??= set.cutoff)
        const y = (hold.y ??= rest)
        return { cutoff: clamp(cutoff * 2 ** ((y - toY) / octavePx(stage)), LOW_HZ, HIGH_HZ) }
      },
      wheel: (steps) => ({ resonance: clamp(set.resonance + 0.03 * steps, 0, 1) }),
      reset: () => ({ cutoff: view.spec('cutoff')?.default ?? 520 }),
    },
    {
      key: 'contour',
      name: 'Contour',
      x,
      y: Math.min(top, rest - 8),
      drag: (_x, toY, hold: DisplayHold = {}) => {
        const contour = (hold.contour ??= set.contour)
        const y = (hold.y ??= Math.min(top, rest - 8))
        return { contour: clamp(contour + (y - toY) / octavePx(stage) / 7, 0, 1) }
      },
      reset: () => ({ contour: view.spec('contour')?.default ?? 0.52 }),
    },
  ]
}

const threeWaves = plateDisplay<ThreeState>({
  place: 'window',
  columns: 2,
  params: THREE_PARAMS,
  live: { meters: true, signal: true, notes: true },
  info: 'Three waves, each in its shape, length and height, drifting as they beat and rounded by the filter. The filter is the sun behind them: high, it brings out their edges, and its halo is the resonance. The points at the right are Cutoff, where it rests, and Contour, how far a note throws it.',
  init: () => ({
    turns: [0.1, 0.35, 0.2],
    hz: THREE_MIDDLE_C,
    light: 0,
    heat: 0,
    corner: Math.log2(520),
    waves: [],
    heard: [],
    shown: 0,
  }),
  draw(frame) {
    ground(frame)
    const set = threeSettings((name) => frame.value(name))
    const at = threeLayout(frame)
    followThree(frame, set)
    const { state, ctx, colours } = frame
    const all: Box = { x: 1, y: 1, w: frame.width - 2, h: frame.height - 2 }
    fillRect(ctx, all, colours.plate, 0.45 + 0.3 * clamp(colours.ground ?? 1, 0, 1))
    clipped(ctx, all, () => {
      drawSun(frame, at, set)
      for (const n of [2, 1, 0] as const) drawWave(frame, at, set, n)
      drawSpray(frame, at, set)
      // The sun lies on the water too.
      const { x, y, lit } = sunOf(state, at, set)
      glow(frame, x, Math.max(y, at.sea.y + 8), 70, 0.26 * lit)
      // The foot stands in the dark, whatever washes over it.
      const shore = ctx.createLinearGradient(0, at.foot.y - 9, 0, at.foot.y)
      shore.addColorStop(0, 'transparent')
      shore.addColorStop(1, colours.plate)
      ctx.fillStyle = shore
      ctx.globalAlpha = 0.9
      ctx.fillRect(all.x, at.foot.y - 9, all.w, all.h - at.foot.y + 10)
      ctx.globalAlpha = 1
    })
    const [cutoff, contour] = threeHandles(frame)
    rule(ctx, cutoff.x, cutoff.y, contour.x, contour.y, { colour: colours.ink, alpha: INK.rule })
    handle(frame, contour.x, contour.y, { hot: frame.hot === 'contour', radius: 2 })
    handle(frame, cutoff.x, cutoff.y, { hot: frame.hot === 'cutoff', radius: 3 })
    text(frame, pitchName(state.hz), at.stage.x + 2, at.stage.y + 8)
    text(frame, hzText(2 ** state.corner), at.stage.x + at.stage.w - 2, at.stage.y + 8, {
      align: 'right',
    })
    levelFoot(frame, at.foot, meanOutShare(state, frame, LEVEL_SEC))
  },
  handles: (view) => threeHandles(view),
})

export const THREE_WAVES_FACES: Readonly<Record<string, PlateFace>> = {
  'three-waves': {
    display: threeWaves,
    face: ['push', 'cutoff', 'resonance', 'contour'],
    labels: {
      filterDecay: 'Filter decay',
      filterSustain: 'Filter sustain',
      third: 'Third',
      modDepth: 'Bend by',
    },
    sections: [
      ['wave1', 'wave2', 'tune2', 'level2', 'beat', 'wave3', 'tune3', 'level3'],
      ['noise', 'push'],
      ['cutoff', 'resonance'],
      ['contour', 'filterDecay', 'filterSustain', 'attack', 'decay', 'sustain'],
      ['third', 'modTo', 'modDepth', 'life'],
      ['glide', 'volume'],
    ],
  },
}
