// What a finger is on the glass of Fingertip's display: the light and the
// ridges where it lies, the way it came, the grains about it, and the outline
// it has while the sostenuto holds it. And what the glass shows while nobody
// plays: the finger the knobs would make, having slid down from a key where an
// older print still rings out.

import { clamp, dice, dot, trace, type Box, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import {
  TRAIL_SEC,
  printLeft,
  yOfFront,
  type FingertipState,
  type Step,
  type Touch,
} from './fingertip-hand'
import {
  drawHaze,
  drawRidges,
  ellipse,
  fingertipBreadth,
  fingertipReach,
  type PrintPlace,
} from './fingertip-print'

/** How hard a key is struck when nothing is said about it (`kUsualKey`). */
const USUAL_KEY = 0.72

/** The pressure of a finger that has reached all of it, from the knobs and how hard its key was struck: the device's own. */
export function fingertipPress(knob: number, touch = 0, gain = USUAL_KEY): number {
  const struck = USUAL_KEY * (gain / USUAL_KEY) ** (touch * (0.7 + 0.6 * touch))
  const press = struck * (0.3 + 1.07 * knob)
  return press / (1 + press ** 4) ** 0.25
}

/** Where a pitch stands on the keys in view. */
export const xOfPlace = (place: number, state: FingertipState, box: Box): number =>
  box.x + box.w * (0.5 + (place - state.middle) / state.span)

/** Prints are drawn smaller on a narrow glass, where the keys are. */
const sizeOn = (box: Box): number => clamp(box.w / 155, 0.62, 1)

/** The way a finger came: its ridges drawn out along the glass, and the warmth between them. */
export function drawWay(
  frame: DisplayFrame<FingertipState>,
  box: Box,
  way: readonly Step[],
  share: number,
): void {
  const { ctx, colours, now, state } = frame
  // A finger that shakes or settles stays where it is; a way is longer than its own flesh.
  const far = (of: (step: Step) => number) => Math.max(...way.map(of)) - Math.min(...way.map(of))
  const gone = clamp((far((step) => step.place) + far((step) => step.front) - 0.12) / 0.2, 0, 1)
  if (way.length < 3 || gone === 0) return
  const tip = frame.value('tip')
  const at = way.map((step): Point => [xOfPlace(step.place, state, box), yOfFront(step.front, box)])
  const across = way.map((_, n): Point => {
    const [a, b] = [at[Math.max(0, n - 1)], at[Math.min(at.length - 1, n + 1)]]
    const long = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1
    return [-(b[1] - a[1]) / long, (b[0] - a[0]) / long]
  })
  ctx.lineCap = 'butt'
  for (let n = 1; n < way.length; n++) {
    const old = clamp((now - way[n].at) / TRAIL_SEC, 0, 1)
    // The far end of a way is where the finger had not yet its weight, and is the first to go.
    const near = 0.25 + 0.75 * (n / (way.length - 1))
    const fades = share * gone * near * (1 - old) ** 1.6
    if (fades < 0.02) continue
    const reach =
      sizeOn(box) * fingertipReach(way[n].press) * (1 - 0.35 * old) * Math.min(1, 0.45 + n / 9)
    const side =
      Math.abs(across[n][1]) * reach + Math.abs(across[n][0]) * fingertipBreadth(reach, tip)
    trace(ctx, [at[n - 1], at[n]], {
      colour: colours.accent,
      width: 1.5 * side,
      alpha: 0.12 * fades,
    })
    ctx.lineWidth = 0.8
    ctx.strokeStyle = colours.accent
    ctx.globalAlpha = 0.5 * fades
    ctx.beginPath()
    for (let ridge = -3; ridge <= 3; ridge++) {
      const off = (ridge / 3.6) * side
      ctx.moveTo(at[n - 1][0] + across[n - 1][0] * off, at[n - 1][1] + across[n - 1][1] * off)
      ctx.lineTo(at[n][0] + across[n][0] * off, at[n][1] + across[n][1] * off)
    }
    ctx.stroke()
  }
  ctx.globalAlpha = 1
}

/** Breath, rosin and wet: fine grains about a finger that go outwards as it sounds. */
function drawGrain(frame: DisplayFrame<FingertipState>, at: PrintPlace, share: number): void {
  const grains = Math.round(16 * frame.value('air'))
  for (let n = 0; n < grains; n++) {
    const seed = 31 * at.finger + n
    const life = (dice(seed, 1) + frame.now * (0.18 + 0.2 * dice(seed, 2))) % 1
    const angle = 2 * Math.PI * dice(seed, 3)
    const far = at.reach * (0.85 + 0.75 * life)
    dot(
      frame.ctx,
      at.x + 0.85 * far * Math.cos(angle),
      at.y + far * Math.sin(angle),
      0.55,
      frame.colours.accent,
      { alpha: 0.75 * share * Math.sin(Math.PI * life) },
    )
  }
}

export function drawTouch(
  frame: DisplayFrame<FingertipState>,
  box: Box,
  touch: Touch,
  share: number,
): void {
  const { ctx, colours, state } = frame
  const tip = frame.value('tip')
  const stays = printLeft(touch, frame.value('ring')) * share
  if (stays < 0.03) return
  const off = touch.place - touch.calm
  const at: PrintPlace = {
    x: 0,
    y: 0,
    reach: fingertipReach(Math.max(touch.most, touch.press)),
    lean: clamp(9 * off, -0.5, 0.5),
    roll: clamp(14 * off, -1, 1),
    material: touch.material,
    finger: touch.finger,
  }
  const light = clamp(1.35 * touch.press, 0, 1) * share
  const size = sizeOn(box)
  ctx.save()
  ctx.translate(xOfPlace(touch.place, state, box), yOfFront(touch.front, box))
  ctx.scale(size, size)
  if (touch.caught) {
    ctx.fillStyle = colours.plate
    ctx.globalAlpha = 0.55 * share
    ellipse(ctx, at, 1, tip)
    ctx.fill()
    ctx.strokeStyle = colours.ink
    ctx.lineWidth = 1.25
    ctx.globalAlpha = 0.9 * share
    ctx.stroke()
    ctx.globalAlpha = 1
    drawRidges(
      ctx,
      { ...at, reach: at.reach * 0.86 },
      { colour: colours.ink, alpha: 0.6 * share, tip },
    )
    ctx.restore()
    return
  }
  // The finger on top covers the one under it.
  ctx.fillStyle = colours.plate
  ctx.globalAlpha = 0.5 * light
  ellipse(ctx, at, 0.95, tip)
  ctx.fill()
  drawHaze(frame, at, { colour: colours.accent, alpha: 0.42 * light, tip })
  drawGrain(frame, at, light)
  drawRidges(ctx, at, {
    colour: colours.accent,
    alpha: stays * (0.45 + 0.55 * light),
    tip,
  })
  // Where it presses hardest the light is white.
  drawRidges(
    ctx,
    { ...at, reach: 0.72 * at.reach },
    { colour: colours.ink, alpha: 0.5 * light, tip },
  )
  ctx.restore()
}

/** What the knobs would draw: a finger that has slid down a sixth, and the print it left before. */
export function drawRest(frame: DisplayFrame<FingertipState>, box: Box): void {
  const { state, now } = frame
  const share = 0.8 * state.rest
  if (share < 0.02) return
  const front = frame.value('front')
  const press = fingertipPress(frame.value('press'))
  const slide = clamp(frame.value('slide'), 0.02, 4)
  const [from, to] = [state.middle + 0.62, state.middle - 0.12]
  const way: Step[] = []
  for (let n = 0; n <= 14; n++) {
    const t = n / 14
    const gone = t * t * t * (10 - 15 * t + 6 * t * t)
    way.push({ at: now - 0.12 - (1 - t) * slide, place: from + (to - from) * gone, front, press })
  }
  const finger: Touch = {
    ...state.touches[1],
    sounds: true,
    place: to,
    calm: to + 0.012,
    front,
    press,
    most: press,
    caught: false,
    material: Math.round(frame.value('material')),
    gone: 0,
    way,
  }
  drawTouch(
    frame,
    box,
    { ...finger, finger: 4, place: from + 0.3, calm: from + 0.3, press: 0, gone: 0.4 },
    share,
  )
  drawWay(frame, box, way, share)
  drawTouch(frame, box, finger, share)
}
