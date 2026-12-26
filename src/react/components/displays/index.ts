// Every stock device's display and the knobs that stand with it, by device
// id. One file per family holds the displays; this is where they meet.

import { type PlateFace } from '../plate-display'
import { CANON_FACES } from './canon'
import { AROUND_FACES } from './around'
import { DELAY_FACES } from './delay'
import { DISTANCE_FACES } from './distance'
import { DRIVE_FACES } from './drive'
import { DYNAMICS_FACES } from './dynamics'
import { EQ_FACES } from './eq'
import { FALLING_FACES } from './falling'
import { GLINTS_FACES } from './glints'
import { STRING_INSTRUMENT_FACES } from './instrument-strings'
import { AIR_INSTRUMENT_FACES } from './instrument-air'
import { BARS_INSTRUMENT_FACES } from './instrument-bars'
import { BODY_INSTRUMENT_FACES } from './instrument-bodies'
import { BOWED_INSTRUMENT_FACES } from './instrument-bowed'
import { GUITAR_INSTRUMENT_FACES } from './instrument-guitars'
import { KEYS_INSTRUMENT_FACES } from './instrument-keys'
import { KIT_INSTRUMENT_FACES } from './instrument-kits'
import { CLUB_KIT_INSTRUMENT_FACES } from './instrument-club-kit'
import { SUB_BASS_INSTRUMENT_FACES } from './instrument-sub-bass'
import { FM_BASS_INSTRUMENT_FACES } from './instrument-fm-bass'
import { ACID_BASS_INSTRUMENT_FACES } from './instrument-acid-bass'
import { STRING_BASS_INSTRUMENT_FACES } from './instrument-string-bass'
import { SAMPLE_INSTRUMENT_FACES } from './instrument-samples'
import { SUBTRACTIVE_INSTRUMENT_FACES } from './instrument-subtractive'
import { WAVE_INSTRUMENT_FACES } from './instrument-waves'
import { WIND_INSTRUMENT_FACES } from './instrument-winds'
import { FOG_FACES } from './fog'
import { GENERATIONS_FACES } from './generations'
import { TURN_INSTRUMENT_FACES } from './instrument-turns'
import { VOICE_INSTRUMENT_FACES } from './instrument-voices'
import { WEATHER_INSTRUMENT_FACES } from './instrument-weather'
import { WIRE_INSTRUMENT_FACES } from './instrument-wires'
import { TWIN_BARS_FACES } from './twin-bars'
import { IMPRINT_FACES } from './imprint'
import { GLIMMER_FACES } from './glimmer'
import { HAZE_FACES } from './haze'
import { HOWL_FACES } from './howl'
import { LIFT_FACES } from './lift'
import { LOOPS_FACES } from './loops'
import { MELT_FACES } from './melt'
import { MODULATION_FACES } from './modulation'
import { ORBITS_FACES } from './orbits'
import { OVERTONE_SINGER_FACES } from './overtone-singer'
import { PITCH_FACES } from './pitch'
import { PULSES_FACES } from './pulses'
import { PRISM_FACES } from './prism'
import { REVEAL_FACES } from './reveal'
import { REVERB_FACES } from './reverb'
import { SKIPPING_STONE_FACES } from './skipping-stone'
import { RING_FACES } from './ring'
import { SEASONS_FACES } from './seasons'
import { SCALE_FILTER_FACES } from './scale-filter'
import { SIFT_FACES } from './sift'
import { SINE_SHADOW_FACES } from './sine-shadow'
import { SIZE_FACES } from './size'
import { SPATIAL_FACES } from './spatial'
import { STRETCH_FACES } from './stretch'
import { STOPS_FACES } from './stops'
import { SPIRAL_FACES } from './spiral'
import { SPREAD_FACES } from './spread'
import { TAILS_FACES } from './tails'
import { TEXTURE_FACES } from './texture'
import { UNDERWATER_FACES } from './underwater'
import { WEATHER_FACES } from './weather'
import { WARP_FACES } from './warp'
import { VESSEL_FACES } from './vessel'
import { WEAR_FACES } from './wear'
import { CONSTELLATION_FACES } from './constellation'
import { BREATH_FACES } from './breath'
import { CURRENTS_FACES } from './currents'
import { MURMURATION_FACES } from './murmuration'
import { LATE_VIBRATO_FACES } from './late-vibrato'
import { COMMON_TONES_FACES } from './common-tones'
import { BOWLS_FACES } from './bowls'
import { BINAURAL_FACES } from './binaural'
import { BAND_PULSE_FACES } from './band-pulse'
import { ISOCHRONIC_FACES } from './isochronic'
import { EAR_SHIFT_FACES } from './ear-shift'
import { STILL_POINT_FACES } from './still-point'
import { WINDING_DOWN_FACES } from './winding-down'
import { BREATH_PACER_FACES } from './breath-pacer'
import { COLOURED_NOISE_FACES } from './coloured-noise'
import { TIERCE_BELLS_FACES } from './tierce-bells'
import { HAND_HORN_FACES } from './hand-horn'
import { WHEEL_AND_DOG_FACES } from './wheel-and-dog'
import { SILENT_KEYS_FACES } from './silent-keys'
import { BUZZING_BRIDGE_FACES } from './buzzing-bridge'
import { CHORD_CLOCK_FACES } from './chord-clock'
import { SETTING_GLASS_FACES } from './setting-glass'
import { SLOW_ACCORD_FACES } from './slow-accord'
import { WIRE_LANTERN_FACES } from './wire-lantern'
import { SINGING_SAND_FACES } from './singing-sand'
import { COMMON_AIR_FACES } from './common-air'
import { STANDING_WATER_FACES } from './standing-water'
import { RINGING_ORDER_FACES } from './ringing-order'
import { WALKING_VOICES_FACES } from './walking-voices'
import { UNSUNG_VOICE_FACES } from './unsung-voice'
import { DEEP_ROOTS_FACES } from './deep-roots'
import { SPUN_WIRE_FACES } from './spun-wire'
import { FLAME_ORGAN_FACES } from './flame-organ'
import { BRONZE_VOWELS_FACES } from './bronze-vowels'
import { TURNED_TIME_FACES } from './turned-time'
import { UNDERVOICE_FACES } from './undervoice'
import { DRY_BRUSH_FACES } from './dry-brush'
import { CLOSED_EYES_FACES } from './closed-eyes'
import { BENT_BLADE_FACES } from './bent-blade'
import { CLOCK_ROOM_FACES } from './clock-room'
import { RIDGE_LINES_FACES } from './ridge-lines'
import { NIGHT_DRUM_FACES } from './night-drum'
import { RETURNING_WAVE_FACES } from './returning-wave'
import { CLIMBING_GONG_FACES } from './climbing-gong'
import { ROSE_WINDOW_FACES } from './rose-window'
import { TWO_ECHOES_FACES } from './two-echoes'
import { PUNCH_DESK_FACES } from './punch-desk'
import { BROADCAST_DESK_FACES } from './broadcast-desk'
import { CLUB_MIXER_FACES } from './club-mixer'
import { CHANNEL_STRIP_FACES } from './channel-strip'
import { RIBBON_FACES } from './ribbon'
import { STRUCK_FILTERS_FACES } from './struck-filters'
import { ENSEMBLE_POLY_FACES } from './ensemble-poly'
import { STEP_LINE_FACES } from './step-line'
import { TWO_GATES_FACES } from './two-gates'
import { THREE_WAVES_FACES } from './three-waves'
import { VALVE_DESK_FACES } from './valve-desk'
import { FINGERTIP_FACES } from './fingertip'
import { IRON_DESK_FACES } from './iron-desk'
import { GLOW_ORGAN_FACES } from './glow-organ'
import { CASSETTE_DESK_FACES } from './cassette-desk'
import { GLUE_DESK_FACES } from './glue-desk'
import { SOLO_CELLO_FACES } from './solo-cello'
import { STRING_SECTION_FACES } from './string-section'
import { SOLO_VIOLIN_FACES } from './solo-violin'
import { SOLO_VIOLA_FACES } from './solo-viola'
import { DOUBLE_BASS_FACES } from './double-bass'

export const PLATE_FACES: Readonly<Record<string, PlateFace>> = {
  ...DYNAMICS_FACES,
  ...EQ_FACES,
  ...MODULATION_FACES,
  ...DELAY_FACES,
  ...LOOPS_FACES,
  ...REVERB_FACES,
  ...TAILS_FACES,
  ...WEAR_FACES,
  ...TEXTURE_FACES,
  ...PITCH_FACES,
  ...DRIVE_FACES,
  ...SPATIAL_FACES,
  ...FALLING_FACES,
  ...GLINTS_FACES,
  ...MELT_FACES,
  // The instruments.
  ...STRING_INSTRUMENT_FACES,
  ...GUITAR_INSTRUMENT_FACES,
  ...BOWED_INSTRUMENT_FACES,
  ...KEYS_INSTRUMENT_FACES,
  ...BARS_INSTRUMENT_FACES,
  ...WIND_INSTRUMENT_FACES,
  ...SUBTRACTIVE_INSTRUMENT_FACES,
  ...WAVE_INSTRUMENT_FACES,
  ...AIR_INSTRUMENT_FACES,
  ...SAMPLE_INSTRUMENT_FACES,
  ...KIT_INSTRUMENT_FACES,
  ...CLUB_KIT_INSTRUMENT_FACES,
  ...FOG_FACES,
  ...CONSTELLATION_FACES,
  ...SKIPPING_STONE_FACES,
  ...ORBITS_FACES,
  ...SUB_BASS_INSTRUMENT_FACES,
  ...FM_BASS_INSTRUMENT_FACES,
  ...ACID_BASS_INSTRUMENT_FACES,
  ...STRING_BASS_INSTRUMENT_FACES,
  ...GENERATIONS_FACES,
  ...DISTANCE_FACES,
  ...WIRE_INSTRUMENT_FACES,
  ...VOICE_INSTRUMENT_FACES,
  ...WEATHER_INSTRUMENT_FACES,
  ...TURN_INSTRUMENT_FACES,
  ...BODY_INSTRUMENT_FACES,
  ...TWIN_BARS_FACES,
  ...CANON_FACES,
  ...OVERTONE_SINGER_FACES,
  ...BREATH_FACES,
  ...CURRENTS_FACES,
  ...RING_FACES,
  ...UNDERWATER_FACES,
  ...PULSES_FACES,
  ...MURMURATION_FACES,
  ...WEATHER_FACES,
  ...LATE_VIBRATO_FACES,
  ...SEASONS_FACES,
  ...STRETCH_FACES,
  ...PRISM_FACES,
  ...SCALE_FILTER_FACES,
  ...SIFT_FACES,
  ...IMPRINT_FACES,
  ...COMMON_TONES_FACES,
  ...GLIMMER_FACES,
  ...SINE_SHADOW_FACES,
  ...WARP_FACES,
  ...STOPS_FACES,
  ...REVEAL_FACES,
  ...SIZE_FACES,
  ...HAZE_FACES,
  ...SPIRAL_FACES,
  ...AROUND_FACES,
  ...SPREAD_FACES,
  ...BOWLS_FACES,
  ...HOWL_FACES,
  ...LIFT_FACES,
  ...VESSEL_FACES,
  ...BINAURAL_FACES,
  ...BAND_PULSE_FACES,
  ...ISOCHRONIC_FACES,
  ...EAR_SHIFT_FACES,
  ...STILL_POINT_FACES,
  ...WINDING_DOWN_FACES,
  ...BREATH_PACER_FACES,
  ...COLOURED_NOISE_FACES,
  ...TIERCE_BELLS_FACES,
  ...HAND_HORN_FACES,
  ...WHEEL_AND_DOG_FACES,
  ...SILENT_KEYS_FACES,
  ...BUZZING_BRIDGE_FACES,
  ...CHORD_CLOCK_FACES,
  ...SETTING_GLASS_FACES,
  ...SLOW_ACCORD_FACES,
  ...WIRE_LANTERN_FACES,
  ...SINGING_SAND_FACES,
  ...COMMON_AIR_FACES,
  ...STANDING_WATER_FACES,
  ...RINGING_ORDER_FACES,
  ...WALKING_VOICES_FACES,
  ...UNSUNG_VOICE_FACES,
  ...DEEP_ROOTS_FACES,
  ...SPUN_WIRE_FACES,
  ...FLAME_ORGAN_FACES,
  ...BRONZE_VOWELS_FACES,
  ...TURNED_TIME_FACES,
  ...UNDERVOICE_FACES,
  ...DRY_BRUSH_FACES,
  ...CLOSED_EYES_FACES,
  ...BENT_BLADE_FACES,
  ...CLOCK_ROOM_FACES,
  ...RIDGE_LINES_FACES,
  ...NIGHT_DRUM_FACES,
  ...RETURNING_WAVE_FACES,
  ...CLIMBING_GONG_FACES,
  ...ROSE_WINDOW_FACES,
  ...TWO_ECHOES_FACES,
  ...PUNCH_DESK_FACES,
  ...BROADCAST_DESK_FACES,
  ...CLUB_MIXER_FACES,
  ...CHANNEL_STRIP_FACES,
  ...RIBBON_FACES,
  ...STRUCK_FILTERS_FACES,
  ...ENSEMBLE_POLY_FACES,
  ...STEP_LINE_FACES,
  ...TWO_GATES_FACES,
  ...THREE_WAVES_FACES,
  ...VALVE_DESK_FACES,
  ...FINGERTIP_FACES,
  ...IRON_DESK_FACES,
  ...GLOW_ORGAN_FACES,
  ...CASSETTE_DESK_FACES,
  ...GLUE_DESK_FACES,
  ...SOLO_CELLO_FACES,
  ...STRING_SECTION_FACES,
  ...SOLO_VIOLIN_FACES,
  ...SOLO_VIOLA_FACES,
  ...DOUBLE_BASS_FACES,
}
