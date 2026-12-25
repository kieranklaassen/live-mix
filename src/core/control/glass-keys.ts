// The keys on a sheet of glass: how many there are, side by side and in rows,
// and the note of each. Every semitone or only the notes of a scale; one row
// is a ribbon.

export interface GlassKeys {
  readonly columns: number
  readonly rows: number
  /**
   * The note of a key, a MIDI note number. Row 0 is the lowest row, column 0
   * the left one. A row goes on past both its ends, since a finger that slid
   * off the last key is still bending.
   */
  noteAt(row: number, column: number): number
}

export interface GlassKeysOptions {
  /** Keys side by side, and rows of them (default 1, a ribbon). */
  columns: number
  rows?: number
  /** The note of the lowest key. In a scale it is the first note of it from here up. */
  lowest: number
  /** Only these notes: semitones above `root` (0 is C), ascending from 0. Left out, every semitone. */
  steps?: readonly number[]
  root?: number
  /** How many keys further a row begins than the one below it: by default a fourth in both kinds. */
  rowKeys?: number
}

function count(value: number): number {
  return Number.isFinite(value) ? Math.max(1, Math.floor(value)) : 1
}

export function glassKeys(options: GlassKeysOptions): GlassKeys {
  const { lowest, root = 0 } = options
  const steps = options.steps?.length ? options.steps : null
  const rowKeys = options.rowKeys ?? (steps ? 3 : 5)
  const inScale = (degree: number): number => {
    if (!steps) return degree
    const octave = Math.floor(degree / steps.length)
    return root + 12 * octave + steps[degree - octave * steps.length]
  }
  let first = lowest
  if (steps) {
    first = Math.floor((lowest - root) / 12) * steps.length
    while (inScale(first) < lowest) first += 1
  }
  return {
    columns: count(options.columns),
    rows: count(options.rows ?? 1),
    noteAt: (row, column) => inScale(first + column + row * rowKeys),
  }
}

/** The note `column` keys along a row, a fraction of a key being as far between two notes. */
export function glassPitch(keys: GlassKeys, row: number, column: number): number {
  const whole = Math.floor(column)
  const from = keys.noteAt(row, whole)
  return column === whole ? from : from + (keys.noteAt(row, whole + 1) - from) * (column - whole)
}
