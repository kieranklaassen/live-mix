// The display of a bowed instrument: the string under the bow, slowed until
// the eye can follow it. It is one display for the whole family, and each
// member hands it its own measures (`bowed-sizes.ts`).
//
// A bowed string does not look as it sounds. It is two straight lines with one
// corner between them, and the corner runs round it once in every period: out
// to the finger, back to the bridge, and each time it passes the hair the
// string lets go and is caught again. Here it is a light that does so once in
// a second or so. The string's shape is the device's own, read off the string
// itself (`solo-cello-law.ts`), so a bow too light for its place shows two or
// three corners, one too heavy a ragged one, and a plucked string two that
// part and meet.
//
// The hair goes by just as fast as the picture has slowed the string
// (`solo-cello-hands.ts`). The finger lies where it stops the string, rolls
// and slides. The strings nobody plays swing in the partial they share with
// the note, and the grain of the wood lights up strip by strip with the
// resonances it answers with (`solo-cello-wood.ts`).

import { clamp, clipped, ground, handle, lerp, text, type Point } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayView,
  type PlateDisplay,
} from '../plate-display'
import { drawBody, drawScroll, drawTail } from './bowed-body'
import { shade } from './bowed-paint'
import { type BowedSize, type Corner } from './bowed-sizes'
import { levelFoot, meanOutShare, pitchName } from './instrument-parts'
import { drawBow, drawDust, drawFinger } from './solo-cello-hands'
import { bowStands, placeOf } from './solo-cello-law'
import { TOUCHES, bowedAtRest, feelCello, type CelloState } from './solo-cello-play'
import { drawBead, drawString, stringPlace } from './solo-cello-strings'
import {
  bowedView,
  type CelloView,
  drawBoard,
  drawBridge,
  drawHoles,
  drawWood,
  muteAt,
  muteOfX,
} from './solo-cello-wood'

const PLUCKED = 4
/** The size of its words, in pixels. */
const TYPE = 11
/** Under this width its words stand over the instrument. */
const NARROW = 150
/** Over this width two of its words fit beside each other. */
const ROOM_FOR_TWO = 115
/** The room a handle keeps to the edge of the window. */
const EDGE = 5
/** How much varnish lies on each of the three woods: warm, clear and dark. */
const VARNISH = [0.8, 0.35, 1] as const

const plucks = (view: DisplayView): boolean => Math.round(view.value('stroke')) === PLUCKED

/** The nearest point to a height on a line across the strings that a finger can still take hold of. */
function within(view: CelloView, x: number, y: number): Point {
  const { window } = view
  const [start, end] = [view.onWindow([x, 0]), view.onWindow([x, 1])]
  let [from, to] = [-Infinity, Infinity]
  for (const [n, low, long] of [
    [0, window.x, window.w],
    [1, window.y, window.h],
  ] as const) {
    const way = end[n] - start[n]
    if (Math.abs(way) < 1e-6) continue
    const ends = [low + EDGE - start[n], low + long - EDGE - start[n]].map((far) => far / way)
    from = Math.max(from, Math.min(...ends))
    to = Math.min(to, Math.max(...ends))
  }
  return [x, from < to ? clamp(y, from, to) : y]
}

function handlesOf(frame: DisplayView, of: BowedSize): [DisplayHandle, DisplayHandle] {
  const view = bowedView(frame, of)
  const plucked = plucks(frame)
  const bowX = view.x(bowStands(frame.value('place'), plucked, of))
  // Not nearer to the edge than a finger that takes hold of it needs.
  const up = of.grip === null ? 0 : Math.min(of.grip, view.y(0, 0) - view.field.y - 8)
  const grip = within(view, bowX, of.grip === null ? view.field.y + 8 : view.y(0, 0) - up)
  const [x, y] = view.onWindow(grip)
  const mute = view.onWindow(muteAt(view, frame.value('mute')))
  const across = (px: number, py: number) => view.ofWindow([px, py])[0]
  return [
    {
      key: 'bow',
      name: plucked ? 'Plucking place' : 'Bow place',
      x,
      y,
      drag: (px, py) => ({
        place: placeOf(
          Math.max(1e-3, view.along(Math.min(across(px, py), view.x(0) - 1))),
          plucked,
          of,
        ),
      }),
      // Over the bow the wheel leans on it.
      wheel: (steps) => ({ press: clamp(frame.value('press') + 0.04 * steps, 0, 1) }),
      reset: () => ({ place: frame.spec('place')?.default ?? 0.4 }),
    },
    {
      key: 'mute',
      name: 'Mute',
      x: mute[0],
      y: mute[1],
      drag: (px, py) => ({ mute: muteOfX(view, across(px, py)) }),
      reset: () => ({ mute: 0 }),
    },
  ]
}

/** The note that sounds and the string it is on; at rest, the string and the touch that are asked for. */
function drawWords(frame: DisplayFrame<CelloState>, of: BowedSize): void {
  const { state, colours } = frame
  const { window } = bowedView(frame, of)
  const live = state.rest < 0.5
  const asked = Math.round(frame.value('string')) - 1
  const string = live ? state.newest : asked
  const write = (words: string, corner: Corner) => {
    const right = corner.endsWith('r')
    const x = right ? window.x + window.w - 4 : window.x + 4
    const y = corner.startsWith('t') ? window.y + TYPE + 1 : window.y + window.h - 4
    const style = { size: TYPE, align: right ? 'right' : 'left', alpha: 0.94 } as const
    if (window.w < NARROW) {
      // Where there is no room beside the wood and the bow, on a patch of dark.
      const wide = 5.4 * words.length
      frame.ctx.beginPath()
      frame.ctx.rect(right ? x - wide - 2 : x - 4, y - TYPE, wide + 6, TYPE + 4)
      shade(frame, 0.62)
    }
    text(frame, words, x, y, { ...style, colour: colours.accent })
  }
  if (live) write(pitchName(state.strings[state.newest].hz), of.words[0])
  // At rest it says so when the finger will only touch.
  else if (Math.round(frame.value('leftHand')) === TOUCHES && window.w > ROOM_FOR_TWO)
    write('Harmonics', of.words[0])
  write(string >= 0 ? `${of.letters[string]} string` : 'Any string', of.words[1])
}

/** All of it, on a canvas that is turned to how the instrument lies. */
function drawInstrument(frame: DisplayFrame<CelloState>, of: BowedSize, plucked: boolean): void {
  const { ctx, state } = frame
  const view = bowedView(frame, of)
  const varnish = VARNISH[Math.round(frame.value('wood'))] ?? VARNISH[0]
  const wood = () => drawWood(frame, view, state.wood, state.sway, varnish)
  if (of.body) drawBody(frame, view, of.body, state.wood[0], wood)
  else wood()
  drawHoles(frame, view)
  if (of.body) drawTail(frame, view, of.body)
  drawBoard(frame, view)
  if (of.body?.scroll) drawScroll(frame, view)
  // The strings that only ring along first, and the one that is played last.
  const order = [0, 1, 2, 3].sort(
    (a, b) =>
      Number(state.strings[a].own) - Number(state.strings[b].own) ||
      Number(a === state.newest) - Number(b === state.newest),
  )
  for (const n of order) drawString(frame, view, state, n)
  for (const n of [0, 1, 2, 3]) {
    const one = state.strings[n]
    const finger = (along: number, light: number) =>
      drawFinger(
        frame,
        [view.x(along), view.y(along, view.off(n))],
        of.hands * (0.62 + 0.5 * view.size(along)),
        one.roll,
        one.finger,
        light,
      )
    finger(one.lay, one.light)
    if (one.touch > 0) finger(one.touch, 1)
  }
  drawBridge(frame, view, state.gives * of.hands, frame.value('mute'))
  const newest = state.strings[state.newest]
  const lively = 1 - state.rest
  const stands = lerp(bowStands(frame.value('place'), plucked, of), state.stands, lively)
  const off = lerp(0, view.off(state.newest), lively)
  const at: Point = [view.x(stands), view.y(stands, off)]
  if (plucked)
    drawFinger(
      frame,
      [at[0], at[1] + state.pluck * 7 * of.hands],
      0.95 * of.hands,
      state.pluck * 0.8 - 0.3,
      0.55 + 0.4 * state.pluck,
    )
  else
    drawBow(frame, view, {
      x: at[0],
      y: at[1],
      heavy: state.heavy,
      there: state.there,
      gone: state.gone,
      hair: state.hair,
      lean: 0.045 + 0.012 * (state.roll - 1.5),
      rosin: frame.value('rosin'),
    })
  if (!plucked && newest.wide > 0.3) stringPlace(frame, view, state)
  for (const n of order) drawBead(frame, view, state, n)
  drawDust(frame, state.dust)
  ctx.globalAlpha = 1
}

export interface Said {
  /** What the info view says of it. */
  info: string
  /** The parameters it reads beyond those all of them have. */
  reads?: readonly string[]
}

export function bowedDisplay(of: BowedSize, { info, reads = [] }: Said): PlateDisplay {
  return plateDisplay<CelloState>({
    place: 'window',
    columns: 2,
    params: ['stroke', 'press', 'place', 'string', 'rosin', 'body', 'mute', ...reads],
    live: { meters: true, signal: true, notes: true, fps: 60 },
    info,
    init: () => bowedAtRest(of),
    draw(frame) {
      const { ctx, state } = frame
      ground(frame)
      const view = bowedView(frame, of)
      const plucked = plucks(frame)
      feelCello(frame, view, plucked)
      clipped(ctx, view.window, () => {
        ctx.save()
        view.turn(ctx)
        drawInstrument(frame, of, plucked)
        ctx.restore()
        drawWords(frame, of)
      })
      for (const { key, x, y } of handlesOf(frame, of))
        handle(frame, x, y, { hot: frame.hot === key, radius: 3 })
      levelFoot(frame, view.foot, meanOutShare(state, frame, 1))
    },
    handles: (view) => handlesOf(view, of),
  })
}

/** The knobs of the family, as its plates show them. */
export const BOWED_KNOBS = {
  face: ['stroke', 'press', 'place', 'vibrato'],
  labels: {
    strokeRate: 'Rate',
    speed: 'Speed',
    place: 'Place',
    vibratoRate: 'Vib rate',
    vibratoDelay: 'Vib delay',
    sympathy: 'Open str',
    hand: 'Human',
  },
  sections: [
    ['stroke', 'press', 'speed', 'place', 'strokeRate', 'attack', 'release', 'swell'],
    ['leftHand', 'slide', 'string', 'hand', 'vibrato', 'vibratoRate', 'vibratoDelay'],
    ['rosin', 'touch', 'sympathy', 'wolf', 'body', 'mute', 'room', 'volume'],
  ],
} as const

/** The same for those that come in three woods. */
export const WOODED_KNOBS = {
  ...BOWED_KNOBS,
  sections: [
    ...BOWED_KNOBS.sections.slice(0, 2),
    ['wood', 'body', 'sympathy', 'wolf', 'rosin', 'touch', 'mute', 'room', 'volume'],
  ],
} as const
