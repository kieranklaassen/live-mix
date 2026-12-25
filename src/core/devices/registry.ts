// The device registry: id → static descriptor (metadata, param table, factory
// presets, version) + factory. The engine and any UI enumerate devices here
// and instantiate them uniformly, whether the DSP is a stock Web Audio graph,
// a WASM worklet, or something registered later (Faust, WAM). Registration is
// open: consumers call `register` with their own descriptors, and a factory
// may load its code lazily since `create` is always awaited.

import { type ParamModulation } from '../automation/param-modulation'
import { type ParamSpec } from '../params'
import { type Device, type DeviceMeterSpec } from './Device'
import {
  type Preset,
  type PresetTable,
  capturePreset,
  listPresets,
  presetParams,
  resolvePreset,
} from './presets'

/** Where a device's DSP runs. Open-ended for later hosts. */
export type DeviceKind = 'node' | 'wasm' | 'wam' | 'native' | (string & {})

/** Menu grouping for device lists. */
export type DeviceCategory =
  | 'eq'
  | 'dynamics'
  | 'repair'
  | 'delay'
  | 'reverb'
  | 'modulation'
  | 'pitch'
  | 'drive'
  | 'texture'
  | 'spatial'
  | 'utility'
  | 'instrument'
  | 'plugin'
  | 'other'

/** Every category in menu order, with the label a device list prints for it. */
export const DEVICE_CATEGORIES: readonly { id: DeviceCategory; label: string }[] = [
  { id: 'instrument', label: 'Instruments' },
  { id: 'reverb', label: 'Reverb' },
  { id: 'delay', label: 'Delay' },
  { id: 'texture', label: 'Texture' },
  { id: 'pitch', label: 'Pitch' },
  { id: 'modulation', label: 'Modulation' },
  { id: 'eq', label: 'EQ and filters' },
  { id: 'dynamics', label: 'Dynamics' },
  { id: 'repair', label: 'Repair' },
  { id: 'drive', label: 'Drive' },
  { id: 'spatial', label: 'Spatial' },
  { id: 'utility', label: 'Utility' },
  { id: 'plugin', label: 'Plug-ins' },
  { id: 'other', label: 'Other' },
]

/** Options every factory understands; factories may accept more (WASM asset overrides, …). */
export interface DeviceCreateOptions {
  /** Initial parameter values by name; anything omitted uses the spec default. */
  params?: Readonly<Record<string, number>>
  /**
   * An earlier `StatefulDevice.getState()` result to start from; `params` go
   * on top of it. A factory whose device keeps no such state ignores it.
   */
  state?: string
  /**
   * What moves parameters on the audio thread from the device's first block
   * on, by name (`ModulatedDevice.modulate`, without the message: an offline
   * render may be over before a message arrives). A factory whose device does
   * not move its own parameters ignores it, and so is a name the device lacks.
   */
  modulations?: Readonly<Record<string, ParamModulation>>
  /**
   * Make the device bypassed: it passes its input, as late as it reports,
   * from its first sample, with nothing to cross over from (an offline render
   * may be over before a bypass set afterwards is heard of). A factory that
   * does not read it returns a working device, which whoever asked then
   * bypasses as it would a playing one.
   */
  bypass?: boolean
}

export type DeviceFactory = (
  context: BaseAudioContext,
  options: DeviceCreateOptions,
) => Device | Promise<Device>

export interface DeviceDescriptor<P extends Record<string, ParamSpec> = Record<string, ParamSpec>> {
  /** Device type id, e.g. `'filter'`; equals `Device.id` of what `create` returns. */
  id: string
  /**
   * Ids the device went by before it was renamed. The registry finds it under
   * each of them (`has`, `get`, `describe`, `create`, `presets`), so a saved
   * score, patch or preset that names one still loads this device; `ids` and
   * `list` show only the id of today, and `resolveId` gives it.
   */
  formerIds?: readonly string[]
  /** Human-readable name for device lists. */
  name: string
  kind: DeviceKind
  category: DeviceCategory
  /** One sentence for a device browser: what it is and what it is for. */
  description?: string
  /** Bump when the param table changes incompatibly; presets record it. */
  version: number
  /** Static parameter table, readable before the device is instantiated. */
  params: P
  /**
   * The table is only known per instance (a hosted plug-in tells its
   * parameters once it is loaded): `params` holds what is known beforehand,
   * possibly nothing, and parameter names are not checked against it. The
   * device a factory returns carries the real table. Absent means false.
   */
  dynamicParams?: boolean
  /** Readings the device reports about its own work (see `MeteredDevice`), by name. Absent means none. */
  meters?: Readonly<Record<string, DeviceMeterSpec>>
  /** An instrument whose notes a finger can bend, press and slide one by one (`NoteDevice.noteFinger`). */
  fingers?: true
  /** Factory presets: name → partial param map. */
  presets?: PresetTable<P>
  /**
   * Names presets had before they were renamed: old name → the name of today.
   * `resolvePreset` follows it, so what was saved under an old name still
   * loads; a list of presets shows only the names of today.
   */
  formerPresets?: Readonly<Record<string, string>>
  /**
   * Presets that were retuned, under the name and with the settings they had
   * before: name → partial param map. A shipped name never changes what it
   * loads, because a saved score names its presets and must sound as it did;
   * the retuned preset goes on under a new name, and this one is kept here.
   * `resolvePreset` finds it; a list of presets does not show it.
   */
  retiredPresets?: PresetTable<P>
  /**
   * Shipped but over the CPU budget or otherwise not yet cleared for
   * production (see docs/devices.md); hosts may hide or label it. Absent
   * means false.
   */
  experimental?: boolean
  /**
   * Registered so documents that use it still render, but the thing behind it
   * is not there (a hosted plug-in on a machine without it): what `create`
   * returns is a stand-in, and pickers leave the device out. Absent means false.
   */
  unavailable?: boolean
  create: DeviceFactory
}

export interface DeviceCreateRequest extends DeviceCreateOptions {
  /** A factory preset by name, or any preset for this device; `params` win over it. */
  preset?: string | Preset
  /** Anything else is handed to the factory untouched (e.g. WASM `processorUrl`, `wasm`, `createNode`). */
  [option: string]: unknown
}

export interface DeviceFilter {
  kind?: DeviceKind
  category?: DeviceCategory
}

export type DeviceRegistryEvent =
  | { type: 'register'; descriptor: DeviceDescriptor }
  | { type: 'unregister'; descriptor: DeviceDescriptor }

export type DeviceRegistryListener = (event: DeviceRegistryEvent) => void

export interface RegisterOptions {
  /** Replace an existing descriptor with the same id instead of throwing. */
  replace?: boolean
}

/** Throws when a descriptor could not be presented or instantiated safely. */
export function validateDescriptor(descriptor: DeviceDescriptor): void {
  const { id } = descriptor
  if (!id) throw new Error('live-mix: device descriptor needs an id')
  if (!descriptor.name) throw new Error(`live-mix: device ${id} needs a name`)
  if (!Number.isInteger(descriptor.version) || descriptor.version < 1) {
    throw new Error(`live-mix: device ${id} needs an integer version ≥ 1`)
  }
  if (typeof descriptor.create !== 'function') {
    throw new Error(`live-mix: device ${id} needs a create factory`)
  }
  if (descriptor.formerIds?.some((former) => !former || former === id)) {
    throw new Error(`live-mix: device ${id} lists an empty former id or its own id as one`)
  }
  const entries = Object.entries(descriptor.params)
  if (entries.length === 0 && !descriptor.dynamicParams) {
    throw new Error(`live-mix: device ${id} has no parameters`)
  }
  const ids = new Set<number>()
  for (const [name, spec] of entries) {
    // Said only where something is wrong: every parameter of every device comes by here as the page opens.
    const where = (): string => `live-mix: device ${id} param "${name}"`
    if (ids.has(spec.id)) throw new Error(`${where()} reuses param id ${spec.id}`)
    ids.add(spec.id)
    if (!(spec.min < spec.max)) throw new Error(`${where()} needs min < max`)
    if (spec.default < spec.min || spec.default > spec.max) {
      throw new Error(`${where()} default ${spec.default} is outside [${spec.min}, ${spec.max}]`)
    }
    if (spec.taper === 'log' && spec.min <= 0) {
      throw new Error(`${where()} has a log taper but min ${spec.min} is not positive`)
    }
    // An empty list means "no labels" (WAM tables always carry the field).
    if (spec.choices !== undefined && spec.choices.length > 0) {
      const steps = spec.max - spec.min + 1
      if (!Number.isInteger(spec.min) || !Number.isInteger(spec.max)) {
        throw new Error(`${where()} has choices but a non-integer range`)
      }
      if (spec.choices.length !== steps) {
        throw new Error(`${where()} has ${spec.choices.length} choices for ${steps} steps`)
      }
    }
  }
  for (const preset of listPresets(descriptor)) {
    for (const [name, value] of Object.entries(preset.params)) {
      // Its own parameters only: `constructor` is on every object.
      const spec = Object.hasOwn(descriptor.params, name) ? descriptor.params[name] : undefined
      const where = (): string => `live-mix: device ${id} preset "${preset.name}"`
      if (!spec) throw new Error(`${where()} sets unknown param "${name}"`)
      if (!Number.isFinite(value) || value < spec.min || value > spec.max) {
        throw new Error(`${where()} sets "${name}" to ${value}, outside [${spec.min}, ${spec.max}]`)
      }
    }
  }
}

export class DeviceRegistry {
  private readonly descriptors = new Map<string, DeviceDescriptor>()
  /** Former id → the id of today (`DeviceDescriptor.formerIds`). */
  private readonly renamed = new Map<string, string>()
  private readonly listeners = new Set<DeviceRegistryListener>()

  constructor(initial: Iterable<DeviceDescriptor> = []) {
    for (const descriptor of initial) this.register(descriptor)
  }

  /** Add a descriptor; throws on a duplicate id unless `replace` is set. */
  register<P extends Record<string, ParamSpec>>(
    descriptor: DeviceDescriptor<P>,
    options: RegisterOptions = {},
  ): this {
    const generic = descriptor as DeviceDescriptor
    validateDescriptor(generic)
    if (this.descriptors.has(descriptor.id) && !options.replace) {
      throw new Error(`live-mix: device "${descriptor.id}" is already registered`)
    }
    this.forgetFormerIds(descriptor.id)
    this.descriptors.set(descriptor.id, generic)
    for (const former of generic.formerIds ?? []) this.renamed.set(former, descriptor.id)
    this.emit({ type: 'register', descriptor: generic })
    return this
  }

  /** Remove a descriptor by its id of today; its former ids go with it. */
  unregister(id: string): boolean {
    const descriptor = this.descriptors.get(id)
    if (!descriptor) return false
    this.descriptors.delete(id)
    this.forgetFormerIds(id)
    this.emit({ type: 'unregister', descriptor })
    return true
  }

  /**
   * The id a device goes by today: `id` itself when a device is registered
   * under it or nothing is known of it, else the id of the device that lists
   * it in `formerIds`. A registered id always wins over a former one.
   */
  resolveId(id: string): string {
    return this.descriptors.has(id) ? id : (this.renamed.get(id) ?? id)
  }

  /** Whether a device is registered under `id`, today's or a former one. */
  has(id: string): boolean {
    return this.descriptors.has(this.resolveId(id))
  }

  /** The descriptor registered under `id`, today's or a former one. */
  get(id: string): DeviceDescriptor | undefined {
    return this.descriptors.get(this.resolveId(id))
  }

  /** Like `get`, but throws for an unknown id. */
  describe(id: string): DeviceDescriptor {
    const descriptor = this.get(id)
    if (!descriptor) throw new Error(`live-mix: unknown device "${id}"`)
    return descriptor
  }

  /** Descriptors in registration order, optionally filtered by kind and category; each once, under its id of today. */
  list(filter: DeviceFilter = {}): DeviceDescriptor[] {
    return [...this.descriptors.values()].filter(
      (descriptor) =>
        (filter.kind === undefined || descriptor.kind === filter.kind) &&
        (filter.category === undefined || descriptor.category === filter.category),
    )
  }

  /** Every registered id of today, in registration order; former ids are not among them. */
  ids(): string[] {
    return [...this.descriptors.keys()]
  }

  /** Factory presets of one device, materialised. */
  presets(id: string): Preset[] {
    return listPresets(this.describe(id))
  }

  /**
   * Instantiate a device by id, today's or a former one. A `preset` (name or
   * object) seeds the params, explicit `params` override it, and every other
   * option reaches the factory untouched.
   */
  async create(
    id: string,
    context: BaseAudioContext,
    request: DeviceCreateRequest = {},
  ): Promise<Device> {
    const descriptor = this.describe(id)
    const { preset, params, ...rest } = request
    const seeded =
      preset === undefined ? {} : presetParams(descriptor, resolvePreset(descriptor, preset))
    const device = await descriptor.create(context, { ...rest, params: { ...seeded, ...params } })
    if (device.id !== descriptor.id) {
      device.dispose()
      throw new Error(`live-mix: device "${descriptor.id}" created a device with id "${device.id}"`)
    }
    return device
  }

  /** Snapshot a live device's params as a preset stamped with its descriptor version. */
  capturePreset(device: Device, name: string): Preset {
    return capturePreset(device, name, this.describe(device.id).version)
  }

  /** Subscribe to registrations; returns the unsubscribe function. */
  onChange(listener: DeviceRegistryListener): () => void {
    this.listeners.add(listener)
    return () => {
      this.listeners.delete(listener)
    }
  }

  private forgetFormerIds(id: string): void {
    for (const [former, current] of this.renamed) {
      if (current === id) this.renamed.delete(former)
    }
  }

  private emit(event: DeviceRegistryEvent): void {
    for (const listener of this.listeners) listener(event)
  }
}
