// The light of Glow Organ's display: what its lamps burn in, the light in one
// tube as each tab's glass shows it, and the sparks of the contacts.

import { dot, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { GLOW_TOP, tubeLength, tubeX, type GlowLayout } from './glow-organ-case'
import { GLOW_TABS } from './glow-organ-law'

type Paint = Pick<DisplayFrame, 'ctx' | 'colours'>

/** Rings of light round a lit tube, from the widest in: how wide, over the tube, and how strong. */
const HALO = [
  [13, 0.06],
  [7.5, 0.1],
  [3, 0.2],
] as const
/** A light is no thinner than this, however close the tubes stand. */
const LEAST = 2.2

/**
 * Lay light, so strong. The case is dark, and what burns in it is the plate's
 * own colour and twice the accent, added as lights are: a deep red and a green
 * that would lie dark on it as paint give a warm white together. `draw` paints
 * once in the colour and strength it is handed.
 */
export function shine(
  { ctx, colours }: Paint,
  strength: number,
  draw: (colour: string, alpha: number) => void,
): void {
  ctx.globalCompositeOperation = 'lighter'
  draw(colours.plate, Math.min(1, strength))
  draw(colours.accent, Math.min(1, 2 * strength))
  if (strength > 0.5) draw(colours.accent, Math.min(1, 2 * strength - 1))
  ctx.globalCompositeOperation = 'source-over'
}

export interface GlowLook {
  tab: number
  /** Whether it burns; else the tube is only filled with the plate's colour, as a picture of what a key would do. */
  burns: boolean
  /** How strongly the light is laid, and how far it spreads round its tube: 0 for none. */
  strength?: number
  halo?: number
  /** How far it leans out of the middle of its tube, in pixels. */
  sway?: number
}

/**
 * The light in one tube, `height` of it up from the foot. The tab is the glass
 * it is seen through: Soft lets it spread, Hollow leaves its two walls, Reed
 * cuts it across, Bright draws it to a wire, Full is all of it.
 */
export function drawLight(
  paint: Paint,
  at: GlowLayout,
  key: number,
  height: number,
  { tab, burns, strength = 1, halo = 0, sway = 0 }: GlowLook,
): void {
  const { ctx, colours } = paint
  const { foot } = at
  const thick = Math.max(LEAST, at.thick)
  const x = tubeX(key, at) + sway
  const rise = height * tubeLength(key, at)
  if (rise < 0.6 || key < at.from || key > GLOW_TOP) return
  const style = GLOW_TABS[tab].name
  const low = foot - thick / 2
  const high = Math.min(low - 0.1, foot - rise + thick / 2)
  const column = (width: number, colour: string, alpha: number): void => {
    ctx.strokeStyle = colour
    ctx.lineWidth = width
    ctx.globalAlpha = alpha
    ctx.beginPath()
    ctx.moveTo(x, low)
    ctx.lineTo(x, high)
    ctx.stroke()
  }
  const lay = (width: number, alpha: number): void => {
    if (burns) shine(paint, alpha * strength, (colour, much) => column(width, colour, much))
    else column(width, colours.plate, alpha * strength)
  }
  ctx.lineCap = 'round'
  const spread = style === 'Soft' ? 1.9 : style === 'Bright' ? 0.7 : 1
  if (halo > 0)
    for (const [wide, alpha] of HALO)
      lay(thick + wide * spread * (0.4 + 0.6 * height), alpha * halo)
  if (style === 'Reed') {
    lay(thick, 0.35)
    ctx.lineCap = 'butt'
    ctx.setLineDash([1.8, 1.1])
    lay(thick, 1)
    ctx.setLineDash([])
  } else if (style === 'Bright') {
    lay(thick, 0.3)
    lay(thick * 0.45, 1)
  } else {
    lay(thick, style === 'Soft' ? 0.55 : 1)
    // A wall is a third of the tube where it is thin, and never less than can be seen.
    if (style === 'Hollow' && rise > 2 * thick)
      column(thick - 2 * Math.max(0.6, thick * 0.24), colours.ink, (burns ? 0.6 : 0.35) * strength)
  }
  ctx.globalAlpha = 1
}

/**
 * The contact of a key, a point of light at the foot of its tube for as long
 * as the key is down, larger with Click; and as it closes or opens, the spark
 * it throws, gone in a tenth of a second.
 */
export function drawContact(
  paint: Paint,
  at: GlowLayout,
  key: number,
  age: number,
  held: boolean,
  click: number,
): void {
  if (key < at.from || key > GLOW_TOP) return
  const x = tubeX(key, at)
  const left = Math.max(0, 1 - age / 0.13) * click
  const { ctx } = paint
  if (held || left > 0)
    shine(paint, held ? 1 : Math.min(1, 0.3 + left), (colour, alpha) =>
      dot(ctx, x, at.foot + 1, 0.7 + 0.9 * click + left, colour, { alpha }),
    )
  if (left <= 0) return
  const reach = 2 + 8 * left
  ctx.lineWidth = 0.9
  ctx.beginPath()
  for (const [dx, dy] of SPARK) {
    ctx.moveTo(x + dx * reach * 0.45, at.foot + dy * reach * 0.45)
    ctx.lineTo(x + dx * reach, at.foot + dy * reach)
  }
  shine(paint, 0.4 + 0.6 * left, (colour, alpha) => {
    ctx.strokeStyle = colour
    ctx.globalAlpha = alpha
    ctx.stroke()
  })
  ctx.globalAlpha = 1
}

/** Which way the four rays of a spark go. */
const SPARK: readonly Point[] = [
  [-1, -0.35],
  [1, -0.35],
  [-0.7, -0.9],
  [0.7, -0.9],
]
