// The display of Fingertip: the glass seen from above, with the hand on it.
//
// The keys are etched in the glass, the back of them above. Each finger the
// device has is a fingerprint of light: as wide as it presses, as far to the
// front as it lies, leaning the way it bends or shakes, in the ridges of the
// material it touches (`fingertip-print.ts`). A finger that slides draws its
// ridges out behind it, and that way goes out in a second and a half. What
// the finger leaves when it lifts stays as long as the material rings. A
// finger the sostenuto holds has no light under it, only its outline.
//
// At the left stands the finger the knobs make: as far to the front as Front
// has it and as large as Press lays it on the glass at a usual touch. The two
// words are what the material is at its back and at its front. The level of
// Front goes on across the keys, and the fingers lie about it.
//
// Everything of the hand is the device's own reading (`fingertip-hand.ts`), and
// how a finger is drawn is in `fingertip-touch.ts`.

import { INK, clamp, clipped, ground, handle, rule, text, type Box } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import {
  HOME,
  feelHand,
  fingertipAtRest,
  fingertipLayout,
  frontOfY,
  yOfFront,
  type FingertipState,
} from './fingertip-hand'
import { ellipse, fingertipReach, type PrintPlace } from './fingertip-print'
import { drawRest, drawTouch, drawWay, fingertipPress, xOfPlace } from './fingertip-touch'
import { levelFoot, meanOutShare } from './instrument-parts'

/** What each material is at the back of the surface and at its front. */
const ENDS = [
  ['Bottle', 'Reed'],
  ['Gut', 'Steel'],
  ['Oo', 'Ee'],
  ['Glass', 'Blade'],
  ['Wood', 'Metal'],
] as const
const BLACK = [1, 3, 6, 8, 10]

/** The keys, etched: the black ones from the back, a hair between the others, and the name of every C. */
function drawKeys(frame: DisplayFrame<FingertipState>, box: Box): void {
  const { ctx, colours, state } = frame
  const semitone = box.w / state.span / 12
  const from = Math.floor((state.middle - state.span / 2 - HOME) * 12) + 65
  const x = (key: number) => xOfPlace(HOME + (key - 65) / 12, state, box)
  ctx.fillStyle = colours.ink
  for (let key = from - 1; key < from + state.span * 12 + 2; key++) {
    const step = ((key % 12) + 12) % 12
    if (BLACK.includes(step)) {
      ctx.globalAlpha = 0.085
      ctx.fillRect(x(key) - 0.46 * semitone, box.y, 0.92 * semitone, 0.56 * box.h)
    }
    if (step === 0 || step === 5) {
      const edge = x(key) - 0.5 * semitone
      rule(ctx, edge, box.y, edge, box.y + box.h, {
        colour: colours.ink,
        alpha: step ? 0.07 : 0.15,
      })
    }
  }
  ctx.globalAlpha = 1
}

function nameKeys(frame: DisplayFrame<FingertipState>, box: Box): void {
  const { state } = frame
  for (let octave = 0; octave < 11; octave++) {
    const x = xOfPlace(HOME + octave - 5 + 7 / 12, state, box)
    if (x > box.x + 4 && x < box.x + box.w - 8)
      text(frame, `C${octave}`, x, box.y + box.h - 2, { align: 'center', alpha: 0.8 })
  }
}

function drawKnobs(frame: DisplayFrame<FingertipState>, box: Box, field: Box): void {
  const { ctx, colours } = frame
  const [front] = fingertipHandles(frame)
  rule(ctx, front.x, front.y, field.x + field.w, front.y, {
    colour: colours.ink,
    alpha: INK.grid,
    dash: [1.5, 3],
  })
  const [back, fore] = ENDS[Math.round(frame.value('material'))] ?? ENDS[1]
  text(frame, back, box.x + 1, box.y + 6, { alpha: 0.85 })
  text(frame, fore, box.x + 1, box.y + box.h - 2, { alpha: 0.85 })
  const at: PrintPlace = {
    x: front.x,
    y: front.y,
    reach: fingertipReach(fingertipPress(frame.value('press'))),
    lean: 0,
    roll: 0,
    material: 0,
    finger: 0,
  }
  ellipse(ctx, at, 1, frame.value('tip'))
  ctx.strokeStyle = colours.ink
  ctx.lineWidth = 1
  ctx.globalAlpha = INK.back
  ctx.stroke()
  ctx.globalAlpha = 1
  handle(frame, front.x, front.y, { hot: frame.hot === 'front', radius: 3 })
}

function fingertipHandles(view: DisplayView): [DisplayHandle] {
  const { knobs } = fingertipLayout(view)
  return [
    {
      key: 'front',
      name: 'Front',
      x: knobs.x + knobs.w / 2,
      y: yOfFront(view.value('front'), knobs),
      drag: (_x, y) => ({ front: frontOfY(y, knobs) }),
      // Over the same finger the wheel lays it on harder.
      wheel: (steps) => ({ press: clamp(view.value('press') + 0.04 * steps, 0, 1) }),
      reset: () => ({ front: view.spec('front')?.default ?? 0.27 }),
    },
  ]
}

const fingertip = plateDisplay<FingertipState>({
  place: 'window',
  columns: 2,
  params: ['material', 'front', 'press', 'tip', 'slide', 'ring', 'air'],
  live: { meters: true, signal: true, notes: true, fps: 60 },
  info: 'The glass from above, a fingerprint of light for each finger: wide is hard, low is near the front, the ridges are the material. A finger that slides leaves its way behind it, and one that is caught is an outline. Drag the point at the left for Front; turn the wheel over it for Press.',
  init: fingertipAtRest,
  draw(frame) {
    const { state } = frame
    ground(frame)
    feelHand(frame)
    const { knobs, field, foot } = fingertipLayout(frame)
    clipped(frame.ctx, { ...field, w: field.w + 2 }, () => {
      drawKeys(frame, field)
      drawRest(frame, field)
      const live = 1 - state.rest
      for (const one of state.left) drawTouch(frame, field, one, 1)
      const lying = [...state.touches].sort(
        (a, b) => Number(b.caught) - Number(a.caught) || a.press - b.press,
      )
      for (const touch of lying) drawWay(frame, field, touch.way, live)
      for (const touch of lying) drawTouch(frame, field, touch, 1)
      nameKeys(frame, field)
    })
    drawKnobs(frame, knobs, field)
    levelFoot(frame, foot, meanOutShare(state, frame, 1))
  },
  handles: (view) => fingertipHandles(view),
})

export const FINGERTIP_FACES: Readonly<Record<string, PlateFace>> = {
  fingertip: {
    display: fingertip,
    face: ['material', 'front', 'press', 'vibrato'],
    labels: {
      vibratoRate: 'Vib rate',
      vibratoDelay: 'Vib delay',
    },
    sections: [
      ['material', 'front', 'tip', 'air', 'body', 'ring', 'width', 'volume'],
      ['press', 'touch', 'swell', 'life', 'attack', 'release', 'hold', 'caughtLevel'],
      ['fingers', 'slide', 'settle', 'vibrato', 'vibratoRate', 'vibratoDelay'],
    ],
  },
}
