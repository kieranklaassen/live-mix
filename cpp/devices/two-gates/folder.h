#pragma once

// What makes the tone of one oscillator: a sine, a folder of six cells, and a
// second wave cut from the same sine.
//
// The folder. Six cells stand side by side on one input. Each is asleep until
// the input passes the point where its pair of diodes begins to conduct, and
// then pulls the output the other way, harder than the cells before it pushed.
// So the output turns round at every threshold, and a sine that is driven
// harder folds over itself up to six times on each side:
//
//   turns round at     0.62   1.72   2.90   4.12   5.40   6.75
//   and stands there  +0.62  -0.52  +0.68  -0.74  +0.82  -0.88
//
// A diode does not switch, it leans in: the current near its threshold grows
// along a curve. Each cell's corner is therefore the hyperbola
// (z + sqrt(z² + w²)) / 2, with w = 0.34, so wide that one corner has hardly
// ended where the next begins: the wave is laid in folds like cloth, with no
// crease, and each overtone past the last fold falls far under the one before.
//
// The two halves of the wave do not fold alike. A bias moves the input off
// its middle as it is driven (`bias_of`), as cells whose diodes are not a
// matched pair do: that brings the even harmonics in between the odd ones, and
// they come one after another as the drive rises.
//
// The note itself comes and goes in such a folder: at some drives the folds
// cancel it. A second path mixes the bare sine in to make up for it, here by a
// table of how much is missing, so that touch and Fold move the overtones and
// the note under them stands still.
//
// Aliasing. The curve is a table of straight pieces with its exact integral
// beside it, and what comes out is the mean of the curve over the step from
// the last input to this one (first-order antiderivative anti-aliasing), at
// twice the sample rate. The table is read in double precision: the
// difference of two integrals would lose its last digits in single.
//
// The other waves are made from the sine too, with no edge to correct: a
// square is the sine pressed flat, a pulse the tip of the sine, pressed flat,
// and a triangle its arc. They follow whatever bends the phase, and x / sqrt(1 +
// x²) has a mean over a step in closed form.

#include <cmath>

#include "../../kit/math.h"

namespace livemix {
namespace two_gates {

class FoldTable {
 public:
  static constexpr int kCells = 6;
  static constexpr double kTurnsAt[kCells] = {0.62, 1.72, 2.90, 4.12, 5.40, 6.75};
  static constexpr double kStands[kCells] = {0.62, -0.52, 0.68, -0.74, 0.82, -0.88};
  static constexpr double kKnee = 0.34;
  static constexpr double kReach = 9.0;  // the table's end, over the hardest drive and bias
  static constexpr int kSize = 3072;
  // The drive at Fold 0, where the sine stays under the first cell, and at 1.
  static constexpr float kRestDrive = 0.36f;
  static constexpr float kFullDrive = 7.2f;
  // How loud the overtones of the folder are beside the note itself: more so
  // the harder it is driven, or a note folded six times would sound no richer
  // than one folded twice.
  static float overtones_of(float drive) { return 1.25f + 0.26f * (drive - kRestDrive); }

  void init() {
    double slope[kCells + 1];
    slope[0] = 1.0;
    for (int c = 1; c < kCells; ++c) slope[c] = (kStands[c] - kStands[c - 1]) / (kTurnsAt[c] - kTurnsAt[c - 1]);
    slope[kCells] = 1.25;
    const double h = kReach / kSize;
    double area = 0.0;
    for (int i = 0; i <= kSize; ++i) {
      const double x = i * h;
      double y = x;
      for (int c = 0; c < kCells; ++c) {
        // Its mirror image is taken off, so the curve is odd to the last bit.
        y += (slope[c + 1] - slope[c]) * (corner(x - kTurnsAt[c]) - corner(-x - kTurnsAt[c]));
      }
      curve_[i] = y;
      if (i > 0) area += 0.5 * h * (curve_[i - 1] + y);
      area_[i] = area;
    }
    build_levels();
  }

  static float bias_of(float drive) {
    const float over = drive - kRestDrive;
    return 0.30f * over / (0.30f + over) + 0.030f * over;
  }

  // The curve at one input.
  double at(double x) const {
    const double a = std::fabs(x);
    const Place p = place(a);
    const double y = curve_[p.i] + (curve_[p.i + 1] - curve_[p.i]) * p.u;
    return x < 0.0 ? -y : y;
  }
  // The mean of the curve between two inputs.
  double mean(double x, double before) const {
    const double step = x - before;
    if (step < 1.0e-4 && step > -1.0e-4) return at(0.5 * (x + before));
    return (integral(x) - integral(before)) / step;
  }

  // What the drive does to a sine: the offset it leaves, how much of the note
  // itself is in it, and the gain that brings it back to one loudness.
  void levels(float drive, float* offset, float* note, float* gain) const {
    const float x = kit::clamp((drive - kRestDrive) * (kLevels / (kFullDrive - kRestDrive)), 0.0f, kLevels - 0.001f);
    const int i = static_cast<int>(x);
    const float u = x - static_cast<float>(i);
    *offset = offset_[i] + (offset_[i + 1] - offset_[i]) * u;
    *note = note_[i] + (note_[i + 1] - note_[i]) * u;
    *gain = gain_[i] + (gain_[i + 1] - gain_[i]) * u;
  }

 private:
  static constexpr int kLevels = 96;
  struct Place {
    int i;
    double u;
  };

  static double corner(double z) { return 0.5 * (z + std::sqrt(z * z + kKnee * kKnee)); }
  static Place place(double a) {
    double x = a * (kSize / kReach);
    if (!(x < kSize - 1.0e-6)) x = kSize - 1.0e-6;
    const int i = static_cast<int>(x);
    return {i, x - i};
  }
  double integral(double x) const {
    const Place p = place(std::fabs(x));
    const double h = kReach / kSize;
    return area_[p.i] + h * p.u * (curve_[p.i] + 0.5 * p.u * (curve_[p.i + 1] - curve_[p.i]));
  }

  void build_levels() {
    static constexpr int kPoints = 256;
    for (int i = 0; i <= kLevels; ++i) {
      const float drive = kRestDrive + (kFullDrive - kRestDrive) * static_cast<float>(i) / kLevels;
      const double bias = bias_of(drive);
      double sum = 0.0, square = 0.0, first = 0.0;
      for (int k = 0; k < kPoints; ++k) {
        const double sine = std::sin(2.0 * 3.14159265358979323846 * (k + 0.5) / kPoints);
        const double y = at(drive * sine + bias);
        sum += y;
        square += y * y;
        first += y * sine;
      }
      const double middle = sum / kPoints;
      first *= 2.0 / kPoints;
      const double above = 2.0 * (square / kPoints - middle * middle) - first * first;
      offset_[i] = static_cast<float>(middle);
      note_[i] = static_cast<float>(first);
      const double over = overtones_of(drive);
      gain_[i] = static_cast<float>(1.0 / std::sqrt(1.0 + 0.8 * over * over * (above > 0.0 ? above : 0.0)));
    }
  }

  double curve_[kSize + 1] = {};
  double area_[kSize + 1] = {};
  float offset_[kLevels + 1] = {};
  float note_[kLevels + 1] = {};
  float gain_[kLevels + 1] = {};
};

// sin(2π·phase) for a phase of 0 to 1, by a polynomial good to 6e-8. A table
// costs a conversion to a whole number, which WebAssembly is slow at.
inline float sine_of(float phase) {
  const float z = 0.25f - std::fabs(phase - 0.5f);
  const float u = z * z;
  const float cosine = 1.0f + u * (-19.7391792f + u * (64.9348952f + u * (-85.2436265f + u * 56.2430199f)));
  return std::copysign(cosine, 0.5f - phase);
}

// How hard the sine is pressed flat. A real edge takes its time, the same
// whatever the note, but never so long that the wave is a sine.
inline float edge_of(float hz) { return kit::clamp(5000.0f / hz, 2.0f, 20.0f); }
static constexpr float kSharper = 3.0f;  // the edges of the pulse
static constexpr float kTip = 0.98f;  // the pulse is where the sine stands over this: a sixteenth of the cycle

// The mean of x / sqrt(1 + x²) between two inputs.
inline float pressed(float a, float b) { return (a + b) / (std::sqrt(1.0f + a * a) + std::sqrt(1.0f + b * b)); }

// What the pulse leaves as an offset at an edge, and what brings the waves to
// the loudness of a sine.
struct EdgeLevels {
  float offset = 0.0f, pulse_gain = 1.0f, square_gain = 1.0f;
  void set(float edge) {
    static constexpr int kPoints = 32;
    float sum = 0.0f, power = 0.0f, flat = 0.0f;
    for (int k = 0; k < kPoints; ++k) {
      const float sine = kit::SineTable::lookup((static_cast<float>(k) + 0.5f) / kPoints);
      const float tip = kSharper * edge * (sine - kTip);
      const float y = tip / std::sqrt(1.0f + tip * tip);
      const float s = edge * sine / std::sqrt(1.0f + edge * edge * sine * sine);
      sum += y;
      power += y * y;
      flat += s * s;
    }
    offset = sum / kPoints;
    pulse_gain = 0.70f * kit::kSqrtHalf / std::sqrt(kit::max(1.0e-3f, power / kPoints - offset * offset));
    square_gain = 0.80f * kit::kSqrtHalf / std::sqrt(flat / kPoints);
  }
};

}  // namespace two_gates
}  // namespace livemix
