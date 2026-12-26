// The display of Channel Strip: the sound on its way through, as one ribbon
// of light from left to right.
//
// The ribbon is made of 21 threads, one for each half octave, the lows at the
// foot and the highs on top, each as thick as the sound there is loud. It
// meets the parts of the strip in their order:
// - The filters cut it from both edges. A thread that is cut runs out to a
//   point; the one at a corner grows with the filter's peak, and takes the
//   second ink the nearer it is to singing.
// - The equaliser spreads the threads it lifts and closes up those it lowers.
// - The compressor squeezes the whole. How far is the slope of its curve as
//   deep as the sound is in it, so upside down the ribbon crosses itself.
// - The drive warms it: from each thread the second ink spreads as far as it
//   is bent, the lows first, and throws its overtones up, an octave where the
//   drive leans to one side, a twelfth where it bends both alike.
// The dry feed goes round the squeeze as two lines along the edges it had.
//
// Light runs along the threads as the sound comes in, and each trembles like
// a string of its pitch. At rest the ribbon is thin and still, and stands as
// the knobs would shape a sound of ordinary level. The arithmetic is the
// device's own (`channel-strip-law.ts`); what is heard is in
// `channel-strip-sound.ts`, the ribbon itself in `channel-strip-ribbon.ts`.

import { INK, clamp, dbText, ground, handle, hzText, lerp, rule, text } from '../display-kit'
import {
  plateDisplay,
  type DisplayHandle,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { SQUEEZE, drawRibbon, layoutOf, roofOf, yOfThread } from './channel-strip-ribbon'
import { THREADS, hzOf, listen, newState, type State } from './channel-strip-sound'

/** What stands under the ribbon, and where: on a wide display and on a narrow one. */
const PLACES = [
  ['Filters', 0.16, 0.14],
  ['EQ', 0.38, 0.35],
  ['Squeeze', SQUEEZE[1], SQUEEZE[1]],
  ['Drive', 0.84, 0.86],
] as const

// --- What can be dragged ------------------------------------------------------------

/** How far a corner's point goes to the right as its peak goes up, as a share of the width. */
const PEAK_WAY = 0.17

function cornerHandle(
  view: DisplayView,
  corner: string,
  peak: string,
  name: string,
): DisplayHandle {
  const layout = layoutOf(view)
  const from = layout.box.x + layout.box.w * 0.06
  const way = layout.box.w * PEAK_WAY
  return {
    key: corner,
    name,
    x: from + view.value(peak) * way,
    y: clamp(yOfThread(2 * Math.log2(view.value(corner) / 20), layout), 5, view.height - 4),
    drag: (x, y) => ({
      [corner]: hzOf((layout.middle - y) / layout.step + (THREADS - 1) / 2),
      [peak]: clamp((x - from) / way, 0, 1),
    }),
    reset: () => ({
      [corner]: view.spec(corner)?.default ?? 0,
      [peak]: view.spec(peak)?.default ?? 0,
    }),
  }
}

/** The jaw of the squeeze: at the edge at 0 dB, and near the middle where it catches everything. */
function thresholdHandle(view: DisplayView): DisplayHandle {
  const { box, middle } = layoutOf(view)
  const near = middle - 5
  const least = view.spec('threshold')?.min ?? -48
  return {
    key: 'threshold',
    name: 'Threshold',
    x: box.x + box.w * SQUEEZE[1],
    y: lerp(near, box.y, 1 - view.value('threshold') / least),
    drag: (_, y) => ({ threshold: least * (1 - clamp((near - y) / (near - box.y), 0, 1)) }),
    reset: () => ({ threshold: view.spec('threshold')?.default ?? 0 }),
  }
}

export const stripHandles = (view: DisplayView): readonly DisplayHandle[] => [
  cornerHandle(view, 'lowPass', 'lowPeak', 'Low-pass'),
  cornerHandle(view, 'highPass', 'highPeak', 'High-pass'),
  thresholdHandle(view),
]

export const CHANNEL_STRIP_FACES: Readonly<Record<string, PlateFace>> = {
  'channel-strip': {
    display: plateDisplay<State>({
      place: 'window',
      columns: 2,
      params: [
        'gain',
        'highPass',
        'highPeak',
        'lowPass',
        'lowPeak',
        'bass',
        'bassAt',
        'presence',
        'presenceAt',
        'treble',
        'trebleAt',
        'threshold',
        'behaviour',
        'drive',
        'harmonics',
        'dryFrom',
        'dryFeed',
        'squashedFeed',
        'drivenFeed',
        'ceiling',
      ],
      live: { meters: true, signal: true },
      info: 'The sound on its way through, lows at the foot, highs on top: cut and lifted by the filters, spread by the equaliser, squeezed by the compressor, then warmed by the drive. Drag the two corners, sideways for their peak, and the jaw of the squeeze.',
      init: newState,
      draw(frame) {
        const { ctx, colours, state } = frame
        ground(frame)
        listen(frame)
        const layout = layoutOf(frame)
        drawRibbon(frame, layout)
        const [low, high, jaw] = stripHandles(frame)
        for (const down of [1, -1]) {
          const y = (at: number): number => (down > 0 ? at : 2 * layout.middle - at)
          rule(ctx, jaw.x, y(layout.box.y), jaw.x, y(jaw.y), {
            colour: colours.ink,
            alpha: INK.back,
          })
        }
        // The ceiling, from both sides of the way out: it lights when it catches something.
        const stops = clamp(-frame.meter('ceilingHold') / 3, 0, 1) * state.awake
        const deep = layout.box.h / 2 - roofOf(frame, layout)
        for (const [from, down] of [
          [layout.box.y, 1],
          [layout.box.y + layout.box.h, -1],
        ]) {
          const lip = { colour: colours.ink, alpha: INK.text, width: 1.5 }
          const edge = frame.width - 2.5
          if (deep > 0.5) rule(ctx, edge, from, edge, from + down * deep, lip)
          if (stops > 0.02)
            rule(ctx, edge, from, edge, from + down * Math.max(deep, 5), {
              ...lip,
              colour: colours.accent,
              alpha: stops,
            })
        }
        const wide = frame.width > 160
        PLACES.forEach(([words, at, near]) =>
          text(frame, words, layout.box.x + layout.box.w * (wide ? at : near), frame.height - 5, {
            align: 'center',
            alpha: INK.text,
          }),
        )
        if (state.awake > 0.5)
          text(frame, dbText(-state.held), frame.width - 6, 10.5, { align: 'right' })
        const held = [low, high, jaw].find(({ key }) => key === frame.hot)
        if (held) {
          const at = frame.value(held.key)
          text(frame, `${held.name} ${held === jaw ? dbText(at) : hzText(at)}`, 6, 10.5)
        }
        for (const one of [low, high, jaw])
          handle(frame, one.x, one.y, { hot: frame.hot === one.key, radius: 3 })
      },
      handles: stripHandles,
    }),
    face: ['gain', 'threshold', 'behaviour', 'drive'],
    labels: { highPeak: 'High peak', lowPeak: 'Low peak' },
  },
}
