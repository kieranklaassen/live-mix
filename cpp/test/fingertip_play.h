#pragma once

// The one Fingertip the harness plays, and the hand that plays it.

#include "../devices/fingertip/fingertip.h"

#include <initializer_list>

#include "fingertip_measure.h"

using livemix::Fingertip;
namespace p = livemix::fingertip;
static Fingertip device;
static char label[240];
static const char* kNames[] = {"air", "string", "throat", "glass", "skin"};

static double loudest(const Stereo& s) { return std::max(peak(s.left), peak(s.right)); }
static float note_hz(float midi) { return 440.0f * std::exp2((midi - 69.0f) / 12.0f); }
static float num(int choice) { return static_cast<float>(choice); }
static double cents(double hz, double reference) { return 1200.0 * std::log2(hz / reference); }
struct Setting { int id; float value; };
static void set(std::initializer_list<Setting> settings) {
  for (const Setting& s : settings) device.set_param(s.id, s.value);
}
static void check(bool good, const char* what) { EXPECT(good, what); }
template <typename... Values>
static void check(bool good, const char* format, Values... values) {
  std::snprintf(label, sizeof label, format, values...);
  EXPECT(good, label);
}
// The same, with its figures printed either way.
template <typename... Values>
static void tell(bool good, const char* format, Values... values) {
  std::snprintf(label, sizeof label, format, values...);
  std::printf("%s\n", label);
  EXPECT(good, label);
}
static std::vector<float> play(float hz, float gain, float seconds, int id = 1) {
  device.note_on(id, hz, gain);
  return mono(render(device, seconds, kRate));
}
// Keys struck together, the first of them under `id`.
static void strike(std::initializer_list<float> keys, int id = 1, float gain = 0.7f) {
  for (float key : keys) device.note_on(id++, note_hz(key), gain);
}
static void let_go(int from, int to) { for (int id = from; id <= to; ++id) device.note_off(id); }
static std::vector<float> on(float seconds) { return mono(render(device, seconds, kRate)); }
// As it comes, but for what lies under the finger.
static void born(int material) {
  device.init(kRate);
  device.set_param(p::kMaterial, num(material));
}
static void add(std::vector<float>& x, const std::vector<float>& y) { x.insert(x.end(), y.begin(), y.end()); }
// A finger that is easy to read: it neither shakes nor wanders nor leans.
static void plain(int material, float rate = kRate) {
  device.init(rate);
  set({{p::kMaterial, num(material)}, {p::kVibrato, 0.0f}, {p::kLife, 0.0f}, {p::kSwell, 0.0f}, {p::kAir, 0.3f},
       {p::kFront, 0.42f}, {p::kPress, 0.5f}, {p::kTouch, 0.7f}, {p::kTip, 0.4f}, {p::kAttack, 0.09f},
       {p::kRelease, 0.25f}, {p::kSlide, 0.16f}, {p::kSettle, 1.0f}, {p::kRing, 0.4f}, {p::kBody, 0.5f}, {p::kWidth, 0.6f}, {p::kFingers, num(Fingertip::kNearest)}});
}
static Stereo chord(float seconds = 6.0f) {
  strike({50, 57, 65, 72, 76}, 0, 0.77f);
  Stereo out = render(device, 0.75f * seconds, kRate);
  let_go(0, 4);
  return concat(out, render(device, 0.25f * seconds, kRate));
}
static double tone_of(const std::vector<float>& x, float key) { return db(tone_level(x, note_hz(key), kRate)); }
