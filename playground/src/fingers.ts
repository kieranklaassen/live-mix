// A bare surface of keys under the fingers, to try the glass on a touch
// screen: every finger is drawn where it lies, with the note it bends, how
// hard it presses and where on its key it is. What it says goes to a plain
// voice (./fingers-voice.ts). With MIDI allowed, a controller with a channel
// for each finger and the pads of a Push play the same voice.

import {
  type FingerEvent,
  findPushPorts,
  GlassFingers,
  glassKeys,
  glassPointer,
  MpeReader,
  playFingers,
  PushDevice,
  PushFingers,
  type PushMidiAccessLike,
} from '@kieranklaassen/live-mix'

import { FingerVoices } from './fingers-voice'

declare global {
  interface Window {
    fingers?: { log: FingerEvent[]; surface: GlassFingers }
  }
}

const NAMES = ['C', 'C♯', 'D', 'E♭', 'E', 'F', 'F♯', 'G', 'A♭', 'A', 'B♭', 'B']
/** D minor, as semitones above D. */
const SCALE = { root: 2, steps: [0, 2, 3, 5, 7, 8, 10] }
const LAYOUTS = {
  scale: () => glassKeys({ columns: 10, rows: 4, lowest: 50, ...SCALE }),
  chromatic: () => glassKeys({ columns: 12, rows: 5, lowest: 48 }),
  ribbon: () => glassKeys({ columns: 15, lowest: 50, ...SCALE }),
}

function need<T extends Element>(selector: string): T {
  const found = document.querySelector<T>(selector)
  if (!found) throw new Error(`fingers: no ${selector} on the page`)
  return found
}

const canvas = need<HTMLCanvasElement>('canvas')
const picture = canvas.getContext('2d')
const form = need<HTMLFormElement>('form')
const said = need<HTMLOutputElement>('output')
const layout = need<HTMLSelectElement>('select')
const settle = need<HTMLInputElement>('input')

let voices: FingerVoices | null = null
const log: FingerEvent[] = []

function play(events: FingerEvent[]): void {
  if (events.length === 0) return
  voices ??= new FingerVoices(new AudioContext({ latencyHint: 'interactive' }))
  log.push(...events)
  if (log.length > 5000) log.splice(0, 1000)
  playFingers(voices, events)
}

function makeSurface(): GlassFingers {
  const { width, height } = canvas.getBoundingClientRect()
  const keys = LAYOUTS[layout.value as keyof typeof LAYOUTS]()
  return new GlassFingers({ keys, width, height, settle: settle.checked })
}

let surface = makeSurface()

function begin(): void {
  play(surface.release())
  surface = makeSurface()
  window.fingers = { log, surface }
}

// Pointers --------------------------------------------------------------------------

const at = (event: PointerEvent) => glassPointer(event, canvas.getBoundingClientRect())

canvas.addEventListener('pointerdown', (event) => {
  event.preventDefault()
  canvas.setPointerCapture(event.pointerId)
  play(surface.down(at(event)))
})
canvas.addEventListener('pointermove', (event) => play(surface.move(at(event))))
canvas.addEventListener('pointerup', (event) => {
  play(surface.up(at(event)))
  // A phone lets sound begin at the end of a touch, not at its start.
  void voices?.context.resume()
})
canvas.addEventListener('pointercancel', (event) => play(surface.cancel(at(event))))
// Without this a tablet takes a long press for a wish to select, and an edge for its own.
canvas.addEventListener('touchstart', (event) => event.preventDefault(), { passive: false })
canvas.addEventListener('contextmenu', (event) => event.preventDefault())
document.addEventListener('visibilitychange', () => {
  if (document.hidden) play(surface.release())
})
form.addEventListener('change', begin)
form.addEventListener('submit', (event) => event.preventDefault())

// MIDI ------------------------------------------------------------------------------

async function listen(): Promise<void> {
  const access = await navigator.requestMIDIAccess({ sysex: true })
  const ports = findPushPorts(access as unknown as PushMidiAccessLike)
  const heard: string[] = []
  if (ports) {
    const push = new PushDevice(ports)
    const pads = new PushFingers({ layout: { layout: 'in-key', octave: 3, ...SCALE } })
    push.on((event) => play(pads.read(event)))
    await push.open({ aftertouch: 'mpe' })
    addEventListener('pagehide', () => void push.close())
    heard.push(`Push ${push.model}`)
  }
  for (const input of access.inputs.values()) {
    // The other ports of a Push say the same again.
    if (/push/i.test(input.name ?? '')) continue
    const reader = new MpeReader()
    input.onmidimessage = ({ data }) => play(data ? reader.read(data) : [])
    heard.push(input.name ?? input.id)
  }
  said.value = heard.length > 0 ? `Listening to ${heard.join(', ')}` : 'No MIDI controller found'
}

need<HTMLButtonElement>('button').addEventListener('click', () => {
  listen().catch((error: unknown) => {
    said.value = error instanceof Error ? error.message : String(error)
  })
})

// The picture -----------------------------------------------------------------------

function draw(timeMs: number): void {
  requestAnimationFrame(draw)
  const { width, height } = canvas.getBoundingClientRect()
  const sharp = devicePixelRatio
  if (canvas.width !== Math.round(width * sharp) || canvas.height !== Math.round(height * sharp)) {
    canvas.width = Math.round(width * sharp)
    canvas.height = Math.round(height * sharp)
    play(surface.resize(width, height))
  }
  play(surface.tick(timeMs))
  if (!picture) return
  picture.setTransform(sharp, 0, 0, sharp, 0, 0)
  picture.clearRect(0, 0, width, height)
  picture.font = '13px system-ui, sans-serif'
  const { keys } = surface
  const [wide, high] = [width / keys.columns, height / keys.rows]
  for (let row = 0; row < keys.rows; row += 1) {
    for (let column = 0; column < keys.columns; column += 1) {
      const note = keys.noteAt(row, column)
      const degree = (note + 12 - SCALE.root) % 12
      picture.fillStyle =
        degree === 0 ? '#5b4a35' : SCALE.steps.includes(degree) ? '#34312c' : '#262421'
      const top = height - (row + 1) * high
      picture.fillRect(column * wide + 1.5, top + 1.5, wide - 3, high - 3)
      picture.fillStyle = '#b8ae9c'
      picture.fillText(NAMES[note % 12] ?? '', column * wide + 9, height - row * high - 11)
    }
  }
  for (const { x, y, press, note, bend, slide } of surface.held) {
    picture.beginPath()
    picture.arc(x, y, 34 + 46 * press, 0, 2 * Math.PI)
    picture.strokeStyle = '#e8a24a'
    picture.lineWidth = 3
    picture.stroke()
    picture.fillStyle = '#f4ead8'
    const text = `${(note + bend).toFixed(2)}  press ${press.toFixed(2)}  slide ${slide.toFixed(2)}`
    picture.fillText(text, Math.min(x - 60, width - 200), Math.max(16, y - 90))
  }
}

begin()
requestAnimationFrame(draw)
