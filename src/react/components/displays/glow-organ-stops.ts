// What a hand can take in Glow Organ's display: the three stops, as points on
// the tubes of a middle C, and the row of tabs.

import { INK, clamp, handle, text } from '../display-kit'
import {
  type DisplayFrame,
  type DisplayHandle,
  type DisplayHold,
  type DisplayView,
} from '../plate-display'
import {
  gainOfLight,
  glowLayout,
  lightOf,
  tubeLength,
  tubeX,
  type GlowLayout,
} from './glow-organ-case'
import { GLOW_TABS, STOP_GAIN, stopPasses } from './glow-organ-law'

/** The key the picture shows at rest, and how hard it is taken: middle C. */
export const REST_KEY = 60
export const REST_TOUCH = 0.8

/** The five tabs, as they hang in a row at the right: how wide one is, and from one to the next. */
const TAB = { w: 7, h: 6, step: 9, y: 7 }
/** Narrower than this a display has room for the word alone. */
const ROW_FROM = 160
const tabX = (tab: number, width: number): number =>
  width - 7 - TAB.w / 2 - (GLOW_TABS.length - 1 - tab) * TAB.step

/** The tabs with the one that is down filled, and its name before them. */
export function drawTabs(frame: DisplayFrame, tab: number): void {
  const { ctx, colours, width } = frame
  const row = width >= ROW_FROM
  if (row)
    GLOW_TABS.forEach((_, i) => {
      const drop = i === tab ? 1.5 : 0
      const box = { x: tabX(i, width) - TAB.w / 2, y: TAB.y + drop, w: TAB.w, h: TAB.h }
      ctx.fillStyle = colours.ink
      ctx.globalAlpha = i === tab ? 1 : INK.fill + (frame.hot === 'tab' ? 0.15 : 0)
      ctx.fillRect(box.x, box.y, box.w, box.h)
    })
  ctx.globalAlpha = 1
  const right = row ? tabX(0, width) - TAB.w / 2 - 4 : width - 7
  text(frame, GLOW_TABS[tab].name, right, TAB.y + 7, { align: 'right' })
}

const STOPS = [
  { key: 'eight', name: 'Eight foot', mark: '8′' },
  { key: 'four', name: 'Four foot', mark: '4′' },
  { key: 'two', name: 'Two foot', mark: '2′' },
] as const

/** How high the light of a stop stands on its tube of a middle C, taken at the touch the picture at rest has. */
export function stopHeight(stop: number, value: number): number {
  const gain = STOP_GAIN[stop] * value * Math.sqrt(Math.max(0, value))
  return lightOf(gain * stopPasses(stop, REST_TOUCH))
}
export function stopValue(stop: number, height: number): number {
  const gain = gainOfLight(height) / (STOP_GAIN[stop] * stopPasses(stop, REST_TOUCH))
  return clamp(gain ** (2 / 3), 0, 1)
}

export function glowHandles(view: DisplayView): readonly DisplayHandle[] {
  const at = glowLayout(view, Math.round(view.value('lower')))
  const stops = STOPS.map(({ key, name }, stop): DisplayHandle => {
    const tube = REST_KEY + 12 * stop
    const long = tubeLength(tube, at)
    return {
      key,
      name,
      x: tubeX(tube, at),
      y: at.foot - stopHeight(stop, view.value(key)) * long,
      drag: (_x, y) => ({ [key]: stopValue(stop, (at.foot - y) / long) }),
      reset: () => ({ [key]: view.spec(key)?.default ?? 0.5 }),
    }
  })
  const tab = clamp(Math.round(view.value('tab')), 0, GLOW_TABS.length - 1)
  const row = view.width >= ROW_FROM
  const x = row ? tabX(tab, view.width) : view.width - 18
  return [
    ...stops,
    {
      key: 'tab',
      name: 'Tab',
      x,
      y: TAB.y + TAB.h / 2,
      drag: (to: number, _y: number, hold?: DisplayHold) => {
        // From the tab it was taken at, one for each step of the way.
        const from = hold ? (hold.tab ??= tab) : tab
        const pressed = hold ? (hold.x ??= x) : x
        return { tab: clamp(Math.round(from + (to - pressed) / TAB.step), 0, GLOW_TABS.length - 1) }
      },
      wheel: (steps) => ({ tab: clamp(tab + Math.sign(steps), 0, GLOW_TABS.length - 1) }),
      reset: () => ({ tab: view.spec('tab')?.default ?? 1 }),
    },
  ]
}

export function drawStops(frame: DisplayFrame, at: GlowLayout): void {
  for (const { x, y, key } of glowHandles(frame)) {
    if (key === 'tab') continue
    handle(frame, x, y, { hot: frame.hot === key, radius: 2.8 })
  }
  // The footage of each stop, over its tube and outside the case.
  STOPS.forEach(({ mark }, stop) => {
    const tube = REST_KEY + 12 * stop
    text(frame, mark, tubeX(tube, at), at.foot - tubeLength(tube, at) - 8, { align: 'center' })
  })
}
