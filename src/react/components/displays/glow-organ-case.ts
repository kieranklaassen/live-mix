// The case of Glow Organ's display and what stands in it: a row of glass
// tubes, one for every tone, the low ones long and the high ones short, as an
// organ's front has them; the arches of light between two keys that rub; and
// the keys at their feet, each under its own tube.

import { type Box } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import { shine } from './glow-organ-lamps'

type Paint = Pick<DisplayFrame, 'ctx' | 'colours'>

/** The highest tube, B7: two octaves over the highest key a hand is likely to play. */
export const GLOW_TOP = 107
/** Black keys, by their place in the octave. */
const BLACK = [1, 3, 6, 8, 10]
const isBlack = (key: number): boolean => BLACK.includes(((key % 12) + 12) % 12)
/** An octave up, a tube is this much shorter: far less than a pipe would be, so the high ones are still seen. */
const SHORTER = 0.2
/** How a sum of gains is read as light: it closes on full, as a lamp does. */
const BRIGHT = 1.8

export interface GlowLayout {
  /** The dark case, from its highest point down to under the keys. */
  shell: Box
  /** The lowest tube, and how many stand here. */
  from: number
  count: number
  /** From one tube to the next, and how thick one is. */
  pitch: number
  thick: number
  /** Where the tubes stand, and how long the lowest is. */
  foot: number
  longest: number
  /** The keys. */
  keys: Box
  /** The level that comes out. */
  bar: Box
}

export function glowLayout(view: Pick<DisplayView, 'width' | 'height'>, lower: number): GlowLayout {
  const shell = { x: 4, y: 5, w: view.width - 8, h: view.height - 17 }
  const from = lower > 0 ? 24 : 36
  const count = GLOW_TOP - from + 1
  const side = view.width < 160 ? 3 : 5
  const pitch = (shell.w - 2 * side) / count
  const keys = { x: shell.x + side, y: shell.y + shell.h - 12, w: shell.w - 2 * side, h: 9 }
  const foot = keys.y - 3
  return {
    shell,
    from,
    count,
    pitch,
    thick: Math.max(1.3, pitch * 0.7),
    foot,
    longest: foot - shell.y - 5,
    keys,
    bar: { x: shell.x, y: view.height - 8, w: shell.w, h: 4 },
  }
}

export const tubeX = (key: number, at: GlowLayout): number =>
  at.keys.x + (key - at.from + 0.5) * at.pitch
export const tubeLength = (key: number, at: GlowLayout): number =>
  at.longest * 2 ** ((-SHORTER * (key - at.from)) / 12)
/** How far up its tube a tone's light stands, 0..1, and the tone's gain read back from it. */
export const lightOf = (gain: number): number => 1 - Math.exp(-BRIGHT * Math.max(0, gain))
export const gainOfLight = (light: number): number =>
  -Math.log(1 - Math.min(0.995, Math.max(0, light))) / BRIGHT

/** The case: straight sides, and a top that follows the tubes down. */
export function drawCase({ ctx, colours }: Paint, at: GlowLayout): void {
  const { shell } = at
  const round = 3
  const right = shell.x + shell.w
  const under = shell.y + shell.h
  const top = (x: number): number => {
    const key = at.from + (x - at.keys.x) / at.pitch - 0.5
    return at.foot - tubeLength(Math.max(at.from - 1, key), at) - 4.5
  }
  ctx.beginPath()
  ctx.moveTo(shell.x, under - round)
  ctx.lineTo(shell.x, top(shell.x) + round)
  ctx.quadraticCurveTo(shell.x, top(shell.x), shell.x + round, top(shell.x + round))
  for (let x = shell.x + round + 4; x < right - round; x += 6) ctx.lineTo(x, top(x))
  ctx.lineTo(right - round, top(right - round))
  ctx.quadraticCurveTo(right, top(right), right, top(right) + round)
  ctx.lineTo(right, under - round)
  ctx.quadraticCurveTo(right, under, right - round, under)
  ctx.lineTo(shell.x + round, under)
  ctx.quadraticCurveTo(shell.x, under, shell.x, under - round)
  ctx.closePath()
  ctx.fillStyle = colours.ink
  ctx.fill()
}

/** The tubes as they stand dark: those of the black keys a little further back. */
export function drawTubes({ ctx, colours }: Paint, at: GlowLayout): void {
  ctx.strokeStyle = colours.plate
  ctx.lineWidth = at.thick
  ctx.lineCap = 'round'
  const half = at.thick / 2
  for (const black of [false, true]) {
    ctx.beginPath()
    for (let key = at.from; key <= GLOW_TOP; key++) {
      if (isBlack(key) !== black) continue
      ctx.moveTo(tubeX(key, at), at.foot - half)
      ctx.lineTo(tubeX(key, at), at.foot - tubeLength(key, at) + half)
    }
    ctx.globalAlpha = black ? 0.2 : 0.36
    ctx.stroke()
  }
  ctx.globalAlpha = 1
}

/** The arch of light between two keys that rub, so high. */
export function drawArch(
  { ctx, colours }: Paint,
  at: GlowLayout,
  low: number,
  high: number,
  height: number,
): void {
  if (height < 0.4) return
  const left = tubeX(low, at)
  const right = tubeX(high, at)
  const middle = (left + right) / 2
  const arch = (rise: number): void => {
    const top = at.foot - rise
    ctx.beginPath()
    ctx.moveTo(left, at.foot)
    // Two leaning sides that meet in a point, as a church window's do.
    ctx.quadraticCurveTo(left + (middle - left) * 0.12, at.foot - rise * 0.72, middle, top)
    ctx.quadraticCurveTo(right - (right - middle) * 0.12, at.foot - rise * 0.72, right, at.foot)
    ctx.closePath()
  }
  ctx.fillStyle = colours.plate
  for (const [share, alpha] of [
    [1, 0.42],
    [0.74, 0.34],
    [0.46, 0.4],
  ] as const) {
    arch(height * share)
    ctx.globalAlpha = alpha
    ctx.fill()
  }
  arch(height)
  ctx.globalAlpha = 0.9
  ctx.strokeStyle = colours.plate
  ctx.lineWidth = 1
  ctx.stroke()
  ctx.globalAlpha = 1
}

/** The keys, each under its tube; the low ones the other way round where they play a bass. */
export function drawKeys(
  paint: Paint,
  at: GlowLayout,
  down: ReadonlyMap<number, number>,
  lower: number,
): void {
  const { ctx, colours } = paint
  const { keys, pitch, from } = at
  const fill = (colour: string, alpha: number, x: number, w: number, top = 0, h = keys.h): void => {
    ctx.globalAlpha = alpha
    ctx.fillStyle = colour
    ctx.fillRect(x, keys.y + top, w, h)
  }
  /** A key that is down, lit by how hard it was taken. */
  const press = (touch: number, x: number, w: number, h = keys.h): void =>
    shine(paint, 0.35 + 0.65 * touch, (colour, alpha) => fill(colour, alpha, x, w, 0, h))
  const pressed = [...down].filter(([key]) => key >= from && key <= GLOW_TOP)
  if (pitch < 2.4) {
    // Too narrow for keys: a rail cut at every C, and what is down on it.
    for (let c = from; c <= GLOW_TOP; c += 12)
      fill(colours.plate, 0.8, tubeX(c, at) - pitch / 2, 12 * pitch - 1, 3, keys.h - 3)
    for (const [key, touch] of pressed) press(touch, tubeX(key, at) - 1.2, 2.4)
    ctx.globalAlpha = 1
    return
  }
  const short = keys.h * 0.6
  const split = lower > 0 ? 48 : from
  const splitX = tubeX(split, at) - pitch / 2
  fill(colours.plate, 0.92, splitX, keys.x + keys.w - splitX)
  if (split > from) fill(colours.plate, 0.42, keys.x, splitX - keys.x - 1.5)
  // The white keys that are down, under the black ones; each reaches under its neighbours to the next gap.
  for (const [key, touch] of pressed) {
    if (isBlack(key)) continue
    const left = isBlack(key - 1) ? 1 : 0.5
    const right = isBlack(key + 1) ? 1 : 0.5
    const x = tubeX(key, at) - left * pitch
    fill(colours.ink, 0.6, x, (left + right) * pitch)
    press(touch, x, (left + right) * pitch)
  }
  for (let key = from; key <= GLOW_TOP; key++) {
    const x = tubeX(key, at)
    const wide = pitch * 0.82
    if (isBlack(key)) {
      fill(colours.ink, 1, x - 0.35, 0.7, short, keys.h - short)
      fill(key < split ? colours.plate : colours.ink, 1, x - wide / 2, wide, 0, short)
      const touch = down.get(key)
      if (touch !== undefined) {
        fill(colours.ink, 1, x - wide / 2, wide, 0, short)
        press(touch, x - wide / 2, wide, short)
      }
    } else if (!isBlack(key - 1) && key > from) fill(colours.ink, 1, x - pitch / 2 - 0.35, 0.7)
  }
  ctx.globalAlpha = 1
}
