// The display of Two Echoes: two reels that hang from one tape.
//
// The sound comes in at the top and runs to both machines. Each winds it on a
// reel, and one turn of a reel is one repeat: what was just played lies in the
// outermost turn, what comes back for the third time lies three turns in, as
// loud as it still is. A reel is as large as its Time is long, so a slow one
// is large and turns slowly beside a small quick one. The heads stand round
// it as they stand along the tape: where a sound passes under one it is heard,
// and lights up. Rhythm that agrees with a machine's time stands in spokes.
//
// The old machine's sound is a brush: it swells, sways and has thin places
// that come round, and it leans to one side of the tape as Old Input bends it.
// The new machine's is a comb of fine even strokes, until New Age wears it.
// Under them is the room from left to right: a spring carries the old one's
// sound down to where Sides has put it, and the new one throws its own to two
// places. With Cross two tapes weave between the reels.
//
// The tapes run at the speeds the device reports, and what is on them stays
// where it was recorded, so a change of time is seen as it is heard. The rim
// of a reel can be dragged: it sets the time.

import { clamp, follow, ground, handle, trace, type Point } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { TIED, crossOf, newMachine, oldMachine, thrown, type Machine } from './two-echoes-law'
import {
  SLOTS,
  TURNS,
  drawHub,
  drawReel,
  glow,
  newReel,
  pull,
  tapeAt,
  underHead,
  widthOf,
  wind,
  type Reel,
  type ReelLook,
  type ReelPlace,
} from './two-echoes-reel'
import {
  LEAST,
  SLANT,
  drawCross,
  drawFloor,
  drawWays,
  drawWords,
  largest,
  numbered,
  sizeOfTime,
  timeOfSize,
  twoEchoesLayout,
  type TwoEchoesState,
} from './two-echoes-room'

/** A note every half second, as a reel at rest shows what its knobs would make of it. */
function example(machine: Machine): (back: number) => number {
  return (back) => {
    const since = (((-back / SLOTS) * machine.turnSeconds - 0.06) % 0.5) + 0.5
    return 0.6 * Math.exp(-since / 0.1)
  }
}

function move(frame: DisplayFrame<TwoEchoesState>, old: Machine, fresh: Machine): void {
  const { state, dt } = frame
  const speed = (name: string): number => {
    const read = frame.hasMeter(name) ? frame.meter(name) : 1
    return read > 0 ? clamp(read, 0.1, 10) : 1
  }
  const { across } = crossOf(frame)
  const back = (reel: Reel, machine: Machine, turns: number): number =>
    Math.hypot(
      ...underHead({ turns }, { machine, level: (slot) => tapeAt(reel, slot) }, 1).map(
        (level) => level * machine.keep,
      ),
    )
  const toNew = across * back(state.old, old, TURNS - 1)
  const toOld = across * back(state.fresh, fresh, TURNS - 1)
  // With nothing left to carry the motors run down, and the first sound starts them.
  const coming = (frame.signal?.input ?? frame.signal?.output)?.peak ?? 0
  const go = coming > 0.002 ? 1 : state.alive < 0.02 ? 0 : Math.min(1, 1.3 * state.alive)
  pull(state.old, old, frame, go * speed('oldSpeed'), toOld)
  pull(state.fresh, fresh, frame, go * speed('newSpeed'), toNew)
  let loud = 0
  for (const [reel, machine] of [
    [state.old, old],
    [state.fresh, fresh],
  ] as const)
    for (let slot = 0; slot < SLOTS * TURNS; slot += 4)
      loud = Math.max(loud, tapeAt(reel, slot) * Math.pow(machine.keep, Math.floor(slot / SLOTS)))
  state.alive = follow(state.alive, loud > 0.004 ? 1 : 0, dt, 0.05, 0.9)
  state.swim += dt * (0.42 + 0.38 * frame.value('chorus'))
}

function twoEchoesHandles(view: DisplayView): DisplayHandle[] {
  const at = twoEchoesLayout(view)
  const most = largest(view)
  const { width } = view
  /** Low on the outer side of the rim, where no head stands. */
  const out = (place: ReelPlace): number => (place.x < width / 2 ? -SLANT : SLANT)
  const rim = (place: ReelPlace): Point => [
    place.x + out(place) * place.radius,
    place.y + SLANT * place.radius,
  ]
  /** The time whose rim goes through a point, moved from where the hand took it. */
  const timeAt = (place: ReelPlace, seconds: number, x: number, y: number): number => {
    const [fromX, fromY] = rim(place)
    // As a reel grows its rim goes out and, since it hangs, down.
    const [across, down] = [out(place), 1 + SLANT]
    const grown = ((x - fromX) * across + (y - fromY) * down) / (across * across + down * down)
    return timeOfSize(sizeOfTime(seconds) + grown / (most * (1 - LEAST))) * 1000
  }
  const share = TIED[numbered(view, 'tie', TIED.length)]
  const old = oldMachine(view).seconds
  const fresh = newMachine(view).seconds
  const within = (name: string, ms: number): Record<string, number> => {
    const spec = view.spec(name)
    return { [name]: clamp(ms, spec?.min ?? 100, spec?.max ?? 1500) }
  }
  return [
    {
      key: 'old',
      name: 'Old Time',
      x: rim(at.old)[0],
      y: rim(at.old)[1],
      drag: (x, y) => within('oldTime', timeAt(at.old, old, x, y)),
      reset: () => ({ oldTime: view.spec('oldTime')?.default ?? 480 }),
    },
    {
      key: 'new',
      name: 'New Time',
      x: rim(at.fresh)[0],
      y: rim(at.fresh)[1],
      // Tied, the hand turns both reels, from where they stood: at an end of its range the new
      // one has not all of its share.
      drag: (x, y, hold) => {
        const time = timeAt(at.fresh, fresh, x, y)
        if (share <= 0) return within('newTime', time)
        const now = view.value('oldTime') / timeAt(at.fresh, fresh, ...rim(at.fresh))
        return within('oldTime', time * (hold ? (hold.share ??= now) : now))
      },
      reset: (): Record<string, number> =>
        share > 0
          ? { oldTime: view.spec('oldTime')?.default ?? 480 }
          : { newTime: view.spec('newTime')?.default ?? 360 },
    },
  ]
}

const twoEchoes = plateDisplay<TwoEchoesState>({
  place: 'window',
  columns: 2,
  params: [
    'oldTime',
    'oldHeads',
    'oldRepeats',
    'oldInput',
    'oldAge',
    'newTime',
    'newHeads',
    'newRepeats',
    'newThrow',
    'newAge',
    'tie',
    'balance',
    'cross',
    'sides',
    'chorus',
    'spring',
  ],
  live: { meters: true, signal: true, settle: 12 },
  info: 'Two reels wind up the sound, the old one as a brush, the new one as a comb. One turn is one repeat, so repeats fade inwards, and a sound lights up under a head. A longer time is a larger, slower reel: drag its rim. Below is where each lands, left to right.',
  init: () => ({ old: newReel(), fresh: newReel(), alive: 0, lamps: [0, 0, 0], swim: 0 }),
  draw(frame) {
    ground(frame)
    const { state, ctx, colours, dt } = frame
    const at = twoEchoesLayout(frame)
    const old = oldMachine(frame)
    const fresh = newMachine(frame)
    const running = frame.powered && frame.signal !== null
    if (running) move(frame, old, fresh)
    const alive = running ? state.alive : 0
    const kept = (reel: Reel, machine: Machine) => {
      const rest = example(machine)
      return alive > 0.02 ? (back: number) => tapeAt(reel, back) : rest
    }
    const strength = alive > 0.02 ? Math.max(0.4, alive) : 0.5
    const looks: [ReelLook, ReelLook] = [
      {
        machine: old,
        level: kept(state.old, old),
        alpha: 0.2 + 0.8 * old.shown,
        lean: frame.value('oldInput'),
        comb: false,
        span: old.turnSeconds / old.seconds,
      },
      {
        machine: fresh,
        level: kept(state.fresh, fresh),
        alpha: 0.2 + 0.8 * fresh.shown,
        lean: 0,
        comb: true,
        span: 1,
      },
    ]
    // The lamps: what the heads give now, at the places it is thrown to.
    const now: [number, number, number] = [0, 0, 0]
    if (running) {
      for (const head of old.heads)
        now[0] = Math.hypot(
          now[0],
          head.heard * Math.hypot(...underHead(at.old, looks[0], head.at)),
        )
      for (const head of fresh.heads)
        underHead(at.fresh, looks[1], head.at).forEach((level, turn) => {
          const [left, right] = thrown(frame, head, turn)
          now[1] = Math.hypot(now[1], left * head.heard * level)
          now[2] = Math.hypot(now[2], right * head.heard * level)
        })
    }
    const lamps = state.lamps
    for (let n = 0; n < 3; n++) lamps[n] = running ? glow(lamps[n], widthOf(now[n]), dt) : 0

    drawFloor(frame, at)
    drawWays(frame, at, old, fresh)
    drawCross(frame, at, [now[0], Math.hypot(now[1], now[2])])
    // The tape both hang from, as wide as the sound that comes in.
    const incoming = running && frame.signal ? (frame.signal.input ?? frame.signal.output).rms : 0
    for (const width of [0.8, 4.5 * widthOf(incoming)])
      if (width > 0.7)
        trace(
          ctx,
          [
            [at.old.x, at.top[1]],
            [at.fresh.x, at.top[1]],
          ],
          { colour: colours.ink, width, alpha: 1 },
        )
    for (const [look, place, reel] of [
      [looks[0], at.old, state.old],
      [looks[1], at.fresh, state.fresh],
    ] as const) {
      wind(reel, place, look)
      const chorus = look.comb ? 0 : frame.value('chorus')
      if (chorus > 0) {
        // The bucket line plays the tape again 4 to 10 ms later, a moving few degrees round the reel.
        const late = 0.0068 + (0.0005 + 0.0024 * chorus) * Math.sin(2 * Math.PI * state.swim)
        ctx.save()
        ctx.translate(place.x, place.y)
        ctx.rotate(place.way * 2 * Math.PI * (late / look.machine.turnSeconds) * 1.5)
        ctx.translate(-place.x, -place.y)
        drawReel(
          frame,
          reel,
          place,
          {
            ...look,
            machine: { ...look.machine, heads: [] },
            alpha: 0.4 * chorus * strength * look.alpha,
          },
          false,
        )
        ctx.restore()
      }
      drawReel(frame, reel, place, { ...look, alpha: strength * look.alpha }, alive > 0.02)
      drawHub(frame, reel, place, look.comb, look.alpha)
    }
    drawWords(frame, at, old, fresh)
    for (const one of twoEchoesHandles(frame))
      handle(frame, one.x, one.y, { hot: frame.hot === one.key, radius: 2.8 })
  },
  handles: (view) => twoEchoesHandles(view),
})

export const TWO_ECHOES_FACES: Readonly<Record<string, PlateFace>> = {
  'two-echoes': {
    display: twoEchoes,
    face: ['oldTime', 'newTime', 'oldRepeats', 'newRepeats'],
  },
}
