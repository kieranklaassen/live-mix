// The dark on the displays of the bowed instruments: the board, the holes, the
// stick, and the shade of a hand. A plate has three colours. Where its ink is
// dark, the ink is what is dark on it. Where the ink is light, the dark is the
// plate's own colour laid over itself, as varnish is, until little light comes
// back: a violet instrument has violet shadows.

import { type DisplayColours } from '../plate-display'

type Rgb = readonly [number, number, number]

/** A colour as the canvas is given it, in 0..1; null for one that is only a name. */
export function rgbOf(colour: string): Rgb | null {
  const hex = /^#([0-9a-f]{2})([0-9a-f]{2})([0-9a-f]{2})/i.exec(colour)
  if (hex) return [1, 2, 3].map((n) => parseInt(hex[n], 16) / 255) as unknown as Rgb
  const said = /^(rgba?|color)\(([^)]*)\)/i.exec(colour)
  if (!said) return null
  const parts = (said[2].match(/-?[\d.]+(?:e-?\d+)?/g) ?? []).map(Number)
  if (parts.length < 3 || !parts.slice(0, 3).every(Number.isFinite)) return null
  const most = said[1].toLowerCase() === 'color' ? 1 : 255
  return [parts[0] / most, parts[1] / most, parts[2] / most]
}

const light = ([r, g, b]: Rgb): number => 0.2126 * r ** 2.2 + 0.7152 * g ** 2.2 + 0.0722 * b ** 2.2

/** The pair asked about last and its answer, for a frame asks a hundred times about one plate. */
let known = { ink: '', plate: '', light: false }

/** Whether a plate's words are lighter than the plate they stand on. */
export function inkIsLight({ ink, plate }: Pick<DisplayColours, 'ink' | 'plate'>): boolean {
  if (ink !== known.ink || plate !== known.plate) {
    const [a, b] = [rgbOf(ink), rgbOf(plate)]
    known = { ink, plate, light: a !== null && b !== null && light(a) > light(b) }
  }
  return known.light
}

interface Paint {
  ctx: CanvasRenderingContext2D
  colours: DisplayColours
}

/** How often the plate's colour is laid over itself. */
const COATS = 3

/** Darkens what the path that was just drawn holds, or its line; `much` is how dark, 0..1. */
export function shade({ ctx, colours }: Paint, much: number, line = false): void {
  const put = () => (line ? ctx.stroke() : ctx.fill())
  const colour = (value: string) => {
    if (line) ctx.strokeStyle = value
    else ctx.fillStyle = value
  }
  if (!inkIsLight(colours)) {
    colour(colours.ink)
    ctx.globalAlpha = much
    put()
  } else {
    colour(colours.plate)
    // What is all dark lets nothing through that lies under it.
    if (much > 0.8) {
      ctx.globalAlpha = much
      put()
    }
    ctx.globalCompositeOperation = 'multiply'
    ctx.globalAlpha = much > 0.8 ? much : 1 - (1 - much) ** (1 / COATS)
    for (let coat = 0; coat < COATS; coat++) put()
    ctx.globalCompositeOperation = 'source-over'
  }
  ctx.globalAlpha = 1
}
