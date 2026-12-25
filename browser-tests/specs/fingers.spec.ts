// The bare surface of keys of the built playground (`pnpm playground:build`)
// under real touches of a real browser: two fingers at once, each a note, one
// of them bent while the other lies still. What a touch screen sends is the
// browser's own here, sizes and all; a tablet in a hand is another matter.
// Skipped when the playground is not built.

import { access } from 'node:fs/promises'
import { fileURLToPath } from 'node:url'

import { expect, test } from '@playwright/test'

import { collectPageErrors } from './page-errors'

const built = fileURLToPath(new URL('../../playground/dist/fingers.html', import.meta.url))

interface Said {
  type: 'down' | 'move' | 'up'
  finger: number
  note?: number
  axis?: string
  value?: number
}

test.use({ hasTouch: true, viewport: { width: 1024, height: 768 } })

test.describe('fingers on glass', () => {
  test.beforeAll(async () => {
    try {
      await access(built)
    } catch {
      test.skip(true, 'playground not built (run pnpm playground:build)')
    }
  })

  test('two touches are two notes, and each is moved for itself', async ({ page, context }) => {
    const errors = collectPageErrors(page)
    await page.goto('/playground/dist/fingers.html')
    const box = await page.locator('canvas').boundingBox()
    if (!box) throw new Error('no canvas on the page')
    const key = box.width / 10
    const session = await context.newCDPSession(page)
    const first = { x: box.x + 1.5 * key, y: box.y + box.height - 40, id: 1 }
    const second = { x: box.x + 5.5 * key, y: box.y + box.height - 40, id: 2 }
    const touch = (type: string, touchPoints: object[]) =>
      session.send('Input.dispatchTouchEvent', { type, touchPoints } as never)
    const size = (radius: number) => ({ radiusX: radius, radiusY: radius })

    await touch('touchStart', [{ ...first, ...size(12) }])
    await touch('touchStart', [
      { ...first, ...size(12) },
      { ...second, ...size(12) },
    ])
    for (let step = 1; step <= 10; step += 1) {
      const x = second.x + (key * step) / 10
      await touch('touchMove', [
        { ...first, ...size(12) },
        { ...second, x, ...size(12) },
      ])
    }
    // The first finger presses: its contact grows, and the second stays as it is. It rolls by
    // a pixel too, as a hand does: the browser says nothing of a touch that only grew.
    await page.waitForTimeout(80)
    await touch('touchMove', [
      { ...first, x: first.x + 1, ...size(30) },
      { ...second, x: second.x + key, ...size(12) },
    ])
    await page.waitForFunction(() =>
      (window as unknown as { fingers: { log: Said[] } }).fingers.log.some(
        ({ axis, value }) => axis === 'press' && value === 1,
      ),
    )
    await page.screenshot({ path: test.info().outputPath('fingers.png') })
    await touch('touchEnd', [])

    const log = await page.evaluate(
      () => (window as unknown as { fingers: { log: Said[] } }).fingers.log,
    )
    const downs = log.filter(({ type }) => type === 'down')
    // D minor from D3: the second key is E3, the sixth B flat 3 and the one after it C4.
    expect(downs.map(({ note }) => note)).toEqual([52, 58])
    const [still, slid] = downs.map(({ finger }) => finger)
    const bends = log.filter(({ axis }) => axis === 'bend')
    expect(bends.every(({ finger }) => finger === slid)).toBe(true)
    expect(bends.at(-1)?.value).toBeCloseTo(2, 1)
    const presses = log.filter(({ axis }) => axis === 'press')
    expect(presses.every(({ finger }) => finger === still)).toBe(true)
    expect(log.filter(({ type }) => type === 'up')).toHaveLength(2)
    expect(errors).toEqual([])
  })

  test('a touch the system takes away ends its note', async ({ page, context }) => {
    await page.goto('/playground/dist/fingers.html')
    const box = await page.locator('canvas').boundingBox()
    if (!box) throw new Error('no canvas on the page')
    const session = await context.newCDPSession(page)
    const point = { x: box.x + 100, y: box.y + 100, id: 1 }
    await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [point] })
    await session.send('Input.dispatchTouchEvent', { type: 'touchCancel', touchPoints: [] })
    await page.waitForFunction(
      () => (window as unknown as { fingers: { log: Said[] } }).fingers.log.at(-1)?.type === 'up',
    )
  })
})
