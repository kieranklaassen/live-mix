// One reel of the Two Echoes display: the tape as it is wound, what is on it,
// and how it is drawn.

import { INK, clamp, dice, dot, follow, gainToDb, trace, type Point } from '../display-kit'
import { type DisplayFrame, type DisplayLevel } from '../plate-display'
import { swayAt, wornTo, type Machine } from './two-echoes-law'

/** Places kept in one turn, and turns kept. */
export const SLOTS = 120
export const TURNS = 6

export interface Reel {
  /** The way the tape has gone, in turns. */
  along: number
  /** What was recorded at each place, linear, the newest at `along`. */
  tape: Float32Array
  last: number
  /** How wide the sound is at each place of the winding on this frame, and how far the tape sways, in pixels. */
  width: Float32Array
  sway: Float32Array
}
export const newReel = (): Reel => ({
  along: 0,
  tape: new Float32Array(SLOTS * TURNS),
  last: 0,
  width: new Float32Array(SLOTS * TURNS + 1),
  sway: new Float32Array(SLOTS * TURNS + 1),
})

const SIZE = SLOTS * TURNS
/** What is on the tape `back` slots behind the record head. */
export const tapeAt = (reel: Reel, back: number): number =>
  reel.tape[(((Math.floor(reel.along * SLOTS) - 1 - back) % SIZE) + SIZE) % SIZE]

/** The highest sample of the window between two times before now, in seconds. */
function peakIn(level: DisplayLevel, from: number, to: number, rate: number): number {
  const { wave } = level
  const end = wave.length
  const first = clamp(Math.floor(end - from * rate), 0, end - 1)
  const last = clamp(Math.ceil(end - to * rate), first + 1, end)
  let peak = 0
  for (let n = first; n < last; n++) peak = Math.max(peak, Math.abs(wave[n]))
  return Number.isFinite(peak) ? peak : 0
}

/** How quickly a kept level gives way, in seconds: over one wave of a low note. */
const FALL_SEC = 0.022

/**
 * Pull the tape on by a frame and record on it: the sound of the frame, laid
 * where the tape was when it came, `more` from the other machine, and what
 * comes back from the last turn that is drawn.
 */
export function pull(
  reel: Reel,
  machine: Machine,
  frame: Pick<DisplayFrame, 'dt' | 'sampleRate' | 'signal'>,
  speed: number,
  more: number,
): void {
  const { dt, sampleRate, signal } = frame
  if (!(dt > 0) || !signal) return
  const heard = signal.input ?? signal.output
  const way = Math.min(1.5, (Math.min(dt, 0.25) * speed) / machine.turnSeconds)
  const from = Math.floor(reel.along * SLOTS)
  reel.along += way
  const count = Math.floor(reel.along * SLOTS) - from
  const back = Math.pow(machine.keep, TURNS)
  for (let n = 0; n < count; n++) {
    const early = dt * (1 - n / count)
    const now = peakIn(heard, early, early - dt / count, sampleRate)
    const place = (((from + n) % SIZE) + SIZE) % SIZE
    const level = Math.min(1, Math.hypot(now, more, back * reel.tape[place]))
    reel.last = Math.max(level, reel.last * Math.exp(-dt / count / FALL_SEC))
    reel.tape[place] = reel.last < 1e-4 ? 0 : reel.last
  }
}

/** A level as a share of the width a turn has: 42 dB from nothing to nearly full scale. */
export const widthOf = (level: number): number =>
  Math.pow(clamp(1 + (gainToDb(level) + 3) / 42, 0, 1), 1.8)

export interface ReelPlace {
  /** The middle, and the radius of the outermost turn. */
  x: number
  y: number
  radius: number
  /** How far apart two turns lie, and how many are wound. */
  pitch: number
  turns: number
  /** 1: the tape runs clockwise. */
  way: 1 | -1
}

/** The point `turn` turns in from the top, `out` pixels off the tape's own line. */
export function onReel(place: ReelPlace, turn: number, out = 0): Point {
  const radius = Math.max(0, place.radius - (turn + 0.5) * place.pitch + out)
  const angle = turn * 2 * Math.PI
  return [place.x + place.way * radius * Math.sin(angle), place.y - radius * Math.cos(angle)]
}

export interface ReelLook {
  machine: Machine
  /** The level on the tape `back` slots in. */
  level(back: number): number
  alpha: number
  /** How far the sound leans to the outer side of the tape, 0..1. */
  lean: number
  /** Brush: one swelling line. Comb: fine strokes at even distances. */
  comb: boolean
  /** The tape's run to its last head in turns, for what is at fixed places of it. */
  span: number
}

/** Work out the winding once for a frame, which its strokes and its double then share. */
export function wind(reel: Reel, place: ReelPlace, look: ReelLook): void {
  const { machine } = look
  const newest = Math.floor(reel.along * SLOTS)
  const end = Math.floor(place.turns * SLOTS)
  let kept = 1
  for (let back = 0; back <= end; back++) {
    if (back > 0 && back % SLOTS === 0) kept *= machine.keep
    const along = (reel.along - back / SLOTS) * look.span
    const wide = widthOf(look.level(back) * kept)
    const rough = 1 - 0.55 * machine.age * dice(newest - back, 3)
    reel.width[back] = wide > 0 ? wide * wornTo(along, machine.age) * rough * place.pitch : 0
    reel.sway[back] = 0.34 * place.pitch * machine.age * swayAt(along)
  }
}

/** The sound between two slots as one closed shape. */
function band(
  frame: DisplayFrame,
  reel: Reel,
  place: ReelPlace,
  lean: number,
  from: number,
  to: number,
  colour: string,
  alpha: number,
): void {
  const { ctx } = frame
  const inner: Point[] = []
  ctx.beginPath()
  for (let back = from; back <= to; back++) {
    const [width, sway] = [reel.width[back], reel.sway[back]]
    const outer = onReel(place, back / SLOTS, sway + width * (0.5 + 0.3 * lean))
    inner.push(onReel(place, back / SLOTS, sway - width * (0.5 - 0.3 * lean)))
    if (back === from) ctx.moveTo(outer[0], outer[1])
    else ctx.lineTo(outer[0], outer[1])
  }
  for (let n = inner.length - 1; n >= 0; n--) ctx.lineTo(inner[n][0], inner[n][1])
  ctx.closePath()
  ctx.globalAlpha = alpha
  ctx.fillStyle = colour
  ctx.fill()
  ctx.globalAlpha = 1
}

/** The sound between two slots as fine strokes across the tape, which go with it. */
function comb(
  frame: DisplayFrame,
  reel: Reel,
  place: ReelPlace,
  from: number,
  to: number,
  colour: string,
  alpha: number,
): void {
  const { ctx } = frame
  const newest = Math.floor(reel.along * SLOTS)
  ctx.beginPath()
  for (let back = from; back <= to; back++) {
    const radius = place.radius - (back / SLOTS + 0.5) * place.pitch
    const every = Math.max(1, Math.ceil((1.9 * SLOTS) / (2 * Math.PI * Math.max(3, radius))))
    if ((newest - back) % every !== 0) continue
    const [width, sway] = [reel.width[back], reel.sway[back]]
    if (width < 0.35) continue
    const a = onReel(place, back / SLOTS, sway + width / 2)
    const b = onReel(place, back / SLOTS, sway - width / 2)
    ctx.moveTo(a[0], a[1])
    ctx.lineTo(b[0], b[1])
  }
  ctx.globalAlpha = alpha
  ctx.strokeStyle = colour
  ctx.lineWidth = 1
  ctx.lineCap = 'butt'
  ctx.stroke()
  ctx.globalAlpha = 1
}

/** How loud a head is now, by the turns that pass under it, the outermost first. */
export function underHead(
  place: Pick<ReelPlace, 'turns'>,
  look: Pick<ReelLook, 'level' | 'machine'>,
  share: number,
): number[] {
  const levels: number[] = []
  for (let turn = 0; turn + share <= Math.max(1, place.turns) + 0.001; turn++) {
    const back = Math.min(SIZE - 1, Math.round((turn + share) * SLOTS) - 1)
    levels.push(look.level(back) * Math.pow(look.machine.keep, turn))
  }
  return levels
}

/** Slots either side of a head in which the sound is lit. */
const LIT = 6

export function drawReel(
  frame: DisplayFrame,
  reel: Reel,
  place: ReelPlace,
  look: ReelLook,
  running: boolean,
): void {
  const { ctx, colours } = frame
  const { machine, alpha } = look
  const end = Math.floor(place.turns * SLOTS)
  const paint = (from: number, to: number, colour: string, strength: number): void =>
    look.comb
      ? comb(frame, reel, place, from, to, colour, strength)
      : band(frame, reel, place, look.lean, from, to, colour, strength)
  // The tape itself, a hairline, so an empty reel is still one.
  const line: Point[] = []
  for (let back = 0; back <= end; back += 3) line.push(onReel(place, back / SLOTS, reel.sway[back]))
  trace(ctx, line, { colour: colours.ink, width: 0.6, alpha: 0.42 * alpha })
  for (let turn = 0; turn * SLOTS < end; turn++)
    paint(turn * SLOTS, Math.min(end, (turn + 1) * SLOTS), colours.ink, alpha * (1 - 0.09 * turn))
  for (const head of machine.heads) {
    const angle = head.at * 2 * Math.PI
    const spoke = (radius: number): Point => [
      place.x + place.way * radius * Math.sin(angle),
      place.y - radius * Math.cos(angle),
    ]
    const cap = spoke(place.radius + 3)
    if (head.heard === 0) {
      // A head that is switched off still stands there.
      trace(ctx, [spoke(place.radius), spoke(place.radius + 3)], {
        colour: colours.ink,
        width: 1,
        alpha: INK.back * alpha,
      })
      continue
    }
    if (running)
      for (let turn = 0; (turn + head.at) * SLOTS <= end + 1; turn++) {
        const middle = Math.round((turn + head.at) * SLOTS)
        paint(
          Math.max(turn * SLOTS, middle - LIT),
          Math.min(end, head.at === 1 ? middle - 1 : middle + LIT),
          colours.accent,
          alpha,
        )
      }
    const loud = running ? widthOf(Math.max(...underHead(place, look, head.at))) : 0
    trace(ctx, [spoke(place.radius - place.turns * place.pitch), spoke(place.radius + 1)], {
      colour: colours.accent,
      width: 0.8,
      alpha: (0.45 + 0.55 * loud) * alpha,
    })
    dot(ctx, cap[0], cap[1], 1.6 + 1.6 * loud * head.heard, colours.accent, { alpha })
  }
}

/** The hub turns with the tape: three holes in the old one's, a cross in the new one's. */
export function drawHub(
  frame: DisplayFrame,
  reel: Reel,
  place: ReelPlace,
  comb: boolean,
  alpha: number,
): void {
  const { ctx, colours } = frame
  const radius = Math.max(2.5, place.radius - place.turns * place.pitch - 1.5)
  const turned = place.way * reel.along * 2 * Math.PI
  if (comb) {
    for (const quarter of [0, 0.5]) {
      const angle = turned + quarter * Math.PI
      const x = radius * Math.sin(angle)
      const y = radius * Math.cos(angle)
      trace(
        ctx,
        [
          [place.x - x, place.y + y],
          [place.x + x, place.y - y],
        ],
        { colour: colours.ink, width: 1, alpha },
      )
    }
    return
  }
  dot(ctx, place.x, place.y, radius, colours.ink, { alpha })
  for (const third of [0, 1, 2]) {
    const angle = turned + (third * 2 * Math.PI) / 3
    dot(
      ctx,
      place.x + 0.55 * radius * Math.sin(angle),
      place.y - 0.55 * radius * Math.cos(angle),
      0.24 * radius,
      colours.plate,
    )
  }
}

/** A level that jumps up and sinks back, as a lamp does. */
export const glow = (now: number, target: number, dt: number): number =>
  follow(now, target, dt, 0.012, 0.13)
