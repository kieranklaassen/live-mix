// Native harness for Fingertip (cpp/devices/fingertip). The conformance pass
// covers silence, stealing, parameter abuse and other sample rates; the rest
// measures what makes it a finger: that a light touch sounds and a hard one
// opens, how far the material turns along the surface, where a slide goes and
// lands, how the shaking comes, what a caught key does, how a held note leans
// and gives way, what a real finger moves, and the faults instruments have had.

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

static void test_pitch() {
  for (int m = 0; m < 5; ++m) {
    double worst = 0.0;
    for (float front : {0.0f, 0.5f, 1.0f}) for (float key : {38.0f, 52.0f, 66.0f, 80.0f}) {
      plain(m);
      device.set_param(p::kFront, front);
      const std::vector<float> x = play(note_hz(key), 0.7f, 1.6f);
      worst = std::max(worst, std::fabs(cents(pitch_near(x, note_hz(key), at(0.7), at(0.8)), note_hz(key))));
    }
    tell(worst < 3.0, "%s: in tune, %.2f cents off at the most", kNames[m], worst);
  }
}
static void test_touch() {
  for (int m = 0; m < 5; ++m) {
    // The slightest touch there is.
    double least = 0.0;
    for (float key : {48.0f, 64.0f, 80.0f}) {
      plain(m);
      set({{p::kTouch, 1.0f}, {p::kVolume, 0.0f}});
      least = std::min(least, db(rms(play(note_hz(key), 0.02f, 1.0f), at(0.05))));
    }
    tell(least > -72.0, "%s: the slightest touch sounds, %.0f dB", kNames[m], least);
    // Pressing harder is louder at every step, and opens the tone.
    std::vector<double> loud, open;
    for (int i = 0; i <= 6; ++i) {
      plain(m);
      set({{p::kPress, num(i) / 6.0f}, {p::kAir, 0.0f}});
      const std::vector<float> x = play(note_hz(57.0f), 0.7f, 1.4f);
      loud.push_back(db(rms(x, m == 4 ? 0 : at(0.5))));
      open.push_back(above(x, 800.0, at(0.9)));
    }
    bool climbs = true;
    for (size_t i = 1; i < loud.size(); ++i) climbs = climbs && loud[i] > loud[i - 1] - 0.05;
    tell(climbs && loud[6] - loud[0] > 12.0 && open[6] - open[0] > 5.0, "%s: harder is louder at every step, %.1f dB in all, and opens the tone by %.1f dB", kNames[m], loud[6] - loud[0], open[6] - open[0]);
  }
}
static void test_surface() {
  std::vector<Print> middle;
  for (int m = 0; m < 5; ++m) {
    Print ends[2];
    for (int end = 0; end < 2; ++end) {
      plain(m);
      device.set_param(p::kFront, num(end));
      ends[end] = print_of(chord());
    }
    const double apart = distance(ends[0], ends[1]);
    tell(apart > 6.0, "%s: the front is another material than the back, %.1f dB", kNames[m], apart);
    plain(m);
    middle.push_back(print_of(chord()));
  }
  for (size_t a = 0; a < 5; ++a) for (size_t b = a + 1; b < 5; ++b) {
    const double apart = distance(middle[a], middle[b]);
    tell(apart > 3.0, "%s and %s are %.1f dB apart", kNames[a], kNames[b], apart);
  }
}
// The pitch of the first finger, once every 64 samples.
static std::vector<double> path(float seconds) {
  std::vector<double> out;
  for (size_t i = 0; i < at(seconds); i += 64) device.process(64), out.push_back(device.meter(0));
  return out;
}
// Samples of 64 between two parts of the way to `to`.
static double took_from(const std::vector<double>& way, float from, float to, double begin, double end) {
  double count = 0.0;
  for (double hz : way) {
    const double gone = cents(hz, note_hz(from)) / cents(note_hz(to), note_hz(from));
    count += gone > begin && gone < end ? 1.0 : 0.0;
  }
  return count * 64.0 / kRate;
}
static void test_slides() {
  // The way: longer for a further key, quick to leave and slow to settle.
  double took[3] = {};
  const float to[3] = {59.0f, 64.0f, 76.0f};
  for (int i = 0; i < 3; ++i) {
    plain(Fingertip::kAirPipe);
    play(note_hz(57.0f), 0.7f, 0.5f);
    device.note_on(2, note_hz(to[i]), 0.7f);
    const std::vector<double> way = path(0.6f);
    took[i] = took_from(way, 57.0f, to[i], 0.05, 0.95);
    const double half = took_from(way, 57.0f, to[i], 0.05, 0.5) / took[i], off = cents(way.back(), note_hz(to[i]));
    check(half > 0.2 && half < 0.5, "a slide is halfway after %.2f of its time", half);
    check(std::fabs(off) < 1.0, "a sure finger stops on the key, %.2f cents off", off);
  }
  tell(took[0] > 0.02 && took[1] > 1.25 * took[0] && took[2] > 1.15 * took[1], "a longer way takes longer: a tone %.3f, a fifth %.3f, an octave and more %.3f s", took[0], took[1], took[2]);
  // Where it lands, what the ear makes of it, and that no two joins of a line
  // are alike: neither how long the way takes nor how far the finger lifts.
  double error[2] = {};
  std::vector<double> times, turns, dips;
  for (int settle = 0; settle < 2; ++settle) {
    plain(Fingertip::kAirPipe);
    set({{p::kSettle, num(settle)}, {p::kLife, 0.35f}});
    const float keys[] = {57.0f, 59.0f, 60.0f, 62.0f, 64.0f, 62.0f, 60.0f, 59.0f};
    device.note_on(0, note_hz(keys[0]), 0.7f);
    render(device, 0.4f, kRate);
    for (int i = 1; i <= 24; ++i) {
      const float was = keys[(i - 1) % 8], now = keys[i % 8];
      device.note_on(i, note_hz(now), 0.7f);
      device.note_off(i - 1);
      std::vector<double> way;
      double least = 9.0;
      for (int k = 0; k < 600; ++k) device.process(64), way.push_back(device.meter(0)), least = std::min(least, static_cast<double>(device.meter(1)));
      error[settle] += std::fabs(cents(way.back(), note_hz(now))) / 24.0;
      times.push_back(std::log2(took_from(way, was, now, 0.25, 0.75) + 0.001));
      dips.push_back(-27.0 * std::log10(least / device.meter(1)));
      if (i > 1) turns.push_back(std::exp2(std::fabs(times.back() - times[times.size() - 2])));
    }
  }
  std::sort(turns.begin(), turns.end()), std::sort(times.begin(), times.end()), std::sort(dips.begin(), dips.end());
  tell(error[0] > 4.0 && error[0] < 18.0 && error[1] < 4.0, "a finger lands %.1f cents off and settles to %.1f", error[0], error[1]);
  tell(turns[turns.size() / 2] > 1.6 && turns.back() > 3.0, "one join takes %.1f times as long as the one before in the middle, %.1f at the most", turns[turns.size() / 2], turns.back());
  tell(times[24] > std::log2(0.008) && times[24] < std::log2(0.04) && dips[5] < 2.5 && dips[43] > 4.0, "the middle of a step takes %.0f ms, and it lifts by %.1f to %.1f dB", 1000.0 * std::exp2(times[24]), dips[5], dips[43]);
  // One finger or two: by the time between the keys, and by Fingers.
  struct Case { float gap; int fingers; bool two; } cases[] = {{0.03f, Fingertip::kNearest, true}, {0.09f, Fingertip::kNearest, false}, {0.03f, Fingertip::kOne, false}, {0.09f, Fingertip::kEach, true}};
  for (const Case& c : cases) {
    plain(Fingertip::kGlass);
    device.set_param(p::kFingers, num(c.fingers));
    play(note_hz(57.0f), 0.7f, c.gap);
    device.note_on(2, note_hz(64.0f), 0.7f);
    on(0.5f);
    const std::vector<float> x = on(0.4f);
    const double first = tone_level(x, note_hz(57.0f), kRate), second = tone_level(x, note_hz(64.0f), kRate);
    check((first > 0.25 * second) == c.two && second > 0.005, "%.0f ms apart, fingers %d: %.1f and %.1f dB", 1000.0 * c.gap, c.fingers, db(first), db(second));
  }
  // Of two fingers the nearest goes, and it goes back to the key left under it.
  plain(Fingertip::kAirPipe);
  strike({48.0f, 60.0f});
  on(0.3f);
  strike({62.0f}, 3);
  on(0.4f);
  std::vector<float> x = on(0.4f);
  check(tone_level(x, note_hz(48.0f), kRate) > 0.01 && tone_level(x, note_hz(62.0f), kRate) > 0.01 && tone_level(x, note_hz(60.0f), kRate) < 0.002, "the nearest finger slides, the other stays");
  device.note_off(3);
  on(0.4f);
  x = on(0.4f);
  check(tone_level(x, note_hz(60.0f), kRate) > 0.01, "a finger goes back to the key that is still down");
}
static void test_vibrato() {
  double wide[2] = {};
  for (int slow = 0; slow < 2; ++slow) {
    plain(Fingertip::kString);
    set({{p::kVibrato, 0.6f}, {p::kLife, 0.4f}, {p::kVibratoRate, slow ? 2.5f : 6.0f}, {p::kVibratoDelay, 0.6f}});
    device.note_on(1, 220.0f, 0.7f);
    const std::vector<double> way = path(6.0f);
    double early = 0.0, sum = 0.0;
    std::vector<double> turns, lengths;
    double top = 0.0, last = 0.0;
    for (size_t k = 0; k < way.size(); ++k) {
      const double off = cents(way[k], 220.0), t = static_cast<double>(k) * 64.0 / kRate;
      if (t > 0.1 && t < 0.6) early = std::max(early, std::fabs(off));
      if (t < 2.0) continue;
      sum += off;
      top = std::max(top, off);
      if (k > 0 && off <= 0.0 && cents(way[k - 1], 220.0) > 0.0) {
        if (last > 0.0) turns.push_back(top), lengths.push_back(t - last);
        last = t, top = 0.0;
      }
    }
    sum /= static_cast<double>(way.size()) - 2.0 * kRate / 64.0;
    const double spread = spread_of(turns), uneven = spread_of(lengths);
    wide[slow] = mean_of(turns);
    tell(early < 0.35 * wide[slow], "vibrato of %.2f a second comes late: %.1f cents before, %.1f after", 1.0 / mean_of(lengths), early, wide[slow]);
    tell(spread > 0.04 && uneven > 0.015, "no two turns are alike: %.3f in width and %.3f in length", spread, uneven);
    tell(std::fabs(sum) < 4.0, "the middle of the vibrato is the note, %.1f cents off", sum);
  }
  check(wide[1] > 1.3 * wide[0], "a slow roll goes further: %.1f against %.1f cents", wide[1], wide[0]);
  // The tone turns with it: the light over 800 Hz moves within a turn.
  double moves[2] = {};
  for (int shaken = 0; shaken < 2; ++shaken) {
    plain(Fingertip::kString);
    set({{p::kVibrato, shaken ? 0.8f : 0.0f}, {p::kVibratoRate, 3.0f}, {p::kVibratoDelay, 0.0f}, {p::kAir, 0.0f}});
    const std::vector<float> x = play(220.0f, 0.7f, 3.0f);
    double low = 0.0, high = -200.0;
    for (int i = 0; i < 24; ++i) {
      double g = 0.0, all = 0.0;
      for (int h = 1; h <= 12; ++h) {
        const double v = tone_level(x, 220.0 * h, kRate, at(1.5 + 0.05 * i), at(1.55 + 0.05 * i));
        all += v * v, g += h >= 4 ? v * v : 0.0;
      }
      const double light = 10.0 * std::log10(g / all);
      low = std::min(low, light), high = std::max(high, light);
    }
    moves[shaken] = high - low;
  }
  tell(moves[1] > moves[0] + 1.0, "vibrato colours the tone: %.1f against %.1f dB", moves[1], moves[0]);
}
static double tone_of(const std::vector<float>& x, float key) { return db(tone_level(x, note_hz(key), kRate)); }
static void test_caught() {
  // Keys before, one let go before, one after; then a line on top; then off.
  plain(Fingertip::kAirPipe);
  strike({43.0f, 50.0f, 59.0f});
  on(0.5f);
  device.note_off(3);
  on(0.6f);
  device.set_param(p::kHold, num(Fingertip::kCaughtNow));
  on(0.2f);
  let_go(1, 2);
  std::vector<float> x = on(1.0f);
  const double held = std::min(tone_of(x, 43.0f), tone_of(x, 50.0f)), left = tone_of(x, 59.0f);
  check(held > -45.0 && left < held - 30.0, "keys that were down stay (%.0f dB), one let go before does not (%.0f)", held, left);
  check(device.meter(20) == 2.0f, "two keys are caught");
  double least = 0.0;
  const float line[] = {68.0f, 70.0f, 66.0f, 73.0f};  // no harmonic of the caught ones
  for (int i = 0; i < 4; ++i) {
    device.note_on(10 + i, note_hz(line[i]), 0.7f);
    if (i) device.note_off(9 + i);
    on(0.3f);
    x = on(0.4f);
    least = std::min({least, tone_of(x, 43.0f), tone_of(x, 50.0f), tone_of(x, line[i])});
    if (i) check(tone_of(x, line[i - 1]) < tone_of(x, line[i]) - 20.0, "the line on top slides and leaves nothing behind (%.0f under %.0f dB)", tone_of(x, line[i - 1]), tone_of(x, line[i]));
  }
  tell(least > -48.0, "caught keys stay while a line slides over them, %.0f dB at the least", least);
  device.note_off(13);
  on(1.0f);
  x = on(0.4f);
  check(tone_of(x, 73.0f) < -80.0 && tone_of(x, 43.0f) > -45.0, "a key played after it was switched on is not caught");
  device.set_param(p::kHold, num(Fingertip::kFree));
  render(device, 8.0f, kRate);
  EXPECT(loudest(render(device, 0.2f, kRate)) == 0.0, "switched off, the caught keys go to exact silence");
  // A setting that was there before any key: the first chord holds.
  plain(Fingertip::kGlass);
  device.set_param(p::kHold, num(Fingertip::kFirstChord));
  render(device, 0.3f, kRate);
  const float chord_keys[] = {45.0f, 52.0f, 61.0f};
  for (int i = 0; i < 3; ++i) {
    device.note_on(i, note_hz(chord_keys[i]), 0.7f);
    on(0.018f);
  }
  on(0.4f);
  let_go(0, 2);
  for (int i = 0; i < 3; ++i) {
    device.note_on(20 + i, note_hz(66.0f + 2.0f * num(i)), 0.7f);
    if (i) device.note_off(19 + i);
    on(0.4f);
  }
  x = on(0.5f);
  least = 0.0;
  for (float key : chord_keys) least = std::min(least, tone_of(x, key));
  tell(least > -48.0 && tone_of(x, 70.0f) > -45.0 && tone_of(x, 66.0f) < tone_of(x, 70.0f) - 15.0, "the first chord holds under a later line, %.0f dB", least);
}
// The shape of one held note and of the same key played again and again.
static void test_arm() {
  for (int m = 0; m < 5; ++m) {
    plain(m);
    set({{p::kSwell, 0.6f}, {p::kLife, 0.3f}});
    const std::vector<float> x = play(293.66f, 0.6f, 3.2f);
    double top = -200.0, end = 0.0;
    int when = 0;
    for (int i = m == 4 ? 3 : 1; i < 31; ++i) {
      const double level = db(rms(x, at(0.1 * i), at(0.1 * i + 0.1)));
      if (level > top) top = level, when = i, end = 0.0;
      end = std::min(end, level - top);
    }
    const double light = above(x, 700.0, at(0.1 * when)) - above(x, 700.0, at(2.7));
    tell(end < -3.5 && end > -11.0 && when >= 2 && (light > 0.3 || m == 2), "%s: a held note is fullest after %.1f s and gives way by %.1f dB, its light over 700 Hz by %.1f more", kNames[m], 0.1 * when, -end, light);
  }
  double low = 1.0e9, high = 0.0;
  plain(Fingertip::kString);
  device.set_param(p::kLife, 0.3f);
  for (int i = 0; i < 8; ++i) {
    const std::vector<float> x = play(220.0f, 0.6f, 0.4f);
    const double full = rms(x, at(0.3), at(0.4));
    size_t k = 0;
    while (k + 240 < x.size() && rms(x, k, k + 240) < 0.5 * full) k += 48;
    low = std::min(low, static_cast<double>(k) / kRate), high = std::max(high, static_cast<double>(k) / kRate);
    device.note_off(1);
    render(device, 2.5f, kRate);
  }
  tell(high - low > 0.004, "no two notes start alike: from %.0f to %.0f ms", 1000.0 * low, 1000.0 * high);
}
static void test_real_finger() {
  // No word from a finger, and words that say nothing, change nothing at all.
  Stereo silent[2];
  for (int told = 0; told < 2; ++told) {
    device.init(kRate);
    strike({57.0f, 64.0f});
    if (told) device.note_finger(9, 0, 3.0f), device.note_finger(1, 0, std::nanf("")), device.note_finger(1, 5, 1.0f), device.note_finger(1, 0, 0.0f), device.note_finger(2, 2, 0.5f);
    silent[told] = render(device, 1.5f, kRate);
  }
  EXPECT(silent[0].left == silent[1].left && silent[0].right == silent[1].right, "a note no finger moves is the same to the last bit");
  for (int m = 0; m < 5; ++m) {
    // An octave down and up again in steps of 5 ms, and where it stops.
    plain(m), device.set_param(p::kRing, 0.7f);
    play(440.0f, 0.7f, 0.5f);
    std::vector<float> x;
    double off[2] = {};
    for (int way = 0; way < 2; ++way) {
      for (int i = 1; i <= 60; ++i) {
        device.note_finger(1, 0, -12.0f * (way ? 1.0f - num(i) / 60.0f : num(i) / 60.0f));
        add(x, on(0.005f));
      }
      const std::vector<float> rest = on(0.5f), stop = on(0.7f);
      add(x, rest), add(x, stop);
      off[way] = cents(pitch_near(stop, way ? 440.0 : 220.0, 0, at(0.6)), way ? 440.0 : 220.0);
    }
    plain(m), device.set_param(p::kRing, 0.7f);
    const std::vector<float> still = play(440.0f, 0.7f, 1.0f);
    const double moved = corner(x, 0, x.size()), calm = corner(still, at(0.4), at(1.0));
    tell(std::fabs(off[0]) < 3.0 && std::fabs(off[1]) < 3.0, "%s: a bend stops in tune, %.2f and %.2f cents", kNames[m], off[0], off[1]);
    check(moved < 3.0 * calm + 0.004, "%s: a bend in 200 steps a second makes no click (%.4f, %.4f)", kNames[m], moved, calm);
    // Pressure from nothing to all, and the way from the front to the back.
    plain(m);
    play(220.0f, 0.7f, 0.5f);
    double level[2], light[2];
    for (int hard = 0; hard < 2; ++hard) {
      device.note_finger(1, 1, hard ? 1.0f : 0.15f);
      on(0.6f);
      const std::vector<float> y = on(0.5f);
      level[hard] = db(rms(y)), light[hard] = above(y, 800.0, 0);
    }
    plain(m);
    play(220.0f, 0.7f, 0.5f);
    double turned[2];
    for (int back = 0; back < 2; ++back) {
      device.note_finger(1, 2, num(back));
      on(0.6f);
      turned[back] = above(on(0.5f), 800.0, 0);
    }
    tell(level[1] - level[0] > 9.0 && light[1] > light[0] + 2.0, "%s: pressure opens level and tone, %.1f and %.1f dB", kNames[m], level[1] - level[0], light[1] - light[0]);
    tell(turned[0] > turned[1] + 5.0, "%s: front to back turns the tone by %.1f dB", kNames[m], turned[0] - turned[1]);
  }
  // Pressure takes over from the key without a jump.
  plain(Fingertip::kAirPipe);
  play(220.0f, 0.7f, 0.6f);
  std::vector<float> x = on(0.2f);
  device.note_finger(1, 1, 0.3f);
  add(x, on(0.25f));
  double jump = 0.0;
  for (size_t i = at(0.18); i + at(0.02) < at(0.4); i += at(0.01)) jump = std::max(jump, std::fabs(db(rms(x, i, i + at(0.01))) - db(rms(x, i + at(0.01), i + at(0.02)))));
  check(jump < 4.0 && corner(x, at(0.19), at(0.4)) < 1.5 * corner(x, 0, at(0.19)) + 0.002, "pressure takes over without a jump, %.1f dB in 10 ms", jump);
  // In a chord one note alone moves.
  plain(Fingertip::kGlass);
  strike({50.0f, 57.0f, 64.0f}, 0);
  on(0.5f);
  device.note_finger(1, 0, 2.0f);
  on(0.5f);
  x = on(0.6f);
  check(tone_of(x, 59.0f) > -45.0 && tone_of(x, 57.0f) < tone_of(x, 59.0f) - 20.0 && tone_of(x, 50.0f) > -45.0 && tone_of(x, 64.0f) > -45.0, "one note of a chord bends alone");
  // One that is let go still bends.
  plain(Fingertip::kAirPipe);
  device.set_param(p::kRelease, 4.0f);
  play(220.0f, 0.7f, 0.5f);
  device.note_off(1);
  device.note_finger(1, 0, 3.0f);
  on(0.3f);
  x = on(0.5f);
  const double let_go = cents(pitch_near(x, 220.0 * std::exp2(0.25), 0, at(0.4)), 220.0 * std::exp2(0.25));
  check(std::fabs(let_go) < 5.0, "a note that rings out bends, %.1f cents off", let_go);
  // A thousand moves of any size.
  uint32_t seed = 77;
  const auto any = [&seed] { return static_cast<float>((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.0f; };
  for (int m = 0; m < 5; ++m) {
    born(m);
    strike({40.0f, 53.0f, 66.0f, 79.0f}, 0);
    double top = 0.0;
    bool whole = true;
    for (int i = 0; i < 1000; ++i) {
      device.note_finger(static_cast<int>(4.9f * any()), static_cast<int>(3.0f * any()), i % 50 == 0 ? 1.0e9f * (any() - 0.5f) : 96.0f * any() - 48.0f);
      if (i % 3 == 0) device.note_finger(1, 1, any());
      const Stereo out = render(device, 0.004f, kRate);
      whole = whole && finite(out.left) && finite(out.right), top = std::max(top, loudest(out));
    }
    tell(whole && top <= 1.0, "%s: a thousand moves stay whole and in bounds, peak %.2f", kNames[m], top);
  }
}
// Every knob turned at once from end to end under held notes, its corner beside
// that of the same notes with the knob left at either end.
static void test_knobs() {
  for (int m = 0; m < 5; ++m) for (int id = 0; id < p::kNumParams; ++id) {
    const bool volume = id == p::kVolume, level = id == p::kCaughtLevel;
    const float low = volume ? -24.0f : p::kParamMin[id], high = volume || level ? 0.0f : p::kParamMax[id];
    std::vector<float> x[3];
    for (int run = 0; run < 3; ++run) {
      plain(m);
      device.set_param(id, run == 1 ? high : low);
      if (id == p::kMaterial) device.set_param(id, num(m));
      strike({55.0f, 62.0f});
      on(0.5f);
      if (level) device.set_param(p::kHold, 1.0f);
      on(0.3f);
      if (run == 2) device.set_param(id, high);
      x[run] = on(0.15f);
      if (run == 2) device.set_param(id, low);
      add(x[run], on(0.2f));
    }
    const double turned = corner(x[2], 0, x[2].size()), still = std::max(corner(x[0], 0, x[0].size()), corner(x[1], 0, x[1].size()));
    check(turned < 2.2 * still + 0.0015, "%s: %d turned makes no click (%.5f against %.5f)", kNames[m], id, turned, still);
  }
  // Steals and keys struck again.
  for (int m = 0; m < 5; ++m) {
    plain(m);
    device.set_param(p::kFingers, num(Fingertip::kEach));
    for (int i = 0; i < 10; ++i) device.note_on(i, note_hz(45.0f + 3.0f * num(i)), 0.6f);
    const std::vector<float> a = on(1.2f);
    for (int i = 0; i < 10; ++i) device.note_on(20 + i, note_hz(46.0f + 3.0f * num(i)), 0.6f);
    const std::vector<float> b = on(0.6f);
    const double before = corner(a, 0, a.size()), after = corner(b, 0, b.size());
    check(after < 1.6 * before + 0.001, "%s: all fingers taken makes no click (%.4f against %.4f)", kNames[m], after, before);
    plain(m);
    const std::vector<float> first = play(220.0f, 0.7f, 0.6f);
    device.note_off(1);
    on(0.06f);
    const std::vector<float> again = play(220.0f, 0.7f, 0.6f, 2);
    check(corner(again, 0, again.size()) < 1.8 * corner(first, 0, first.size()) + 0.001, "%s: a key struck again makes no click", kNames[m]);
  }
}
static void test_level() {
  for (int m = 0; m < 5; ++m) {
    double low = 0.0, high = -200.0;
    for (int key = 36; key <= 84; key += 6) {
      born(m);
      device.note_on(1, note_hz(num(key)), 0.7f);
      const double level = db(loudest(render(device, 1.5f, kRate)));
      low = std::min(low, level), high = std::max(high, level);
    }
    born(m);
    for (int i = 0; i < 10; ++i) device.note_on(i, note_hz(40.0f + 4.0f * num(i)), 1.0f);
    const double ten = loudest(render(device, 3.0f, kRate));
    tell(low > -24.0 && high < -10.0, "%s: one note peaks from %.1f to %.1f dB", kNames[m], low, high);
    tell(ten < 0.5, "%s: ten hard keys stay clear of the clip, %.3f", kNames[m], ten);
  }
}
static void test_faults() {
  for (int m = 0; m < 5; ++m) {
    // One id struck at A, B and A again, then let go once.
    for (int block : {0, 90}) {
      plain(m);
      for (float hz : {220.0f, 330.0f, 220.0f}) {
        device.note_on(7, hz, 0.8f);
        if (block) render(device, 0.001f * num(block), kRate);
      }
      render(device, 0.4f, kRate);
      device.note_off(7);
      render(device, 9.0f, kRate);
      check(loudest(render(device, 0.2f, kRate)) == 0.0, "%s: an id struck A, B, A and let go once is silent", kNames[m]);
    }
    // What is no number, and more than any knob goes.
    device.init(kRate);
    device.note_on(1, std::nanf(""), 0.5f);
    device.note_on(2, 1.0e9f, 5.0f);
    device.note_on(3, 220.0f, std::nanf(""));
    device.note_on(4, 0.0f, -1.0f);
    for (int id = 0; id < p::kNumParams; ++id) device.set_param(id, std::nanf("")), device.set_param(id, 1.0e9f), device.set_param(id, -1.0e9f);
    device.set_param(p::kMaterial, num(m));
    device.note_on(5, 330.0f, 1.0f);
    const Stereo wild = render(device, 0.6f, kRate);
    check(finite(wild.left) && finite(wild.right) && loudest(wild) <= 1.0, "%s: what is no number does no harm", kNames[m]);
    // Any size of block, over a silence with knobs turned in it.
    Stereo whole;
    for (int block : {128, 1, 2048}) {
      born(m);
      device.note_on(1, 220.0f, 0.8f);
      Stereo out = render(device, 0.512f, kRate, block);
      device.note_on(2, 330.0f, 0.8f);
      device.note_finger(2, 0, 1.0f);
      out = concat(out, render(device, 0.256f, kRate, block));
      let_go(1, 2);
      out = concat(out, render(device, 12.288f, kRate, block));
      device.set_param(p::kFront, 0.8f);
      for (int id : {3, 4}) device.note_on(id, 110.0f * num(id), 0.8f);
      out = concat(out, render(device, 0.512f, kRate, block));
      if (block == 128) {
        whole = out;
        check(peak(out.left, at(12.7), at(13.0)) == 0.0, "%s: asleep to exact zero between the notes", kNames[m]);
      } else {
        check(out.left == whole.left && out.right == whole.right, "%s: blocks of %d give the same samples", kNames[m], block);
      }
    }
    // The same at every sample rate.
    double level[3], light[3];
    const float rates[3] = {44100.0f, 48000.0f, 96000.0f};
    for (int i = 0; i < 3; ++i) {
      plain(m, rates[i]);
      device.note_on(1, 261.63f, 0.7f);
      const std::vector<float> x = mono(render(device, 1.6f, rates[i]));
      double high = 0.0, all = 0.0;
      for (int h = 1; h <= 16; ++h) {
        const double v = tone_level(x, 261.63 * h, rates[i], at(0.8, rates[i]), at(1.5, rates[i]));
        all += v * v, high += h >= 4 ? v * v : 0.0;
      }
      level[i] = db(rms(x)), light[i] = 10.0 * std::log10(high / all);
    }
    tell(std::fabs(level[0] - level[1]) < 1.5 && std::fabs(level[2] - level[1]) < 1.5 && std::fabs(light[0] - light[1]) < 3.0 && std::fabs(light[2] - light[1]) < 3.0, "%s: alike at 44.1, 48 and 96 kHz: %.1f, %.1f, %.1f dB, over the third harmonic %.1f, %.1f, %.1f", kNames[m], level[0], level[1], level[2], light[0], light[1], light[2]);
  }
}
int main() {
  Conformance spec;
  spec.name = "fingertip";
  spec.num_params = p::kNumParams;
  spec.mins = p::kParamMin, spec.maxs = p::kParamMax, spec.defaults = p::kParamDefault;
  spec.tail_seconds = 12.0f;
  spec.max_peak = 1.01f;
  check_instrument(device, spec);
  for (auto test : {test_pitch, test_touch, test_surface, test_slides, test_vibrato, test_caught, test_arm, test_real_finger, test_knobs, test_level, test_faults}) test();
  device.init(kRate);
  for (int i = 0; i < 8; ++i) device.note_on(i, 110.0f * std::exp2(num(i) * 0.25f), 0.7f);
  render(device, 1.0f, kRate);
  report_cost("fingertip, 8 notes", 8.0f, kRate, [] { render(device, 8.0f, kRate); });
  return finish("fingertip");
}
