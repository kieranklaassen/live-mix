#pragma once

// One of the two oscillators with its folder and its gate: all of what one
// panel of such an instrument has on it. What it plays, and how hard, is
// worked out every kPeriod samples by the device (two_gates.h) and glides
// here in between.

#include <cmath>
#include <cstdint>

#include "../../kit/lfo.h"
#include "../../kit/math.h"
#include "../../kit/smooth.h"
#include "folder.h"
#include "gate.h"
#include "hand.h"

namespace livemix {
namespace two_gates {

static constexpr int kPeriod = 16;  // samples from one look at the controls to the next

// Goes in a straight line from one look at the controls to the next.
struct Line {
  float value = 0.0f, step = 0.0f, goal = 0.0f;
  void snap(float v) {
    value = goal = v;
    step = 0.0f;
  }
  void aim(float v) {
    value = goal;
    goal = v;
    step = (goal - value) * (1.0f / kPeriod);
  }
  float next() { return value += step; }
};

// What a stroke draws by chance, each -1..1.
struct Draw {
  float fold = 0.0f, light = 0.0f, length = 0.0f;
};

struct Oscillator {
  // --- what it plays
  int id = 0;
  bool placed = false;       // it has been given a note
  bool shared = true;        // it is the second, and plays the first one's key
  Finger finger;
  float key_octave = 7.78f;  // the key's note, octaves over 1 Hz
  float stroke = 0.0f;       // how hard the lamp was struck, 0..1
  float accent = 0.0f;
  Draw draw;

  kit::Smoother pitch;       // octaves over 1 Hz
  kit::Smoother offset;      // Tune 2, octaves
  kit::Smoother bend;        // the finger's, octaves
  kit::Smoother pressing;    // how hard the finger lies, 0..1
  kit::Smoother pressed;     // 0 as it was struck, 1 the finger says how loud
  kit::Smoother slide;
  kit::Smoother touch;       // the key's gain, after a second stroke too
  kit::Smoother loud;        // Level 2
  kit::Drift pitch_drift, fold_drift;

  // --- the wave
  double phase = 0.0;        // cycles. In double: the two keep their places for hours
  Line turn;                 // of a cycle in one sample at twice the rate
  float before = 0.0f;       // the last sine
  float input_before = 0.0f;
  Line drive, bias, offset_out, note, level, over;
  Line folded, triangle, square, pulse, edge, pulse_offset;
  float edge_hz = 0.0f;
  float summer = 1.0f, round = 0.0f;  // the folder's own low-pass
  float wire = 1.0f, rounder = 0.0f;  // and the slighter one of what follows it
  EdgeLevels edges;

  // --- the gate
  Lamp lamp;
  float held_for = 0.0f, leans = 0.7f, lean_now = 0.0f;
  Lamp::Times times;
  LightCell cell;
  LightCell::Rates rates;
  GateFilter filter;
  float cell_slow = 1.0f;
  float light_before = 0.0f;
  Line pressed_light;        // the finger's part of the lamp's voltage
  Line struck_light;         // what the stroke's part is scaled by

  // A cell with a long memory conducts a little for many seconds after the
  // last of its note has gone under anything that can be heard.
  bool lit() const {
    return lamp.on() || pressed_light.goal > 1.0e-3f || pressing.target > 1.0e-3f || (!cell.dark() && heard > kSilent);
  }
  static constexpr float kSilent = 1.0e-6f;
  float heard = 0.0f;  // the peak of what the gate lets out, falling slowly

  // The gate is dark and the wave stands still. Its next note begins at the
  // same place each time.
  void rest() {
    phase = 0.0;
    before = 0.0f;
    input_before = 0.0f;
    round = 0.0f;
    rounder = 0.0f;
    lamp.reset();
    held_for = 0.0f;
    lean_now = 0.0f;
    cell.reset();
    filter.reset();
    light_before = 0.0f;
    heard = 0.0f;
    pressed_light.snap(0.0f);
    fresh = true;
  }
  bool fresh = true;  // the next look at the controls is the first of a note: nothing glides to it

  void set_time(float control_rate) {
    pitch.set_time(0.0f, control_rate);
    offset.set_time(0.005f, control_rate);
    bend.set_time(0.004f, control_rate);
    pressing.set_time(0.005f, control_rate);
    pressed.set_time(0.008f, control_rate);
    slide.set_time(0.005f, control_rate);
    touch.set_time(0.004f, control_rate);
    loud.set_time(0.005f, control_rate);
  }
  void snap_all() {
    kit::Smoother* const all[] = {&pitch, &offset, &bend, &pressing, &pressed, &slide, &touch, &loud};
    for (kit::Smoother* s : all) s->snap(s->target);
  }

  // Where the finger has moved to, and with what `weight` it lies on the lamp.
  // Once it has pressed a held key, or leans on a struck one, it says how loud.
  void finger_to(bool down, float weight, bool held) {
    bend.set_target(finger.bend * (1.0f / 12.0f));
    slide.set_target(finger.slide);
    pressed.set_target((held ? finger.press >= 0.0f : weight > 0.0f) ? 1.0f : 0.0f);
    if (down) pressing.set_target(weight);
  }

  // A key that is held is not held still. The hand leans in until about
  // `leans` seconds after the stroke and gives way slowly after that: 1 at the
  // most it can lean, -0.5 where it comes to rest.
  void lean(float seconds) {
    if (!lamp.kept()) {
      if (lamp.level() > 0.999f) held_for = 0.0f, lean_now += 0.2f * (0.0f - lean_now);
      return;  // a note that is let go keeps what the hand last did
    }
    held_for += seconds;
    const float part = held_for / leans;
    const float aim = 1.0f - std::exp(-part * part) - 1.5f * (1.0f - std::exp(-part * (1.0f / 6.0f)));
    lean_now += 0.05f * (aim - lean_now);
  }

  // The lamp's voltage and the cell under it, once a sample.
  float shine() {
    const float struck = lamp.next(times) * struck_light.next();
    const float voltage = kit::max(struck, pressed_light.next());
    return cell.next(voltage * voltage, rates);
  }

  // One sample at twice the rate: the sine at `bent` cycles off its place,
  // folded, with the other wave beside it.
  float wave(const FoldTable& table, float bent, float* sine_out) {
    float at = static_cast<float>(phase) + bent;
    at -= std::floor(at);
    const float sine = sine_of(at);
    *sine_out = sine;
    const float middle = 0.5f * (sine + before);
    const float input = drive.value * sine + bias.value;
    float y = 0.0f;
    if (folded.value > 0.0f || folded.goal > 0.0f) {
      const float fold = static_cast<float>(table.mean(input, input_before)) - offset_out.value - note.value * middle;
      // The amplifier that adds the cells up has a capacitor across it.
      round += summer * (fold - round);
      rounder += wire * (round - rounder);
      y = folded.value * (level.value * middle + over.value * rounder);
    }
    if (triangle.value > 0.0f || triangle.goal > 0.0f) {
      // The first five harmonics of a triangle, each where it belongs, and none above.
      const float u = middle * middle;
      y += triangle.value * middle *
           (0.67676f + u * (-0.56267f + u * (2.98904f + u * (-4.70530f + u * 2.56178f))));
    }
    if (square.value > 0.0f || square.goal > 0.0f) {
      y += square.value * pressed_flat(edge.value * sine, edge.value * before);
    }
    if (pulse.value > 0.0f || pulse.goal > 0.0f) {
      const float e = kSharper * edge.value;
      y += pulse.value * (pressed_flat(e * (sine - kTip), e * (before - kTip)) - pulse_offset.value);
    }
    before = sine;
    input_before = input;
    return y;
  }
  static float pressed_flat(float a, float b) { return two_gates::pressed(a, b); }

  void turn_by(double step) {
    phase += step;
    phase -= std::floor(phase);
  }
};

}  // namespace two_gates
}  // namespace livemix
