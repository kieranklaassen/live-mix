#pragma once
// What Step Line's harness measures with: the device, two ways of setting it
// up, a key struck and heard, and its pitch, level and corners read back.
#include "../devices/step-line/step_line.h"

#include <initializer_list>
#include <utility>

#include "support/test_kit.h"

using namespace testkit;
namespace p = livemix::step_line;
namespace rows = livemix::step_line_rows;

static livemix::StepLine device;
static const float kRate = 48000.0f;

using Set = std::initializer_list<std::pair<int, float>>;

static float key_hz(double note) { return static_cast<float>(440.0 * std::exp2((note - 69.0) / 12.0)); }
static double cents(double hz, double reference) { return 1200.0 * std::log2(hz / reference); }
static size_t at(double seconds, double rate = kRate) { return static_cast<size_t>(seconds * rate); }

static void setup(Set set, float rate = kRate) {
  device.init(rate);
  for (const auto& s : set) device.set_param(s.first, s.second);
}

// One source, no envelope, no movement, filter open: each check changes only
// what it is about.
static void plain(Set set = {}, float rate = kRate) {
  device.init(rate);
  for (const auto& s : Set{{p::kSaw, 1.0f}, {p::kPulse, 0.0f}, {p::kSub, 0.0f}, {p::kSubShape, 0.0f}, {p::kNoise, 0.0f},
                           {p::kWidthBy, 0.0f}, {p::kWidth, 0.0f}, {p::kCutoff, 8000.0f}, {p::kResonance, 0.0f},
                           {p::kEnvAmount, 0.0f}, {p::kKeyFollow, 0.0f}, {p::kWobble, 0.0f}, {p::kHold, 1.0f},
                           {p::kSustain, 1.0f}, {p::kAttack, 0.003f}, {p::kRelease, 0.02f}, {p::kGlide, 0.0f},
                           {p::kOffTune, 0.0f}, {p::kVolume, 0.0f}}) {
    device.set_param(s.first, s.second);
  }
  for (const auto& s : set) device.set_param(s.first, s.second);
}

static std::vector<float> play(float seconds, float rate = kRate, int block = kBlock) {
  return render(device, seconds, rate, block).left;
}
// A key struck and heard, on what is set or on the plain sound with `set` on it.
static std::vector<float> struck(float hz, float seconds, float gain = 0.7f) {
  device.note_on(1, hz, gain);
  return play(seconds);
}
static std::vector<float> heard(Set set, float hz, float seconds, float gain = 0.7f) {
  plain(set);
  return struck(hz, seconds, gain);
}
static void add(std::vector<float>& to, const std::vector<float>& more) {
  to.insert(to.end(), more.begin(), more.end());
}

// Pitch near a known one, to a few hundredths of a cent.
static double pitch(const std::vector<float>& x, double hz, size_t from, size_t count, double span = 120.0,
                    double rate = kRate) {
  double best = hz, most = -1.0, step = span / 24.0;
  for (int round = 0; round < 5; ++round) {
    const double centre = best;
    const int reach = round > 0 ? 4 : 12;
    for (int i = -reach; i <= reach; ++i) {
      const double f = centre * std::exp2(i * step * 2.0 / 1200.0);
      const double level = tone_level(x, f, rate, from, from + count);
      if (level > most) best = f;
      most = std::max(most, level);
    }
    step *= 0.25;
  }
  return best;
}
static double off_by(const std::vector<float>& x, double hz, double from, double count, double span = 120.0) {
  return cents(pitch(x, hz, at(from), at(count), span), hz);
}
static void let_go(int id, float seconds) {
  device.note_off(id);
  play(seconds);
}
// One key after another at even times: each is the note it should be.
static void follows(const std::vector<float>& x, const std::vector<float>& notes, double step, double from,
                    double count, const char* label) {
  for (size_t i = 0; i < notes.size(); ++i) {
    EXPECT_NEAR(off_by(x, key_hz(notes[i]), step * static_cast<double>(i) + from, count, 90.0), 0.0, 3.0, label);
  }
}
static double level_db(const std::vector<float>& x, double hz, size_t from, size_t to) {
  return db(tone_level(x, hz, kRate, from, to));
}

// The sharpest corner in a stretch, against the loudness around it: a click is
// one that its neighbourhood does not have.
static double corner(const std::vector<float>& x, size_t from, size_t to) {
  double worst = 0.0;
  for (size_t i = std::max<size_t>(from, 3); i < std::min(to, x.size()); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]));
  }
  return worst;
}
