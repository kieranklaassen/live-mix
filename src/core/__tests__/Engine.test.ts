import { describe, expect, it, vi } from 'vitest'

import {
  MockAudioBuffer,
  asAudioContext,
  createMockContext,
  type MockAudioNode,
} from '../../testing'
import { createEngine } from '../Engine'
import { DEFAULT_SPACE } from '../tracks/space'
import * as core from '../../index'

describe('createEngine', () => {
  it('builds router → master in the consumer-visible node order (direct mode)', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx) })
    expect(ctx.gains).toHaveLength(1)
    expect(engine.master.gainNode).toBe(ctx.gains[0])
    expect(ctx.gains[0].isConnectedTo(ctx.destination)).toBe(true)
    expect(engine.output.output).toBe(ctx.destination)
  })

  it('element mode creates the stream destination before the master gain', () => {
    const ctx = createMockContext()
    const element = { autoplay: false, muted: true, srcObject: null, play: vi.fn(), pause: vi.fn() }
    const engine = createEngine({
      context: asAudioContext(ctx),
      output: {
        mode: 'element',
        createAudioElement: () => element as unknown as HTMLAudioElement,
        mediaSession: null,
      },
    })
    expect(ctx.streamDestinations).toHaveLength(1)
    expect(ctx.gains[0].isConnectedTo(ctx.streamDestinations[0])).toBe(true)
    expect(ctx.gains[0].isConnectedTo(ctx.destination)).toBe(false)
    expect(element.srcObject).toBe(ctx.streamDestinations[0].stream)
    void engine.activateOutput()
    expect(element.play).toHaveBeenCalledTimes(1)
  })

  it('named buses feed the master by default, in creation order', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx) })
    const music = engine.addBus('music')
    const aux = engine.addBus('aux', { destination: music, gain: 0.5 })
    expect(ctx.gains).toHaveLength(3)
    expect(music.gainNode).toBe(ctx.gains[1])
    expect(ctx.gains[1].isConnectedTo(ctx.gains[0])).toBe(true)
    expect(ctx.gains[2].isConnectedTo(ctx.gains[1])).toBe(true)
    expect(ctx.gains[2].gain.value).toBe(0.5)
    expect(engine.bus('music')).toBe(music)
    expect(engine.hasBus('aux')).toBe(true)
    expect(engine.buses).toEqual([music, aux])
    expect(() => engine.addBus('music')).toThrow(/already exists/)
    expect(() => engine.bus('nope')).toThrow(/no bus/)

    engine.removeBus('aux')
    expect(engine.hasBus('aux')).toBe(false)
    expect(ctx.gains[2].disconnectCalls.count).toBe(1)
  })

  it('uses the injected clock and timers', () => {
    const ctx = createMockContext({ currentTime: 12 })
    const setIntervalFn = vi.fn(() => 1 as unknown as ReturnType<typeof setInterval>)
    const clearIntervalFn = vi.fn()
    const engine = createEngine({
      context: asAudioContext(ctx),
      now: () => 99,
      setIntervalFn,
      clearIntervalFn,
    })
    expect(engine.now()).toBe(99)
    expect(engine.clock.setIntervalFn).toBe(setIntervalFn)
    expect(engine.clock.clearIntervalFn).toBe(clearIntervalFn)

    const defaulted = createEngine({ context: asAudioContext(ctx) })
    expect(defaulted.now()).toBe(12)
  })

  it('dispose disconnects buses, master and router and blocks further use', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx), master: { meter: true } })
    engine.addBus('music')
    engine.dispose()
    engine.dispose()
    expect(ctx.gains[0].disconnectCalls.count).toBeGreaterThanOrEqual(1)
    expect(ctx.gains[1].disconnectCalls.count).toBe(1)
    expect(ctx.analysers[0].disconnectCalls.count).toBe(1)
    expect(() => engine.addBus('x')).toThrow(/disposed/)
  })

  it('a dispose listener that throws does not leave the engine running: the rest is taken down, then it is thrown on', () => {
    const ctx = createMockContext()
    const live = new Set<number>()
    let nextId = 1
    const engine = createEngine({
      context: asAudioContext(ctx),
      setIntervalFn: () => {
        live.add(nextId)
        return nextId++ as unknown as ReturnType<typeof setInterval>
      },
      clearIntervalFn: (id) => {
        live.delete(id as unknown as number)
      },
    })
    engine.addBus('music')
    engine.transport.start(0)
    expect(live.size).toBeGreaterThan(0)

    const later: string[] = []
    engine.onDispose(() => {
      throw new Error('a companion broke')
    })
    engine.onDispose(() => later.push('ran'))
    expect(() => engine.dispose()).toThrow(/a companion broke/)
    // The scheduler's timer among them: left, it goes on starting clips on an engine nobody can dispose again.
    expect(live.size).toBe(0)
    expect(later).toEqual(['ran'])
    expect(ctx.gains[1].disconnectCalls.count).toBe(1)
    expect(() => engine.dispose()).not.toThrow()
  })

  it('the core entry is import-safe without a window (SSR)', () => {
    expect(typeof window).toBe('undefined')
    expect(typeof core.createEngine).toBe('function')
    expect(typeof core.OutputRouter).toBe('function')
    expect(typeof core.Meter).toBe('function')
    expect(core.isIOSWebKit()).toBe(false)
  })
})

describe('Engine space', () => {
  it('makes one room on first use and hands every audio track the same one', () => {
    const ctx = createMockContext({ sampleRate: 48000 })
    const engine = createEngine({ context: asAudioContext(ctx), space: { decaySec: 1.5 } })
    const impulse = engine.spaceImpulse()
    expect(engine.spaceImpulse()).toBe(impulse)
    expect(impulse.duration).toBeCloseTo(1.52, 2)
    const voice = {
      buffer: ctx.createBuffer(2, 48000, 48000) as unknown as AudioBuffer,
      offsetSec: 0,
      durationSec: 1,
      fadeInSec: 0,
      fadeOutSec: 0,
      fadeCurve: 'linear' as const,
      spaceDb: -6,
    }
    const a = engine.addAudioTrack('a')
    const b = engine.addAudioTrack('b')
    a.play('k', voice, 0)
    b.play('k', voice, 0)
    // A room each, ahead of each track's own strip, on the one impulse.
    expect(ctx.convolvers).toHaveLength(2)
    expect(a.space?.buffer).toBe(impulse)
    expect(b.space?.buffer).toBe(impulse)
  })
})

describe('Engine.setSpace', () => {
  const voice = (ctx: ReturnType<typeof createMockContext>) => ({
    buffer: ctx.createBuffer(2, 48000, 48000) as unknown as AudioBuffer,
    offsetSec: 0,
    durationSec: 1,
    fadeInSec: 0,
    fadeOutSec: 0,
    fadeCurve: 'linear' as const,
    spaceDb: -6,
  })

  it('reports the room with every setting filled in', () => {
    const ctx = createMockContext({ sampleRate: 48000 })
    const engine = createEngine({ context: asAudioContext(ctx), space: { decaySec: 1.5 } })
    expect(engine.space).toEqual({ ...DEFAULT_SPACE, decaySec: 1.5 })
    expect(engine.spaceColour()).toEqual({ driveDb: 0, driftCents: 0, driftHz: 0.5 })
    engine.setSpace({ decaySec: 9, driveDb: 12 })
    expect(engine.space).toEqual({ ...DEFAULT_SPACE, decaySec: 9, driveDb: 12 })
    // Every setting left out is the stock room's again.
    engine.setSpace()
    expect(engine.space).toEqual(DEFAULT_SPACE)
  })

  it('makes a new impulse only when the room itself changed, and moves every sounding track', () => {
    vi.useFakeTimers()
    try {
      const ctx = createMockContext({ sampleRate: 48000 })
      const engine = createEngine({ context: asAudioContext(ctx) })
      const a = engine.addAudioTrack('a')
      const b = engine.addAudioTrack('b')
      const quiet = engine.addAudioTrack('quiet')
      a.play('k', voice(ctx), 0)
      b.play('k', voice(ctx), 0)
      const stock = engine.spaceImpulse()
      expect(ctx.convolvers).toHaveLength(2)

      // Drive alone: the same impulse, and a saturator in front of each room that sounds.
      engine.setSpace({ driveDb: 12 })
      expect(engine.spaceImpulse()).toBe(stock)
      expect(ctx.shapers).toHaveLength(2)
      expect(a.space?.buffer).toBe(stock)

      // A longer room: one new impulse, shared again.
      engine.setSpace({ driveDb: 12, decaySec: 8 })
      const long = engine.spaceImpulse()
      expect(long).not.toBe(stock)
      expect(long.duration).toBeCloseTo(8.02, 2)
      expect(a.space?.buffer).toBe(long)
      expect(b.space?.buffer).toBe(long)
      // A track that has sent nothing made nothing; it takes the room as it is when it first does.
      expect(quiet.space).toBeNull()
      quiet.play('k', voice(ctx), 0)
      expect(quiet.space?.buffer).toBe(long)
      engine.dispose()
    } finally {
      vi.useRealTimers()
    }
  })

  it('refuses once the engine is disposed', () => {
    const ctx = createMockContext({ sampleRate: 48000 })
    const engine = createEngine({ context: asAudioContext(ctx) })
    engine.dispose()
    expect(() => engine.setSpace({ decaySec: 2 })).toThrow()
  })
})

describe('Engine transport and scheduler', () => {
  it('owns one transport on the engine clock and a scheduler on the engine timers', () => {
    const ctx = createMockContext({ currentTime: 5 })
    const ticks: (() => void)[] = []
    const setIntervalFn = vi.fn((cb: () => void) => {
      ticks.push(cb)
      return ticks.length as unknown as ReturnType<typeof setInterval>
    })
    const clearIntervalFn = vi.fn()
    const engine = createEngine({
      context: asAudioContext(ctx),
      setIntervalFn,
      clearIntervalFn,
      tickMs: 100,
      loop: { enabled: true, lengthSec: 32 },
    })
    expect(engine.transport.state).toBe('stopped')
    expect(engine.transport.loop).toEqual({ enabled: true, lengthSec: 32 })
    expect(engine.scheduler.tickMs).toBe(100)

    engine.transport.start()
    expect(engine.transport.position().positionSec).toBe(0)
    expect(setIntervalFn).toHaveBeenCalledWith(expect.any(Function), 100)
    ctx.currentTime = 7
    expect(engine.transport.position().positionSec).toBe(2)

    engine.transport.stop({ fadeSec: 0.75 })
    expect(clearIntervalFn).toHaveBeenCalled()
    engine.dispose()
  })
})

describe('Engine joinClips', () => {
  // A 100 Hz wave made to loop, cut in two three eighths of the way through a cycle.
  const CUT = 6.00125

  /** Whether the second of two clips that lie end to end comes up from silence on a track of the engine. */
  async function secondComesUp(
    engineOptions: { joinClips?: boolean },
    trackOptions: { joinClips?: boolean } = {},
  ): Promise<boolean> {
    const ctx = createMockContext({ sampleRate: 48000 })
    const engine = createEngine({ context: asAudioContext(ctx), ...engineOptions })
    const sound = new MockAudioBuffer(1, 10 * ctx.sampleRate, ctx.sampleRate)
    const data = sound.getChannelData(0)
    for (let frame = 0; frame < data.length; frame += 1) {
      data[frame] = 0.5 * Math.sin(2 * Math.PI * (0.25 + (100 * frame) / ctx.sampleRate))
    }
    await engine.samples.load('s', sound as unknown as AudioBuffer)
    const track = engine.addAudioTrack('line', { lookaheadSec: 30, ...trackOptions })
    const piece = {
      sourceId: 's',
      fadeInSec: 0,
      fadeOutSec: 0,
      fadeCurve: 'linear' as const,
      gainDb: 0,
    }
    track.clips.set([
      { ...piece, id: 'a', startSec: 1, offsetSec: 0, durationSec: CUT },
      { ...piece, id: 'b', startSec: 1 + CUT, offsetSec: CUT, durationSec: 10 - CUT },
    ])
    engine.transport.start()
    engine.scheduler.tick()
    const second = track.voices()[1].gain as unknown as { gain: { events: { args: unknown[] }[] } }
    const level = second.gain.events[0].args[0]
    engine.dispose()
    return level === 0
  }

  it("is off unless asked for, and is every audio track's when the engine is asked", async () => {
    expect(await secondComesUp({})).toBe(false)
    expect(await secondComesUp({ joinClips: true })).toBe(true)
  })

  it('a track can say otherwise for itself', async () => {
    expect(await secondComesUp({ joinClips: true }, { joinClips: false })).toBe(false)
    expect(await secondComesUp({}, { joinClips: true })).toBe(true)
    // A track that says nothing of it, in so many words, is as the engine is.
    expect(await secondComesUp({ joinClips: true }, { joinClips: undefined })).toBe(true)
  })
})

describe('Engine instrument tracks', () => {
  it('hosts a NoteDevice, passes notes through and connects its output to the master', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx) })
    const node = ctx.createGain()
    const notes: string[] = []
    const device = {
      id: 'synth',
      input: node as unknown as AudioNode,
      output: node as unknown as AudioNode,
      params: {},
      setParam: () => {},
      getParam: () => 0,
      bypass: false,
      latencySec: 0,
      dispose: vi.fn(),
      noteOn: (id: number, hz: number, gain?: number) => notes.push(`on:${id}:${hz}:${gain}`),
      noteOff: (id: number) => notes.push(`off:${id}`),
    }
    const synth = engine.addInstrumentTrack('synth', { device })
    expect(node.connectCalls.calledWith(ctx.gains[0])).toBe(true)
    synth.noteOn(60, 440, 0.4)
    synth.noteOff(60)
    expect(notes).toEqual(['on:60:440:0.4', 'off:60'])
    expect(engine.instrument('synth')).toBe(synth)
    expect(() => engine.addInstrumentTrack('synth', { device })).toThrow(/already exists/)
    engine.dispose()
    expect(device.dispose).toHaveBeenCalledTimes(1)
    synth.noteOn(61, 466)
    expect(notes).toHaveLength(2)
  })

  it('hands what a finger does on a track to its instrument, if that has fingers', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx) })
    const node = ctx.createGain() as unknown as AudioNode
    const plain = {
      ...{ id: 'plain', input: node, output: node, params: {}, bypass: false, latencySec: 0 },
      ...{ setParam: () => {}, getParam: () => 0, dispose: vi.fn() },
      ...{ noteOn: () => {}, noteOff: () => {} },
    }
    const noteFinger = vi.fn()
    const track = engine.addInstrumentTrack('keys', { device: { ...plain, noteFinger } })
    track.noteOn(1, 440)
    track.noteFinger(1, 'bend', -2)
    track.noteOff(1)
    // It rings on, and can be moved while it does.
    track.noteFinger(1, 'press', 0.5)
    track.setDevice(plain)
    track.noteFinger(1, 'slide', 1)
    expect(noteFinger.mock.calls).toEqual([
      [1, 'bend', -2],
      [1, 'press', 0.5],
    ])
    engine.dispose()
    expect(() => track.noteFinger(1, 'bend', 1)).not.toThrow()
  })

  it('swaps the instrument on a track, releasing held notes and keeping the strip', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx) })
    const make = (id: string, notes: string[]) => {
      const node = ctx.createGain()
      return {
        id,
        input: node as unknown as AudioNode,
        output: node as unknown as AudioNode,
        params: {},
        setParam: () => {},
        getParam: () => 0,
        bypass: false,
        latencySec: 0,
        dispose: vi.fn(),
        noteOn: (note: number) => notes.push(`${id} on:${note}`),
        noteOff: (note: number) => notes.push(`${id} off:${note}`),
        node,
      }
    }
    const notes: string[] = []
    const pad = make('pad', notes)
    const bells = make('bells', notes)
    const track = engine.addInstrumentTrack('keys', { device: pad })
    track.strip.setLevel(0.5)
    expect(track.strip.sourceNodes).toEqual([pad.output])
    const disconnects = pad.node.disconnectCalls.count
    track.noteOn(60, 261.6)
    track.noteOn(64, 329.6)
    track.noteOff(64)

    expect(track.setDevice(bells)).toBe(pad)
    expect(track.device).toBe(bells)
    expect(notes).toEqual(['pad on:60', 'pad on:64', 'pad off:64', 'pad off:60'])
    expect(track.strip.sourceNodes).toEqual([bells.output])
    // The old output stays in the graph so the release it just started is heard.
    expect(pad.node.disconnectCalls.count).toBe(disconnects)
    expect(pad.node.isConnectedTo(track.strip.inputGainNode as unknown as MockAudioNode)).toBe(true)
    expect(pad.dispose).not.toHaveBeenCalled()
    expect(track.strip.level).toBe(0.5)

    track.noteOn(67, 392)
    expect(notes.at(-1)).toBe('bells on:67')
    expect(track.setDevice(bells)).toBe(bells)
    engine.dispose()
    expect(bells.dispose).toHaveBeenCalledTimes(1)
    expect(pad.dispose).not.toHaveBeenCalled()
    expect(track.setDevice(pad)).toBe(bells)
    expect(track.device).toBe(bells)
  })
})

describe('engine change events and latency (U24 hooks follow-up)', () => {
  it('reports every add/remove of tracks, groups, returns, live inputs, instruments and buses, then dispose', async () => {
    const ctx = createMockContext({ baseLatency: 0.005, outputLatency: 0.02 })
    const engine = createEngine({ context: asAudioContext(ctx) })
    const seen: unknown[] = []
    const unsubscribe = engine.onChange((change) => seen.push(change))

    engine.addBus('music')
    engine.addAudioTrack('pad')
    engine.addGroup('stems')
    engine.addLiveInputTrack('mic')
    engine.addElementTrack('bed')
    engine.removeTrack('pad')
    engine.removeGroup('stems')
    engine.removeLiveInputTrack('mic')
    engine.removeElementTrack('bed')
    engine.removeBus('music')
    engine.removeBus('music') // no-op: nothing to report

    expect(seen).toEqual([
      { kind: 'bus', action: 'added', name: 'music' },
      { kind: 'track', action: 'added', name: 'pad' },
      { kind: 'group', action: 'added', name: 'stems' },
      { kind: 'live-input', action: 'added', name: 'mic' },
      { kind: 'element-track', action: 'added', name: 'bed' },
      { kind: 'track', action: 'removed', name: 'pad' },
      { kind: 'group', action: 'removed', name: 'stems' },
      { kind: 'live-input', action: 'removed', name: 'mic' },
      { kind: 'element-track', action: 'removed', name: 'bed' },
      { kind: 'bus', action: 'removed', name: 'music' },
    ])
    expect(engine.liveInputs).toEqual([])
    expect(engine.returnTracks).toEqual([])
    expect(engine.instruments).toEqual([])

    seen.length = 0
    engine.dispose()
    expect(seen).toEqual([{ kind: 'dispose' }])
    unsubscribe()
    await Promise.resolve()
  })

  it('unsubscribe stops delivery', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx) })
    const seen: unknown[] = []
    const unsubscribe = engine.onChange((change) => seen.push(change))
    unsubscribe()
    engine.addBus('a')
    expect(seen).toEqual([])
    engine.dispose()
  })

  it('ioLatency() sums context base + output latency with the largest live-input latency', () => {
    const ctx = createMockContext({ baseLatency: 0.005, outputLatency: 0.02 })
    const engine = createEngine({ context: asAudioContext(ctx) })
    expect(engine.ioLatency()).toEqual({
      baseSec: 0.005,
      outputSec: 0.02,
      inputSec: 0,
      totalSec: 0.025,
      keptSec: 0,
    })

    const mic = engine.addLiveInputTrack('mic')
    const stream = {
      getAudioTracks: () => [{ getSettings: () => ({ latency: 0.012 }) }],
    } as unknown as MediaStream
    mic.attach(stream)
    expect(mic.inputLatencySec).toBe(0.012)
    const other = engine.addLiveInputTrack('line')
    other.attach(ctx.createGain() as unknown as AudioNode)
    expect(other.inputLatencySec).toBe(0)
    const latency = engine.ioLatency()
    expect(latency.inputSec).toBe(0.012)
    expect(latency.totalSec).toBeCloseTo(0.037)
    engine.dispose()
  })

  it('ioLatency() no longer counts the latency of a stream that was detached', () => {
    const ctx = createMockContext({ baseLatency: 0.005, outputLatency: 0.02 })
    const engine = createEngine({ context: asAudioContext(ctx) })
    const mic = engine.addLiveInputTrack('mic')
    const stream = {
      getAudioTracks: () => [{ getSettings: () => ({ latency: 0.2 }) }],
    } as unknown as MediaStream
    mic.attach(stream)
    expect(engine.ioLatency().inputSec).toBe(0.2)
    mic.detach()
    expect(mic.inputLatencySec).toBe(0)
    expect(engine.ioLatency()).toMatchObject({ inputSec: 0, totalSec: 0.025 })
    engine.dispose()
  })

  it('ioLatency() treats missing latency fields as zero', () => {
    const ctx = createMockContext()
    ;(ctx as { outputLatency?: number }).outputLatency = undefined
    const engine = createEngine({ context: asAudioContext(ctx) })
    expect(engine.ioLatency().totalSec).toBe(0)
    engine.dispose()
  })
})

describe('engine stretch tracks (U31 follow-up)', () => {
  it('adds, lists, removes and reports stretch tracks; names share the track namespace', () => {
    const ctx = createMockContext()
    const engine = createEngine({ context: asAudioContext(ctx) })
    const seen: unknown[] = []
    engine.onChange((change) => seen.push(change))
    const createStretch = () => Promise.reject(new Error('unused'))
    const warped = engine.addStretchTrack('warped', { createStretch })
    expect(engine.stretchTracks).toEqual([warped])
    expect(engine.stretchTrack('warped')).toBe(warped)
    expect(warped.strip.destinationTarget).toBe(engine.master)
    expect(() => engine.addAudioTrack('warped')).toThrow(/already exists/)
    expect(() => engine.addStretchTrack('warped', { createStretch })).toThrow(/already exists/)
    engine.addAudioTrack('plain')
    expect(() => engine.addStretchTrack('plain', { createStretch })).toThrow(/already exists/)
    expect(engine.latencyReport().paths.map((path) => path.key)).toContain('track/warped')
    // Retained like audio tracks: a hold exists before the first node asks for its sample.
    expect(engine.retainerFor(warped)).toBeDefined()
    engine.removeStretchTrack('warped')
    expect(engine.retainerFor(warped)).toBeUndefined()
    expect(engine.stretchTracks).toEqual([])
    expect(() => engine.stretchTrack('warped')).toThrow(/no stretch track/)
    expect(seen).toEqual([
      { kind: 'stretch-track', action: 'added', name: 'warped' },
      { kind: 'track', action: 'added', name: 'plain' },
      { kind: 'stretch-track', action: 'removed', name: 'warped' },
    ])
    engine.dispose()
  })
})
