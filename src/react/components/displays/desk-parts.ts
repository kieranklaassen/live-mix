// What the mixing desks' displays share, so that seven desks side by side in
// a mixer read as one family: the skeleton of the window, how a desk says its
// place and its strip, and the light of a strip. `desk-curve.ts` has the
// equaliser's curve and the points that drag it.
//
// The skeleton, from the top: a head with the place and the strip in words at
// the left, one reading and the light at the right; the field, over the whole
// width, where the equaliser's curve lies on one scale of frequency and one of
// decibels for all the desks; and at the foot the rail, a tick for each of
// the 32 strips. What moves in the field is each desk's own.

import { DESK_STRIPS } from '../../../score/desk'
import { INK, clamp, dot, fillRect, handle, text, xOfHz, yOfDb, type Box } from '../display-kit'
import { type DisplayFrame, type DisplayHandle, type DisplayView } from '../plate-display'

// --- The skeleton ---------------------------------------------------------------

/** So many strips stand under one line of the rail at Group. */
export const DESK_GROUP = 8
/** The field's scale: so many dB up and down from its middle, on every desk. */
export const DESK_DB = 15
/** In the order of the parameter's choices. */
export const DESK_PLACES = ['Channel', 'Group', 'Sum'] as const

export interface DeskLayout {
  /** The baseline of the words over the field, and their two ends. */
  head: number
  left: number
  right: number
  field: Box
  rail: Box
}

export function deskLayout(view: Pick<DisplayView, 'width' | 'height'>): DeskLayout {
  const left = 6
  const w = Math.max(20, view.width - 2 * left)
  const top = 18
  const foot = view.height - 15
  return {
    head: 13,
    left,
    right: left + w,
    field: { x: left, y: top, w, h: Math.max(10, foot - top) },
    rail: { x: left, y: view.height - 11, w, h: 6 },
  }
}

export const deskX = (hz: number, field: Box): number => xOfHz(hz, field)
export const deskY = (db: number, field: Box): number => yOfDb(db, field, DESK_DB, -DESK_DB)

// --- Place and strip --------------------------------------------------------------

export const stripX = (strip: number, rail: Box): number =>
  rail.x + ((strip - 0.5) / DESK_STRIPS) * rail.w

/** The strips the place stands for on the rail, first and last: itself, the eight it is among, or all. */
export function deskReach(place: number, strip: number): readonly [number, number] {
  if (place >= 2) return [1, DESK_STRIPS]
  if (place < 1) return [strip, strip]
  const first = Math.floor((strip - 1) / DESK_GROUP) * DESK_GROUP + 1
  return [first, first + DESK_GROUP - 1]
}

/** The place and the strip: in words at the head, and on the rail at the foot. */
export function drawPlace(frame: DisplayFrame, layout: DeskLayout): void {
  const { ctx, colours } = frame
  const { rail } = layout
  const place = clamp(Math.round(frame.value('place')), 0, 2)
  const strip = clamp(Math.round(frame.value('strip')), 1, DESK_STRIPS)
  text(frame, `${DESK_PLACES[place]} ${strip}`, layout.left, layout.head, { size: 9 })

  const [first, last] = deskReach(place, strip)
  const foot = rail.y + rail.h
  for (let n = 1; n <= DESK_STRIPS; n++) {
    const x = Math.floor(stripX(n, rail))
    const inside = n >= first && n <= last
    fillRect(
      ctx,
      { x, y: rail.y + 2, w: 1, h: rail.h - 2 },
      colours.ink,
      inside ? INK.text : INK.rule,
    )
  }
  if (last > first) {
    const from = Math.floor(stripX(first, rail))
    const to = Math.floor(stripX(last, rail)) + 1
    fillRect(ctx, { x: from, y: foot, w: to - from, h: 2 }, colours.ink)
  }
  const x = Math.floor(stripX(strip, rail)) + 0.5
  if (frame.hot === 'strip') handle(frame, x, rail.y + 3, { hot: true, radius: 2.5 })
  else fillRect(ctx, { x: x - 1.5, y: rail.y - 1, w: 3, h: rail.h + 1 }, colours.ink)
}

/** The mark on the rail, which sets the strip. */
export function stripHandle(view: DisplayView): DisplayHandle {
  const { rail } = deskLayout(view)
  return {
    key: 'strip',
    name: 'Strip',
    x: stripX(clamp(view.value('strip'), 1, DESK_STRIPS), rail),
    y: rail.y + rail.h / 2,
    drag: (x) => ({
      strip: clamp(Math.ceil(((x - rail.x) / rail.w) * DESK_STRIPS), 1, DESK_STRIPS),
    }),
    reset: () => ({ strip: view.spec('strip')?.default ?? 1 }),
  }
}

// --- The light and the reading ------------------------------------------------------

/**
 * The light of the strip at the head's right end. It fills with what goes in,
 * from 48 dB under full scale up, and the second ink burns through it from the
 * middle by `lean`, 0..1: how far the desk is on its bend.
 */
export function drawLamp(
  frame: DisplayFrame,
  layout: DeskLayout,
  inDb: number,
  lean: number,
): void {
  const x = layout.right - 3.5
  const y = layout.head - 3.5
  const lit = clamp((inDb + 48) / 42, 0, 1)
  if (lit > 0) dot(frame.ctx, x, y, 3 * Math.sqrt(lit), frame.colours.ink)
  if (lean > 0.02) dot(frame.ctx, x, y, 3 * Math.sqrt(clamp(lean, 0, 1)), frame.colours.accent)
  frame.ctx.beginPath()
  frame.ctx.arc(x, y, 3.5, 0, Math.PI * 2)
  frame.ctx.strokeStyle = frame.colours.ink
  frame.ctx.lineWidth = 1
  frame.ctx.stroke()
}

/** The desk's one reading, beside the light. */
export function drawReading(frame: DisplayFrame, layout: DeskLayout, words: string): void {
  text(frame, words, layout.right - 11, layout.head, { align: 'right', size: 9 })
}

// --- What a desk is read by -------------------------------------------------------

/** A reading within what it can be, and nothing that is not a number. */
export const sane = (reading: number, low: number, high: number): number =>
  Number.isFinite(reading) ? clamp(reading, low, high) : 0

/** A reading that is a height: nothing under zero, and nothing that is not a number. */
export const height = (reading: number): number =>
  reading > 0 && Number.isFinite(reading) ? reading : 0
