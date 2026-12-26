// The display of Ribbon: the ribbon itself, stretched between two posts, with a
// finger on it, and the line the finger has drawn.
//
// The dark band at the foot is the ribbon, with a stud for every white key and
// a larger one for every C. It gives way under the finger, the deeper the
// harder the other hand presses. Over it stands the past: what the finger did
// a moment ago is near the ribbon and older things draw together above, as a
// road does that runs away from the eye. The line is drawn as with a broad
// pen: thick where the sound is loud, a hair where the finger sweeps sideways.
// So a slide, the miss at its end, a vibrato that comes late and widens and a
// swell each have a shape of their own. A glass lies over the note the finger
// is on, or a roll of a few cents would not be seen (`throughGlass`).
//
// The second line, in the other colour, is what the pedal throws: as far from
// the first as the foot has it now, and as strong as Pedal mix. The thin line
// is the second oscillator. The upright hairs are the last notes played, to
// which the strings over the speaker are tuned. The left post is the time
// scale, with Glide on it as high as a slide of an octave stands in the
// picture; the right one is the foot, with Foot on it.
//
// Finger, second oscillator, pressure, foot and roll are the device's own
// readings. While nobody plays the window shows what the hand would draw.

import { INK, clamp, clipped, crisp, dot, ground, handle, lerp, rule, text } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { levelFoot, meanOutShare, pitchName } from './instrument-parts'
import {
  RIBBON_PARAMS,
  RIBBON_TWO_FINGERS,
  pedalOctaves,
  pedalShares,
  placeOf,
  ribbonAge,
  ribbonLayout,
  ribbonRise,
  ribbonSettings,
  ribbonX,
  type RibbonLayout,
} from './ribbon-law'
import { drawPast, type Moment } from './ribbon-line'
import { RIBBON_HOME, listen, resting, ribbonAtRest, type RibbonState } from './ribbon-moments'

const STRINGS = 8
const WHITE = [2, 4, 5, 7, 9, 11]

// --- The drawing ------------------------------------------------------------------

/** The ribbon, giving way where it is pressed, with its studs; gives how far down it is at a place. */
function drawBand(
  frame: DisplayFrame<RibbonState>,
  at: RibbonLayout,
  fingers: readonly { x: number; press: number }[],
): (x: number) => number {
  const { ctx, colours, state } = frame
  const { band } = at
  const gives = (x: number): number => {
    let down = 0
    for (const finger of fingers) {
      const ends = Math.min(1, (x - band.x) / 12, (band.x + band.w - x) / 12)
      down +=
        (4.5 * Math.min(1.2, finger.press) * Math.max(0, ends)) / (1 + ((x - finger.x) / 11) ** 2)
    }
    return Math.min(5.5, down)
  }
  ctx.beginPath()
  for (let x = band.x; x <= band.x + band.w; x += 2) ctx.lineTo(x, band.y + gives(x))
  for (let x = band.x + band.w; x >= band.x; x -= 2) ctx.lineTo(x, band.y + band.h + 0.6 * gives(x))
  ctx.closePath()
  ctx.fillStyle = colours.ink
  ctx.globalAlpha = 1
  ctx.fill()
  const low = Math.floor(state.middle - at.span / 2 - RIBBON_HOME)
  for (let octave = low; octave <= low + at.span + 1; octave++) {
    const c = ribbonX(RIBBON_HOME + octave, state.middle, at)
    const inside = (x: number, edge: number) => x > band.x + edge && x < band.x + band.w - edge
    const stud = (x: number, radius: number, alpha: number) => {
      if (inside(x, 3))
        dot(ctx, x, band.y + band.h / 2 + 0.8 * gives(x), radius, colours.plate, { alpha })
    }
    stud(c, 1.5, 1)
    for (const key of WHITE) stud(c + (key / 12) * (band.w / at.span), 0.65, 0.75)
    if (inside(c, 5)) text(frame, `C${octave + 4}`, c, at.names, { align: 'center', alpha: 0.8 })
  }
  return gives
}

/** The posts the ribbon is stretched between: the time a slide takes, and the foot. */
function drawPosts(frame: DisplayFrame<RibbonState>, at: RibbonLayout, foot: number): void {
  const { ctx, colours } = frame
  const [glide, down] = ribbonHandles(frame)
  const bottom = at.band.y + at.band.h
  for (const x of [glide.x, down.x])
    rule(ctx, x, at.field.y, x, bottom, { colour: colours.ink, alpha: INK.rule })
  for (const second of [1, 2, 4]) {
    const y = crisp(at.band.y - ribbonRise(second, at.field.h))
    rule(ctx, glide.x, y, glide.x + 3, y, { colour: colours.ink, alpha: INK.back })
  }
  const treadle = lerp(at.band.y, down.y, foot)
  rule(ctx, down.x, at.band.y, down.x, down.y, { colour: colours.ink, alpha: INK.back, width: 2 })
  handle(frame, glide.x, glide.y, { hot: frame.hot === 'glide', radius: 2.5 })
  handle(frame, down.x, down.y, { hot: frame.hot === 'foot', radius: 2.5 })
  if (Math.round(frame.value('pedalMove')) !== 0 && foot > 0)
    dot(ctx, down.x, treadle, 1.6, colours.accent)
}

/** The finger: a warm mark that is larger the harder it presses, and leans the way it goes. */
function drawFinger(frame: DisplayFrame, x: number, y: number, press: number, lean: number): void {
  const { ctx, colours } = frame
  const size = 2.4 + 2.6 * Math.min(1.2, press)
  dot(ctx, x, y - size * 0.4, size * 2.1, colours.accent, { alpha: 0.16 })
  ctx.beginPath()
  ctx.ellipse(x, y - size * 0.4, size * 0.86, size * 1.12, lean, 0, 2 * Math.PI)
  ctx.fillStyle = colours.accent
  ctx.fill()
  ctx.strokeStyle = colours.plate
  ctx.lineWidth = 1
  ctx.stroke()
}

function drawHairs(frame: DisplayFrame<RibbonState>, at: RibbonLayout, strings: number): void {
  const { ctx, colours, state } = frame
  const seen = new Set<number>()
  for (const note of [...frame.notes].sort((a, b) => a.age - b.age)) {
    const x = Math.round(ribbonX(placeOf(note.frequency), state.middle, at))
    if (seen.has(x) || x < at.field.x || x > at.field.x + at.field.w) continue
    if (seen.size >= STRINGS) break
    seen.add(x)
    // A string that nobody played for a while stands back.
    const rings = Math.sqrt(strings) * Math.exp(-(note.released ?? 0) / 12)
    const alpha = note.released === null ? INK.rule : 0.7 * INK.rule * rings
    rule(ctx, x, at.field.y, x, at.band.y, { colour: colours.ink, alpha })
  }
}

function ribbonHandles(view: DisplayView): [DisplayHandle, DisplayHandle] {
  const { field, band } = ribbonLayout(view)
  const spec = view.spec('glide')
  const rise = (seconds: number) => band.y - ribbonRise(seconds, field.h)
  return [
    {
      key: 'glide',
      name: 'Glide',
      x: band.x,
      y: rise(view.value('glide')),
      drag: (_x, y) => ({
        glide: clamp(ribbonAge(band.y - y, field.h), spec?.min ?? 0.025, spec?.max ?? 3),
      }),
      reset: () => ({ glide: spec?.default ?? 0.36 }),
    },
    {
      key: 'foot',
      name: 'Foot',
      x: band.x + band.w,
      y: band.y - view.value('pedalFoot') * field.h,
      drag: (_x, y) => ({ pedalFoot: clamp((band.y - y) / field.h, 0, 1) }),
      reset: () => ({ pedalFoot: view.spec('pedalFoot')?.default ?? 1 }),
    },
  ]
}

const ribbon = plateDisplay<RibbonState>({
  place: 'window',
  columns: 2,
  params: RIBBON_PARAMS,
  live: { meters: true, signal: true, notes: true, fps: 60, settle: 13 },
  info: 'The ribbon with a finger on it, and the line it draws, newest at the ribbon: thick is loud, and the small moves of the hand are drawn larger than they are. The other colour is what the pedal makes of it. The point on the left post is Glide, the one on the right is Foot.',
  init: ribbonAtRest,
  draw(frame) {
    const { ctx, state, colours, now } = frame
    // The ribbon is dark and the paper over it stays light.
    ground({ ...frame, colours: { ...colours, ground: 0.45 * (colours.ground ?? 1) } })
    const set = ribbonSettings((name) => frame.value(name))
    const layout = ribbonLayout(frame)
    // A pedal that throws far has a longer stretch of the ribbon in view.
    const thrown = set.pedalMix > 0.05 ? Math.abs(pedalOctaves(set, 1)) : 0
    const at: RibbonLayout = { ...layout, span: Math.max(layout.span, 1.4 * thrown) }
    listen(frame, set, at)
    const live = frame.signal ? state.live : 0
    const [dry, wet] = pedalShares(set.pedalMix)
    const two = Math.round(set.second) === RIBBON_TWO_FINGERS
    drawHairs(frame, at, set.strings)
    const draw = (past: readonly Moment[], share: number) => {
      if (share < 0.02) return
      const broad = Math.min(10, at.band.w / 20)
      const beside = two ? broad * 0.8 : 0.4 + 1.6 * set.secondLevel
      if (set.secondLevel > 0)
        drawPast(frame, at, past, state.middle, (one) => one.other, {
          colour: colours.ink,
          width: beside,
          strength: share * (0.25 + 0.4 * set.secondLevel),
        })
      if (wet > 0.01)
        drawPast(frame, at, past, state.middle, (one) => one.pedal, {
          colour: colours.accent,
          width: broad * wet,
          strength: share * (0.45 + 0.55 * wet),
        })
      drawPast(frame, at, past, state.middle, (one) => one.place, {
        colour: colours.ink,
        width: broad * (0.25 + 0.75 * dry),
        strength: share * (0.35 + 0.65 * dry),
      })
    }
    // The newest end of each line is where the finger is now.
    const end = state.past[state.past.length - 1]
    const shown = end !== undefined && now - end.at < 0.12 ? end : null
    clipped(ctx, { ...at.field, h: at.band.y + at.band.h - at.field.y }, () => {
      if (live < 0.98) draw(resting(set, now), 0.45 * (1 - live))
      draw(shown ? [...state.past, { ...shown, at: now, fresh: false }] : state.past, 1)
    })
    const fingers: { x: number; press: number; lean: number }[] = []
    if (shown) {
      const before = state.past[state.past.length - 3] ?? shown
      const touch = (where: 'place' | 'other') => {
        const place = shown[where]
        if (place === null) return
        const lean = clamp((place - (before[where] ?? place)) * 4, -0.7, 0.7)
        fingers.push({ x: ribbonX(place, state.middle, at), press: shown.press, lean })
      }
      if (two) touch('other')
      touch('place')
    }
    const gives = drawBand(frame, at, fingers)
    drawPosts(frame, at, frame.signal ? clamp(frame.meter('foot'), 0, 1) : 0)
    if (shown) {
      const pedal = ribbonX(shown.pedal, state.middle, at)
      if (wet > 0.01 && pedal > at.band.x + 3 && pedal < at.band.x + at.band.w - 3)
        dot(ctx, pedal, at.band.y + at.band.h / 2 + 0.8 * gives(pedal), 2, colours.accent)
      for (const { x, press, lean } of fingers)
        drawFinger(frame, x, at.band.y + gives(x), press, lean)
      if (state.goal !== null)
        text(frame, pitchName(2 ** state.goal), at.field.x + 7, at.field.y + 8, { size: 10 })
    }
    levelFoot(frame, at.foot, meanOutShare(state, frame, 1))
  },
  handles: (view) => ribbonHandles(view),
})

export const RIBBON_FACES: Readonly<Record<string, PlateFace>> = {
  ribbon: {
    display: ribbon,
    face: ['glide', 'vibrato', 'open', 'pedalMix'],
    labels: {
      secondLevel: '2nd level',
      vibratoRate: 'Vib rate',
      pedalMove: 'Moves',
      footTime: 'Foot time',
    },
    sections: [
      ['shape', 'bend', 'cutoff', 'resonance', 'second', 'secondLevel', 'apart', 'open'],
      [
        'glide',
        'settle',
        'vibrato',
        'vibratoRate',
        'hand',
        'swell',
        'release',
        'volume',
        'pedal',
        'pedalFoot',
        'pedalMove',
        'footTime',
        'pedalMix',
        'grain',
        'warmth',
        'strings',
      ],
    ],
  },
}
