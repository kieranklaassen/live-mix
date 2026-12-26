// The ribbon of Channel Strip's display: where it is laid, how each thread runs
// from what the knobs, the readings and the sound say, and how it is painted.

import { INK, clamp, clipped, dbToGain, lerp, type Box, type Point } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import {
  USUAL_DB,
  bentOf,
  cutDb,
  makeUpDb,
  octaveOf,
  takenDb,
  toneDb,
  waistOf,
} from './channel-strip-law'
import { SLOTS, THREADS, TRAVEL, hzOf, lightOf, readAt, type State } from './channel-strip-sound'

/** Where along the ribbon each part of the strip begins and ends, 0 to 1. */
const CUT = [0.15, 0.31] as const
const TONE = [0.27, 0.44] as const
export const SQUEEZE = [0.43, 0.575, 0.72] as const
const DRIVE = [0.66, 0.92] as const

const ramp = (x: number, [from, to]: readonly [number, number]): number => {
  const t = clamp((x - from) / (to - from), 0, 1)
  return t * t * (3 - 2 * t)
}
/** 0 outside the squeeze, 1 in its middle. */
const pinch = (x: number): number =>
  x < SQUEEZE[1] ? ramp(x, [SQUEEZE[0], SQUEEZE[1]]) : 1 - ramp(x, [SQUEEZE[1], SQUEEZE[2]])

export interface Layout {
  box: Box
  middle: number
  /** From one thread to the next in a sound that nothing has shaped. */
  step: number
}

export function layoutOf(view: Pick<DisplayView, 'width' | 'height'>): Layout {
  const box = { x: 1, y: 14, w: view.width - 2, h: view.height - 26 }
  return { box, middle: box.y + box.h / 2, step: (box.h * 0.8) / THREADS }
}
export const yOfThread = (thread: number, { middle, step }: Layout): number =>
  middle - (thread - (THREADS - 1) / 2) * step

/** How far from the middle the ceiling lets the sound go out: the whole way at 0 dB. */
export const roofOf = (view: DisplayView, { box }: Layout): number =>
  (box.h / 2) * (1 + Math.min(0, view.value('ceiling')) / 32)

/** The room a thread takes for what is done to it in dB: twice as much at +12, and hardly any once it is cut. */
const roomOf = (db: number): number => clamp(10 ** (db / 40), 0, 3.4)

/** What the filters and the equaliser do to each thread: the most over its half octave. */
function shapeOf(view: DisplayView, highHeld = 0, lowHeld = 0): { cut: number[]; tone: number[] } {
  const cut: number[] = []
  const tone: number[] = []
  const corners = [view.value('highPass'), view.value('lowPass')]
  for (let i = 0; i < THREADS; i++) {
    const hz = hzOf(i)
    const near = [hz, ...corners.filter((at) => Math.abs(Math.log2(at / hz)) < 0.25)]
    cut.push(
      Math.max(
        ...near.map((at) => cutDb(view, 'high', at, highHeld) + cutDb(view, 'low', at, lowHeld)),
      ),
    )
    tone.push(toneDb(view, hz))
  }
  return { cut, tone }
}

function threadsOf(frame: DisplayFrame<State>, layout: Layout, columns: number) {
  const { state, now } = frame
  const value = (name: string): number => frame.value(name)
  const { cut, tone } = shapeOf(frame, frame.meter('highHeld'), frame.meter('lowHeld'))
  const { box, middle, step } = layout
  const gain = value('gain')
  const usual = USUAL_DB + gain
  const still = takenDb(usual, value('threshold'), value('behaviour'))
  const held = lerp(still, state.held, state.awake)
  const waist = waistOf(held, value('behaviour'))
  const loud = lerp(dbToGain(usual), frame.signal?.input?.peak ?? 0, state.awake)
  // What reaches the drive: held down, and given back what the squeezer gives.
  const makeUp = makeUpDb(value('threshold'), value('behaviour'))
  const reaches = clamp(loud * dbToGain(gain * state.awake + makeUp - held), 0.05, 1)
  const bent = cut.map((_, i) => bentOf(value('drive'), value('harmonics'), hzOf(i), reaches))
  const squashed = value('squashedFeed')
  const driven = value('drivenFeed')
  const since = (now / TRAVEL) * SLOTS - state.last
  const roof = roofOf(frame, layout)
  const lean = clamp(-frame.meter('lean'), 0, 12) * state.awake
  const fine = columns + 1
  if (state.threads[0]?.y.length !== fine) {
    const row = () => new Float32Array(fine)
    state.threads = cut.map(() => ({ y: row(), calm: row(), ink: row(), warm: row() }))
  }
  const { threads } = state
  const top: Point[] = []
  const foot: Point[] = []
  const room = new Float32Array(THREADS)
  for (let c = 0; c < fine; c++) {
    const x = c / columns
    const cutting = ramp(x, CUT)
    const toning = ramp(x, TONE)
    const driving = ramp(x, DRIVE)
    let whole = 0
    for (let i = 0; i < THREADS; i++) {
      room[i] = lerp(1, roomOf(cut[i]), cutting) * lerp(1, roomOf(tone[i]), toning)
      whole += room[i]
    }
    const fit = Math.min(step, box.h / whole)
    // At the end it goes out under the ceiling.
    const under = Math.min(1, roof / ((whole * fit) / 2 || 1))
    const tight = (1 - (1 - waist) * pinch(x)) * lerp(1, under, ramp(x, [0.9, 1]))
    const sag = lean * 0.7 * Math.sin(Math.PI * clamp((x - 0.62) / 0.38, 0, 1))
    let y = (-whole / 2) * fit
    top.push([box.x + x * box.w, middle - (y + whole * fit)])
    foot.push([box.x + x * box.w, middle - y])
    const ago = x * SLOTS - since
    for (let i = 0; i < THREADS; i++) {
      const own = room[i] * fit
      const at = y + own / 2
      y += own
      // Going in it is as loud as what came, at the end as what left.
      const came = readAt(state.came, state.head, i, ago) + gain
      const left = readAt(state.left, state.head, i, ago)
      const live = lerp(
        lightOf(came + (cut[i] * cutting + tone[i] * toning) / 2),
        lightOf(left),
        driving,
      )
      const light = lerp(0.12, live, state.awake)
      const thin = clamp((room[i] - 0.28) / 0.55, 0, 1)
      const thick =
        thin *
        Math.min(
          0.36 * Math.max(own, step * 0.5) * clamp(Math.abs(tight), 0.35, 1),
          (0.2 + 1.75 * light) * (0.5 + 0.5 * room[i]),
        )
      // Under a tenth of a pixel a line is a row of dashes: there it has ended.
      const half = thick < 0.06 ? 0 : thick
      const swing = state.awake * live * step * 0.24 * Math.abs(tight) * thin
      const share = bent[i] * driving
      // A wave of its pitch, whose tops the drive flattens.
      const sine = Math.sin(x * (9 + i * 6.5) - now * (3 + i * 0.7) + i * 1.9)
      const turn = share > 0.02 ? Math.tanh(sine * 5 * share) / Math.tanh(5 * share) : sine
      threads[i].calm[c] = middle - at * tight + sag
      threads[i].y[c] = threads[i].calm[c] - swing * turn
      threads[i].ink[c] = half * lerp(1, Math.min(1.3, squashed + driven * (1 - share)), driving)
      threads[i].warm[c] = half * driven * share * 1.05
    }
  }
  return { threads, top, foot, cut, bent }
}

/** A line that is as thick at each place as `half` says there, twice over. */
function brush(
  ctx: CanvasRenderingContext2D,
  box: Box,
  y: ArrayLike<number>,
  half: ArrayLike<number>,
  more = 1,
): void {
  const last = y.length - 1
  ctx.beginPath()
  for (let c = 0; c <= last; c++) {
    const x = box.x + (c / last) * box.w
    const up = y[c] - half[c] * more
    if (c === 0) ctx.moveTo(x, up)
    else ctx.lineTo(x, up)
  }
  for (let c = last; c >= 0; c--) ctx.lineTo(box.x + (c / last) * box.w, y[c] + half[c] * more)
  ctx.closePath()
  ctx.fill()
}

export function drawRibbon(frame: DisplayFrame<State>, layout: Layout): void {
  const { ctx, colours } = frame
  const { box } = layout
  const columns = Math.round(box.w / 2)
  const { threads, top, foot, cut, bent } = threadsOf(frame, layout, columns)
  const value = (name: string): number => frame.value(name)
  clipped(ctx, { x: box.x, y: 1, w: box.w, h: frame.height - 2 }, () => {
    // A breath of light round each thread, then the thread.
    ctx.fillStyle = colours.ink
    ctx.globalAlpha = 0.13
    for (const { y, ink } of threads) brush(ctx, box, y, ink, 2.6)
    ctx.globalAlpha = INK.trace
    for (const { y, ink } of threads) brush(ctx, box, y, ink)
    ctx.fillStyle = colours.accent
    // The thread at a corner that is near to singing.
    threads.forEach(({ y, ink }, i) => {
      const sings = clamp((cut[i] - 5) / 12, 0, 1)
      if (sings === 0) return
      ctx.globalAlpha = 1
      brush(
        ctx,
        box,
        y,
        ink.map((half, c) => half * sings * ramp(c / columns, CUT)),
      )
    })
    // Its overtones: an octave up, and a twelfth.
    const octave = octaveOf(value('harmonics'))
    ctx.globalAlpha = 0.8
    for (const [up, share] of [
      [2, octave],
      [2 * Math.log2(3), 1 - octave],
    ]) {
      threads.forEach(({ calm, warm }, i) => {
        const to = i + up
        if (to > THREADS - 1 || bent[i] * share < 0.04) return
        const low = Math.floor(to)
        const high = Math.min(THREADS - 1, low + 1)
        const way = calm.map((from, c) =>
          lerp(
            from,
            lerp(threads[low].calm[c], threads[high].calm[c], to - low),
            ramp(c / columns, [0.68, 1]),
          ),
        )
        brush(
          ctx,
          box,
          way,
          warm.map((half) => half * share * 0.45),
        )
      })
    }
    ctx.globalAlpha = 0.14
    for (const { y, warm } of threads) brush(ctx, box, y, warm, 3)
    ctx.globalAlpha = 1
    for (const { y, warm } of threads) brush(ctx, box, y, warm)
    // The dry feed goes round the squeeze along the edges the ribbon had.
    const dry = value('dryFeed')
    if (dry > 0) {
      ctx.fillStyle = colours.ink
      const whole = value('dryFrom') >= 0.5
      for (const edge of [top, foot]) {
        const y = edge.map(([, at], c) => {
          const from = whole ? edge[0][1] : edge[Math.round(columns * SQUEEZE[0])][1]
          return whole || c / columns > SQUEEZE[0] ? from : at
        })
        const half = y.map(
          (_, c) => dry * 0.8 * ramp(c / columns, whole ? [0.02, 0.2] : [0.36, 0.5]),
        )
        brush(ctx, box, y, half)
      }
    }
  })
}
