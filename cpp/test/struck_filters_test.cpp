// Native harness for Struck Filters: conformance, then what makes it these
// drums (a low round stroke, a ring as long as it is set, a pitch that falls,
// force that is heard, two filters that shake each other, a pulse of its own),
// then fingers, then the faults instruments have had.

#include "../devices/struck-filters/struck_filters.h"

#include <ctime>
#include <limits>

#include "support/test_kit.h"

using namespace testkit;
using livemix::StruckFilters;
namespace p = livemix::struck_filters;
static StruckFilters device;
static const float kRate = 48000.0f;
static char label[240];

#define HOLDS(condition, ...)                                                   \
  do { std::snprintf(label, sizeof label, __VA_ARGS__); EXPECT(condition, label); } while (0)

using Sets = std::vector<std::pair<int, float>>;
using Mono = std::vector<float>;

static size_t at(double seconds, double rate = kRate) { return static_cast<size_t>(seconds * rate + 0.5); }
static float note_hz(float midi) { return 440.0f * std::exp2((midi - 69.0f) / 12.0f); }
static double loudest(const Stereo& s) { return std::max(peak(s.left), peak(s.right)); }
static void apply(const Sets& sets) {
  for (const auto& s : sets) device.set_param(s.first, s.second);
}
static Sets with(Sets a, const Sets& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}
static Mono mono(const Stereo& s) {
  Mono m(s.size());
  for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.left[i] + s.right[i]);
  return m;
}
// One key held for as long as it is listened to.
static Mono stroke(const Sets& sets, float midi, float gain, float seconds, float rate = kRate) {
  device.init(rate);
  apply(sets);
  device.note_on(1, note_hz(midi), gain);
  return mono(render(device, seconds, rate));
}
// One bare filter, tuned to its key, with nothing loose: a plain ring.
static const Sets kBare = {{p::kTune, 0.0f}, {p::kNoise, 0.0f}, {p::kBend, 0.0f}, {p::kSecondLevel, 0.0f},
                           {p::kShake, 0.0f}, {p::kGrit, 0.0f}, {p::kDrift, 0.0f}, {p::kSpread, 0.0f}};
static double cents_off(const Mono& x, double hz, double from, double to, double rate = kRate) {
  return 1200.0 * std::log2(dominant_frequency(x, rate, hz * 0.97, hz * 1.03, at(from, rate), at(to, rate)) / hz);
}
// The pitch at a moment, from the zero crossings about it.
static double pitch_at(const Mono& x, double seconds, int turns, double* when = nullptr, double rate = kRate) {
  std::vector<double> up;
  for (size_t i = at(seconds, rate); i + 1 < x.size() && static_cast<int>(up.size()) <= turns; ++i) {
    if (x[i] <= 0.0f && x[i + 1] > 0.0f) up.push_back(i + x[i] / (static_cast<double>(x[i]) - x[i + 1]));
  }
  if (when && !up.empty()) *when = 0.5 * (up.front() + up.back()) / rate;
  return static_cast<int>(up.size()) > turns ? turns * rate / (up.back() - up.front()) : 0.0;
}
// Largest second difference: what a click has and a low ring has not.
static double corner(const Mono& x, size_t from = 0, size_t to = SIZE_MAX) {
  double worst = 0.0;
  for (size_t i = from + 2; i < std::min(to, x.size()); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
  }
  return worst;
}
// What is left over `hz` after six poles have taken what is under it.
static double over(Mono x, double hz, double from, double to) {
  const double a = std::exp(-2.0 * kPi * hz / kRate);
  for (int pass = 0; pass < 6; ++pass) {
    double low = x[0];
    for (float& v : x) {
      low = v + (low - v) * a;
      v = static_cast<float>(v - low);
    }
  }
  return rms(x, at(from), at(to));
}
static double worst_gap(const Mono& a, const Mono& b, size_t from = 0) {
  double worst = 0.0;
  for (size_t i = from; i < std::min(a.size(), b.size()); ++i) worst = std::max(worst, std::fabs(double(a[i]) - b[i]));
  return worst;
}

static void check_drum() {
  // Level and tuning over the keys.
  for (int midi = 36; midi <= 84; midi += 6) {
    device.init(kRate);
    device.note_on(1, note_hz(midi), 0.7f);
    const double level = db(loudest(render(device, 0.5f, kRate)));
    HOLDS(level > -24.0 && level < -10.0, "one note at 0.7 peaks where it should (key %d: %.1f dBFS)", midi, level);
  }
  for (float ring : {0.3f, 0.9f, 5.0f}) {
    for (int midi : {36, 48, 60, 72, 84}) {
      const double hz = note_hz(midi - 12.0f);
      const double lasts = ring * std::pow(65.406 / hz, 0.6);
      if (lasts * hz < 25.0) continue;  // too few turns to tell a cent
      const Mono x = stroke({{p::kRing, ring}, {p::kDrift, 0.0f}, {p::kBendTime, 0.02f}}, midi, 0.7f, 2.5f);
      const double cents = cents_off(x, hz, 0.09, std::min(2.4, 0.09 + 0.9 * lasts));
      HOLDS(std::fabs(cents) < 3.0, "in tune (key %d, ring %.1f: %.2f cents)", midi, ring, cents);
    }
  }
  {
    device.init(kRate);
    int id = 0;
    for (int midi : {38, 45, 50, 52, 57, 60, 65, 69, 72, 76}) device.note_on(++id, note_hz(midi), 1.0f);
    const double top = loudest(render(device, 1.5f, kRate));
    HOLDS(top < 0.5, "ten keys at gain 1 stay under the knee of the clip (%.3f)", top);
  }
  // The low end one feels: most of a stroke on D3 is under 120 Hz once it has
  // landed, and there is little of it left over 2 kHz.
  {
    const Mono x = stroke({}, 50, 0.7f, 1.0f);
    const double low = 1.0 - energy_above(x, 120.0, kRate, at(0.03));
    HOLDS(low > 0.6, "a stroke is low (%.2f of it passes one pole at 120 Hz)", low);
    HOLDS(energy_above(x, 2000.0, kRate) < 0.01, "and round (%.4f over 2 kHz)", energy_above(x, 2000.0, kRate));
    // It is there at once: the loudest moment comes within 15 ms.
    double top = 0.0;
    size_t when = 0;
    for (size_t i = 0; i < x.size(); ++i) {
      if (std::fabs(x[i]) > top) {
        top = std::fabs(x[i]);
        when = i;
      }
    }
    HOLDS(when < at(0.015), "it is felt at once (loudest after %.1f ms)", when * 1000.0 / kRate);
  }
  // The ring: 60 dB in the time set at 65 Hz, by (65 / f)^0.6 elsewhere.
  for (float hz : {41.2f, 65.406f, 220.0f, 880.0f}) {
    device.init(kRate);
    apply(with(kBare, {{p::kRing, 2.0f}}));
    device.note_on(1, hz, 0.7f);
    const Mono x = mono(render(device, 3.0f, kRate));
    const double want = 2.0 * std::pow(65.406 / hz, 0.6);
    // From the loudest moment to 60 dB under it.
    const double top = peak(x);
    size_t last = 0;
    for (size_t i = 0; i < x.size(); ++i) last = std::fabs(x[i]) > 0.001 * top ? i : last;
    const double lasts = last / kRate;
    HOLDS(std::fabs(lasts / want - 1.0) < 0.1, "the ring lasts as set (%.0f Hz: %.2f s for %.2f)", hz, lasts, want);
  }
}

static void check_bend() {
  // A tick charges the bend at once; the pitch is then the key's times the
  // charge, which is a tenth after Bend Time.
  for (float bend : {24.0f, -12.0f}) {
    for (float time : {0.1f, 0.4f}) {
      const Mono x = stroke(with(kBare, {{p::kBend, bend}, {p::kBendTime, time}, {p::kHit, 1.0f}, {p::kRing, 6.0f}}), 69,
                            0.7f, 1.5f);
      for (double share : {0.25, 0.5, 1.0}) {
        double t = 0.0;
        const double hz = pitch_at(x, share * time, 1, &t);
        const double want = 440.0 * std::exp2(bend * std::pow(10.0, -t / time) / 12.0);
        HOLDS(std::fabs(12.0 * std::log2(hz / want)) < 0.35, "bend %.0f over %.1f s: %.0f Hz for %.0f at %.2f s", bend,
              time, hz, want, t);
      }
      HOLDS(std::fabs(cents_off(x, 440.0, 1.1, 1.5)) < 3.0, "and it comes back to the key");
    }
  }
}

static void check_force() {
  // The same drum struck softly and hard: higher at the start, brighter,
  // rougher, and at Touch none only louder.
  const Sets plain = {{p::kNoise, 0.0f}, {p::kDrift, 0.0f}, {p::kSecondLevel, 0.0f}, {p::kShake, 0.0f},
                      {p::kHit, 0.6f}, {p::kTouch, 1.0f}, {p::kTune, 0.0f}};
  const Mono soft = stroke(plain, 57, 0.4f, 1.0f), hard = stroke(plain, 57, 1.0f, 1.0f);
  const double low_start = pitch_at(soft, 0.004, 1), high_start = pitch_at(hard, 0.004, 1);
  HOLDS(high_start > 1.3 * low_start, "a harder stroke starts higher (%.0f and %.0f Hz)", low_start, high_start);
  HOLDS(db(peak(hard)) > db(peak(soft)) + 6.0, "and is louder (%.1f dB)", db(peak(hard)) - db(peak(soft)));
  const double click_soft = energy_above(soft, 2000.0, kRate, 0, at(0.005)), click_hard = energy_above(hard, 2000.0, kRate, 0, at(0.005));
  HOLDS(click_hard > 2.0 * click_soft, "and clicks more (%.4f and %.4f)", click_soft, click_hard);
  const Sets rough = with(plain, {{p::kBend, 0.0f}, {p::kGrit, 0.5f}, {p::kRing, 3.0f}, {p::kHit, 0.3f}});
  const auto third = [&](const Mono& x) { return db(tone_level(x, 660.0, kRate, at(0.02), at(0.12)) / tone_level(x, 220.0, kRate, at(0.02), at(0.12))); };
  const double soft3 = third(stroke(rough, 57, 0.3f, 0.5f)), hard3 = third(stroke(rough, 57, 1.0f, 0.5f));
  HOLDS(hard3 > soft3 + 8.0, "and is grittier (third harmonic %.1f and %.1f dB)", soft3, hard3);
  const Sets even = with(plain, {{p::kTouch, 0.0f}, {p::kGrit, 0.0f}});
  const double a = pitch_at(stroke(even, 57, 0.4f, 0.2f), 0.004, 1), b = pitch_at(stroke(even, 57, 1.0f, 0.2f), 0.004, 1);
  HOLDS(std::fabs(a / b - 1.0) < 0.01, "at Touch none force moves no pitch (%.1f and %.1f Hz)", a, b);
}

static void check_shake() {
  // Two filters an odd interval apart. Alone each is one tone; shaken there
  // is sound at the sums and differences of the two.
  Sets pair = with(kBare, {{p::kRing, 8.0f}, {p::kSecond, 13.3f}, {p::kSecondLevel, 0.5f}, {p::kHit, 0.7f}});
  const double low = 220.0, high = 220.0 * std::exp2(13.3 / 12.0);
  double before = -300.0;
  for (float shake : {0.0f, 0.12f, 0.35f}) {
    pair.push_back({p::kShake, shake});
    const Mono x = stroke(pair, 57, 0.7f, 1.0f);
    const auto level = [&](double hz) { return tone_level(x, hz, kRate, at(0.05), at(0.45)); };
    double power = 0.0;
    for (int a = -3; a <= 3; ++a) {
      for (int b = 0; b <= 3; ++b) {
        const double hz = a * low + b * high;
        if (a != 0 && b != 0 && hz > 60.0) power += level(hz) * level(hz);
      }
    }
    const double side = db(std::sqrt(power) / (level(low) + level(high)));
    HOLDS(shake == 0.0f ? side < -40.0 : side > before + 5.0, "Shake %.2f puts sidebands at %.1f dB", shake, side);
    before = side;
  }
}

// --- the row -------------------------------------------------------------------------------------

// When strokes come: the moments a very short, hard drum is struck, by its level.
static std::vector<double> onsets(const Mono& x) {
  std::vector<double> found;
  double held = 0.0;
  for (size_t i = 0; i < x.size(); ++i) {
    const double now = std::fabs(x[i]);
    if (now > 0.004 && now > 6.0 * held && (found.empty() || i / kRate - found.back() > 0.04)) found.push_back(i / kRate);
    held = std::max(now, held * 0.9985);
  }
  return found;
}
static const Sets kTicks = {{p::kRing, 0.04f}, {p::kHit, 1.0f}, {p::kNoise, 0.0f}, {p::kTune, 0.0f}, {p::kDrift, 0.0f},
                            {p::kBend, 0.0f}, {p::kSecondLevel, 0.0f}, {p::kSpread, 0.0f}, {p::kAccent, 0.0f}};
static Mono row(const Sets& more, const std::vector<int>& keys, float seconds, int block = kBlock) {
  device.init(kRate);
  apply(with(kTicks, more));
  for (int key : keys) device.note_on(key, note_hz(key), 0.8f);
  return mono(render(device, seconds, kRate, block));
}

static void check_row() {
  // Every row strikes where it says, at 120 a minute: a step is 125 ms.
  for (int r = 0; r < livemix::struck_filters_rows::kNumRows; ++r) {
    const auto& shape = livemix::struck_filters_rows::kRows[r];
    const std::vector<double> times = onsets(
        row({{p::kPlay, 1.0f}, {p::kRow, static_cast<float>(r)}, {p::kRate, 120.0f}}, {69}, 0.125f * shape.steps - 0.01f));
    size_t sure = 0;
    int off_place = 0;
    for (int s = 0; s < shape.steps; ++s) sure += shape.step[s].kind == livemix::kit::RowStep::kPlay && shape.step[s].chance >= 1.0f;
    for (double t : times) {
      const int s = static_cast<int>(t / 0.125 + 0.5);
      if (std::fabs(t - 0.125 * s) > 0.004 || shape.step[s % shape.steps].kind != livemix::kit::RowStep::kPlay) ++off_place;
    }
    HOLDS(times.size() >= sure && off_place == 0, "row %d strikes on its steps (%zu strokes, %zu sure, %d off)", r,
          times.size(), sure, off_place);
  }
  // Swing puts every second step late, up to a third of a step.
  {
    const std::vector<double> times = onsets(row({{p::kPlay, 1.0f}, {p::kRow, 6.0f}, {p::kRate, 120.0f}, {p::kSwing, 1.0f}}, {69}, 0.6f));
    HOLDS(times.size() > 3 && std::fabs(times[1] - 0.125 * 4.0 / 3.0) < 0.004 && std::fabs(times[2] - 0.25) < 0.004,
          "swing goes to triplets (%.3f s)", times.size() > 1 ? times[1] : 0.0);
  }
  // Chance leaves strokes out, the same ones every time.
  {
    const Sets game = {{p::kPlay, 1.0f}, {p::kRow, 6.0f}, {p::kRate, 200.0f}, {p::kChance, 0.5f}};
    const Mono once = row(game, {69}, 8.0f), again = row(game, {69}, 8.0f);
    const size_t strokes = onsets(once).size();
    HOLDS(once == again, "a clock with chance is the same twice");
    HOLDS(strokes > 32 && strokes < 76, "half the chance is about half the strokes (%zu of 107)", strokes);
    HOLDS(worst_gap(once, row(game, {69}, 8.0f, 2048)) < 1.0e-6, "and the same in blocks of 2048");
  }
  // Accents: the leaned-on step is louder and brighter than the one after it.
  {
    const Sets lean = {{p::kPlay, 1.0f}, {p::kRow, 1.0f}, {p::kRate, 120.0f}, {p::kAccent, 1.0f}, {p::kHit, 0.6f}, {p::kTouch, 0.8f}};
    const Mono x = row(lean, {57}, 0.5f);
    const double louder = db(peak(x, 0, at(0.1)) / peak(x, at(0.25), at(0.35)));
    const double first = energy_above(x, 1500.0, kRate, 0, at(0.1)), second = energy_above(x, 1500.0, kRate, at(0.25), at(0.35));
    HOLDS(louder > 5.0, "an accent is louder (%.1f dB)", louder);
    HOLDS(first > 1.4 * second, "and brighter (%.4f and %.4f over 1.5 kHz)", first, second);
  }
  // As a kit the lowest key is the bass drum and the next one answers.
  {
    const Mono x = row({{p::kPlay, 2.0f}, {p::kRow, 0.0f}, {p::kRate, 120.0f}, {p::kRing, 0.8f}}, {76, 57, 64}, 1.0f);
    const auto level = [&](float key, double from) { return tone_level(x, note_hz(key), kRate, at(from), at(from + 0.2)); };
    HOLDS(level(57, 0.0) > 5.0 * level(64, 0.0) && level(57, 0.0) > 5.0 * level(76, 0.0), "the lowest key is the first drum");
    HOLDS(level(64, 0.5) > 5.0 * level(57, 0.5) && level(64, 0.5) > 5.0 * level(76, 0.5), "the next key answers it");
  }
  // Upward goes through the keys and on into the octave above.
  {
    const Mono x = row({{p::kPlay, 3.0f}, {p::kRow, 6.0f}, {p::kRate, 60.0f}, {p::kRing, 0.3f}}, {57, 64}, 1.0f);
    int right = 0;
    for (int s = 0; s < 4; ++s) {
      const float keys[4] = {57, 64, 69, 76};
      int best = 0;
      double top = 0.0;
      for (int k = 0; k < 4; ++k) {
        const double level = tone_level(x, note_hz(keys[k]), kRate, at(0.25 * s + 0.01), at(0.25 * s + 0.12));
        if (level > top) {
          top = level;
          best = k;
        }
      }
      right += best == s;
    }
    HOLDS(right == 4, "Upward plays the keys in order (%d of 4)", right);
  }
  // Let go, the row ends; played again it begins at its first step.
  {
    device.init(kRate);
    apply(with(kTicks, {{p::kPlay, 1.0f}, {p::kRow, 1.0f}, {p::kRate, 120.0f}}));
    const auto phrase = [&] {
      device.note_on(5, 440.0f, 0.8f);
      const Mono x = mono(render(device, 0.4f, kRate));
      device.note_off(5);
      render(device, 0.77f, kRate);
      return onsets(x);
    };
    const std::vector<double> first = phrase(), second = phrase();
    HOLDS(first.size() == 2 && second.size() == 2 && std::fabs(first[1] - second[1]) < 0.001,
          "a new key after silence begins the row anew (%zu and %zu strokes)", first.size(), second.size());
    HOLDS(loudest(render(device, 0.5f, kRate)) == 0.0, "and with no key there is silence");
  }
}

static void check_choke() {
  const Sets long_ring = with(kBare, {{p::kRing, 6.0f}});
  for (float choke : {0.0f, 1.0f}) {
    device.init(kRate);
    apply(with(long_ring, {{p::kChoke, choke}}));
    device.note_on(1, 110.0f, 0.8f);
    render(device, 0.3f, kRate);
    device.note_off(1);
    const Mono x = mono(render(device, 0.6f, kRate));
    const double left = db(rms(x, at(0.12), at(0.16)) / rms(x, 0, at(0.005)));
    HOLDS(choke > 0.0f ? left < -50.0 : left > -6.0, "Choke %.0f leaves %.1f dB after 120 ms", choke, left);
    if (choke > 0.0f) {
      const double ring = 2.0 * kPi * 110.0 / kRate;
      HOLDS(corner(x) < 1.6 * peak(x) * ring * ring, "and ends the ring with no click (%.2g for a ring's %.2g)", corner(x),
            peak(x) * ring * ring);
    }
  }
}

// --- fingers --------------------------------------------------------------------------------------

enum { kFingerBend = 0, kFingerPress, kFingerSlide };

static void check_bends() {
  // An octave down, an octave and two octaves up, and home again.
  device.init(kRate);
  apply(with(kBare, {{p::kRing, 12.0f}, {p::kTune, -12.0f}}));
  device.note_on(1, 220.0f, 0.8f);
  render(device, 0.1f, kRate);
  for (float semis : {-12.0f, 12.0f, 2.0f, 24.0f, 0.0f}) {
    device.note_finger(1, kFingerBend, semis);
    const Mono x = mono(render(device, 0.6f, kRate));
    const double cents = cents_off(x, 110.0 * std::exp2(semis / 12.0), 0.06, 0.6);
    HOLDS(std::fabs(cents) < 3.0, "a finger's bend of %.0f stops in tune (%.2f cents)", semis, cents);
  }
  // It moves a drum that rings on after its key.
  device.note_off(1);
  device.note_finger(1, kFingerBend, 7.0f);
  const Mono after = mono(render(device, 0.5f, kRate));
  HOLDS(std::fabs(cents_off(after, 110.0 * std::exp2(7.0 / 12.0), 0.06, 0.5)) < 3.0, "and moves a note that is let go");
  // At the ends of what a hand can ask it holds, at the edge of what there is.
  for (float semis : {-48.0f, 48.0f}) {
    device.note_finger(1, kFingerBend, semis);
    HOLDS(finite(render(device, 0.3f, kRate).left), "a bend of %.0f holds", semis);
  }
  // Two hundred values a second make no steps: a glide of an octave in them
  // has nothing but the gliding tone in it.
  device.init(kRate);
  apply(with(kBare, {{p::kRing, 12.0f}}));
  device.note_on(1, 110.0f, 0.8f);
  render(device, 0.2f, kRate);
  Mono glide;
  for (int i = 0; i < 100; ++i) {
    device.note_finger(1, kFingerBend, 12.0f * i / 100.0f);
    const Mono part = mono(render(device, 0.005f, kRate));
    glide.insert(glide.end(), part.begin(), part.end());
  }
  const double rest = db(over(glide, 1200.0, 0.02, 0.5) / 0.05);
  HOLDS(rest < -80.0, "a bend in two hundred steps a second has no zipper (%.0f dB)", rest);
}

static void check_press_and_slide() {
  // Press: the drum sings on, the louder the harder, from where it was.
  double last = -300.0;
  for (float press : {0.0f, 0.2f, 0.5f, 1.0f}) {
    device.init(kRate);
    apply({{p::kDrift, 0.0f}});
    device.note_on(1, 220.0f, 0.7f);
    render(device, 0.15f, kRate);
    if (press > 0.0f) device.note_finger(1, kFingerPress, press);
    const Mono x = mono(render(device, 3.0f, kRate));
    const double level = db(rms(x, at(2.5), at(3.0)));
    HOLDS(level > last + 5.0, "pressed %.1f a drum sings at %.1f dBFS", press, level);
    HOLDS(db(rms(x, 0, at(0.01))) < -22.0, "and does not jump there (%.1f dBFS)", db(rms(x, 0, at(0.01))));
    last = level;
    device.note_off(1);
    render(device, 3.0f, kRate);
    HOLDS(loudest(render(device, 0.2f, kRate)) == 0.0, "let go it is silent again (press %.1f)", press);
  }
  HOLDS(last > -26.0 && last < -12.0, "pressed all the way it is as loud as a stroke (%.1f dBFS)", last);
  // Slide: the middle of the key is the knobs' own sound, the back has more
  // of the second filter and its shaking in it, the front less.
  const auto slid = [&](float place) {
    device.init(kRate);
    apply({{p::kDrift, 0.0f}, {p::kRing, 4.0f}, {p::kNoise, 0.0f}, {p::kBend, 0.0f}});
    device.note_on(1, 220.0f, 0.7f);
    device.note_finger(1, kFingerSlide, place);
    const Mono x = mono(render(device, 1.0f, kRate));
    return db(over(x, 700.0, 0.03, 0.6) / rms(x, at(0.03), at(0.6)));
  };
  const double front = slid(0.0f), middle = slid(0.5f), back = slid(1.0f);
  HOLDS(front < middle - 3.0 && middle < back - 6.0, "from front to back more is heard over the note (%.1f, %.1f, %.1f dB over 700 Hz)",
        front, middle, back);
}

static void check_one_finger_alone() {
  // A chord in which one note moves: what is left when the chord without the
  // finger is taken away is that note's own change and nothing else.
  const auto chord = [&](bool others, int axis, float value) {
    device.init(kRate);
    apply({{p::kDrift, 0.0f}, {p::kNoise, 0.0f}});
    device.note_on(1, 220.0f, 0.5f);
    if (others) {
      device.note_on(2, 277.2f, 0.5f);
      device.note_on(3, 330.0f, 0.5f);
    }
    const Stereo a = render(device, 0.05f, kRate);
    if (axis >= 0) device.note_finger(1, axis, value);
    return mono(concat(a, render(device, 0.4f, kRate)));
  };
  const Mono plain = chord(true, -1, 0.0f), alone = chord(false, -1, 0.0f);
  for (int axis = 0; axis < 3; ++axis) {
    const Mono moved = chord(true, axis, 0.9f), moved_alone = chord(false, axis, 0.9f);
    double worst = 0.0, change = 0.0;
    for (size_t i = 0; i < plain.size(); ++i) {
      worst = std::max(worst, std::fabs((moved[i] - plain[i]) - (static_cast<double>(moved_alone[i]) - alone[i])));
      change = std::max(change, std::fabs(static_cast<double>(moved[i]) - plain[i]));
    }
    HOLDS(worst < 1.0e-6 && change > 0.002, "axis %d moves one note of a chord (%.3f) and no other (%.2g)", axis, change, worst);
  }
  // None sent, or sent to nobody, or sent as no number: bit for bit the same.
  device.init(kRate);
  apply({{p::kDrift, 0.0f}, {p::kNoise, 0.0f}});
  device.note_on(1, 220.0f, 0.5f);
  device.note_finger(99, 0, 5.0f);
  device.note_finger(1, 7, 5.0f);
  device.note_finger(1, 0, std::nanf(""));
  device.note_finger(1, 0, 0.0f);
  device.note_finger(1, 2, 0.5f);
  const Stereo first = render(device, 0.05f, kRate);
  HOLDS(mono(concat(first, render(device, 0.4f, kRate))) == alone, "a finger that says nothing changes nothing");
}

// --- faults ---------------------------------------------------------------------------------------

static void check_clicks() {
  // Every knob swept over its range and back while a low chord rings, beside
  // the same chord with the knob left at its places on the way.
  const Sets low = {{p::kTune, -12.0f}, {p::kRing, 8.0f}, {p::kNoise, 0.0f}, {p::kHit, 0.2f}, {p::kGrit, 0.1f}, {p::kDrift, 0.0f}, {p::kBend, 0.0f}};
  const auto chord = [&](int id, float from, float to, bool sweep) {
    device.init(kRate);
    apply(low);
    device.set_param(id, from);
    for (int k = 0; k < 3; ++k) device.note_on(k, note_hz(50.0f + 7.0f * k), 0.7f);
    render(device, 0.1f, kRate);
    Mono x;
    for (int i = 0; i < 60; ++i) {
      if (sweep) device.set_param(id, i % 20 < 10 ? to : from);  // jumps, the hardest a hand can do
      const Mono part = mono(render(device, 0.01f, kRate));
      x.insert(x.end(), part.begin(), part.end());
    }
    return x;
  };
  for (int id = 0; id < p::kNumParams; ++id) {
    if (id == p::kPlay || id == p::kTune || id == p::kSecond) continue;
    const float from = p::kParamMin[id], to = p::kParamMax[id];
    const Mono still_low = chord(id, from, to, false), still_high = chord(id, to, from, false);
    const double plain = std::max(corner(still_low), corner(still_high));
    const double swept = corner(chord(id, from, to, true));
    const double floor = 0.0004 * std::max(peak(still_low), peak(still_high));
    HOLDS(swept < 3.0 * plain + floor, "knob %d jumps with no click (%.3g for %.3g + %.3g)", id, swept, plain, floor);
  }
  // These two move a ring by four octaves and more: what counts is the highest.
  for (int id : {p::kTune, p::kSecond}) {
    const Mono x = chord(id, p::kParamMin[id], p::kParamMax[id], true);
    const double top = id == p::kTune ? 36.0 : p::kParamMax[id] - 12.0;
    const double turn = 2.0 * kPi * note_hz(static_cast<float>(64.0 + top)) / kRate;
    HOLDS(corner(x) < 1.5 * peak(x) * turn * turn, "nor does knob %d (%.3g for %.3g)", id, corner(x), peak(x) * turn * turn);
  }
  // Switching the way of playing and the row while drums ring.
  device.init(kRate);
  apply(low);
  for (int k = 0; k < 3; ++k) device.note_on(k, note_hz(50.0f + 7.0f * k), 0.7f);
  render(device, 0.5f, kRate);
  for (int play : {2, 0, 4, 1, 3, 0}) {
    device.set_param(p::kPlay, static_cast<float>(play));
    device.set_param(p::kRow, static_cast<float>(play));
    const Mono x = mono(render(device, 0.2f, kRate));
    HOLDS(corner(x) < 0.003 && finite(x), "Play goes to %d with no click (%.3g)", play, corner(x));
  }
}

static void check_steals() {
  // Nine and more low rings for eight drums: the ninth hushes the quietest
  // and lands softly. Beside it, the same ninth stroke with a drum free.
  const Sets low = with(kBare, {{p::kRing, 12.0f}, {p::kHit, 0.0f}});
  const auto ninth = [&](int others) {
    device.init(kRate);
    apply(low);
    for (int k = 0; k < others; ++k) device.note_on(k, 60.0f + 7.0f * k, k == 3 ? 0.4f : 0.7f);
    render(device, 0.7f, kRate);
    device.note_on(20, 131.0f, 0.7f);
    return mono(render(device, 0.3f, kRate));
  };
  const Mono taken = ninth(8), free = ninth(7);
  HOLDS(corner(taken) < 2.0 * corner(free), "a drum is taken with no click (%.3g for %.3g)", corner(taken), corner(free));
  HOLDS(std::fabs(db(tone_level(taken, 131.0, kRate, at(0.05)) / tone_level(free, 131.0, kRate, at(0.05)))) < 1.5, "and the new one sounds whole");
  // Let go, bent and struck again inside the few milliseconds it waits.
  device.init(kRate);
  apply(with(low, {{p::kChoke, 1.0f}}));
  for (int k = 0; k < 8; ++k) device.note_on(k, 60.0f + 7.0f * k, 0.7f);
  render(device, 0.2f, kRate);
  device.note_on(20, 131.0f, 0.7f);
  device.note_finger(20, 0, 3.0f);
  device.note_on(20, 131.0f, 0.7f);
  device.note_on(21, 150.0f, 0.7f);
  device.note_off(20);
  for (int k = 0; k < 8; ++k) device.note_off(k);
  device.note_off(21);
  render(device, 1.0f, kRate);
  HOLDS(loudest(render(device, 0.2f, kRate)) == 0.0, "no drum is left held after a steal");
  // One id at a pitch, at another and at the first again, then one key up.
  device.init(kRate);
  apply(with(low, {{p::kChoke, 1.0f}}));
  for (float hz : {110.0f, 164.0f, 110.0f}) {
    device.note_on(7, hz, 0.7f);
    render(device, 0.02f, kRate);
  }
  device.note_off(7);
  render(device, 1.0f, kRate);
  HOLDS(loudest(render(device, 0.2f, kRate)) == 0.0, "one key up ends a key sent at three pitches");
}

static void check_same_everywhere() {
  // Block sizes, across a silence in which it falls asleep, with everything on.
  const auto phrase = [&](int block, float rate) {
    device.init(rate);
    apply({{p::kDrift, 0.8f}, {p::kPlay, 4.0f}, {p::kRow, 5.0f}, {p::kNoise, 0.5f}, {p::kRing, 0.3f}, {p::kSwing, 0.5f}});
    Stereo all;
    for (int turn = 0; turn < 2; ++turn) {
      device.note_on(1, 220.0f, 0.8f);
      device.note_on(2, 330.0f, 0.6f);
      device.note_on(3, 415.0f, 0.6f);
      device.note_finger(2, 0, 1.5f);
      all = concat(all, render(device, 1.024f, rate, block));
      for (int k = 1; k < 4; ++k) device.note_off(k);
      all = concat(all, render(device, 2.048f, rate, block));
    }
    return mono(all);
  };
  phrase(128, kRate);
  device.note_on(9, 100.0f, 1.0f);  // init has to forget what still sounds
  render(device, 0.1f, kRate);
  const Mono plain = phrase(128, kRate);
  for (int block : {1, 7, 2048}) HOLDS(worst_gap(plain, phrase(block, kRate)) < 1.0e-6, "blocks of %d give the same (%.2g)", block, worst_gap(plain, phrase(block, kRate)));
  HOLDS(worst_gap(plain, phrase(128, kRate)) == 0.0, "and init starts all of it over");
  // Rates.
  double level[3], bright[3];
  int n = 0;
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    const Mono x = stroke({{p::kDrift, 0.0f}, {p::kNoise, 0.0f}}, 57, 0.7f, 1.0f, rate);
    level[n] = db(rms(x));
    bright[n++] = db(tone_level(x, 1200.0, rate, 0, at(0.01, rate)));
    HOLDS(std::fabs(cents_off(x, 110.0, 0.2, 0.8, rate)) < 3.0, "in tune at %.0f Hz", rate);
  }
  HOLDS(std::fabs(level[0] - level[1]) < 0.3 && std::fabs(level[2] - level[1]) < 0.3, "one level at every rate (%.2f %.2f %.2f)", level[0], level[1], level[2]);
  HOLDS(std::fabs(bright[2] - bright[1]) < 4.0, "and one attack (%.1f and %.1f dB at 1.2 kHz)", bright[1], bright[2]);
}

static void check_no_runaway() {
  // Whatever the knobs say, with strokes and fingers thrown at it: bounded,
  // and what no finger feeds only ever dies.
  livemix::kit::Rng dice;
  dice.seed(77u);
  for (int turn = 0; turn < 40; ++turn) {
    device.init(kRate);
    for (int id = 0; id < p::kVolume; ++id) {
      device.set_param(id, p::kParamMin[id] + dice.uniform() * (p::kParamMax[id] - p::kParamMin[id]));
    }
    if (turn % 2 == 0) device.set_param(p::kShake, 1.0f);
    for (int e = 0; e < 60; ++e) {
      const int id = static_cast<int>(dice.uniform() * 12.0f);
      if (dice.uniform() < 0.6f) device.note_on(id, note_hz(24.0f + 80.0f * dice.uniform()), dice.uniform());
      else device.note_off(id);
      for (int k = 0; k < 17; ++k) device.note_finger(static_cast<int>(dice.uniform() * 12.0f), static_cast<int>(dice.uniform() * 3.0f), 100.0f * dice.bipolar());
      const Stereo s = render(device, 0.02f, kRate);
      if (!finite(s.left) || loudest(s) > 1.01) HOLDS(false, "patch %d stays bounded (%.2f)", turn, loudest(s));
    }
    for (int id = 0; id < 12; ++id) device.note_off(id);
    device.set_param(p::kRing, 0.15f);
    device.set_param(p::kNoiseTime, 0.1f);
    render(device, 3.0f, kRate);
    HOLDS(loudest(render(device, 0.2f, kRate)) == 0.0, "patch %d dies when it is let go", turn);
  }
}

static double seconds_used() {
  timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return t.tv_sec + 1.0e-9 * t.tv_nsec;
}

int main() {
  Conformance spec;
  spec.name = "struck-filters";
  spec.num_params = p::kNumParams;
  spec.mins = p::kParamMin;
  spec.maxs = p::kParamMax;
  spec.defaults = p::kParamDefault;
  spec.tail_seconds = 4.0f;
  spec.max_peak = 1.01f;
  check_instrument(device, spec, kRate);

  check_drum();
  check_bend();
  check_force();
  check_shake();
  check_row();
  check_choke();
  check_bends();
  check_press_and_slide();
  check_one_finger_alone();
  check_clicks();
  check_steals();
  check_same_everywhere();
  check_no_runaway();

  device.init(kRate);
  device.set_param(p::kRing, 12.0f);
  for (int k = 0; k < 8; ++k) device.note_on(k, note_hz(45.0f + 3.0f * k), 0.7f);
  const double start = seconds_used();
  render(device, 6.0f, kRate);
  std::printf("eight drums ringing: %.2f%% of real time (native, processor time)\n", (seconds_used() - start) / 6.0 * 100.0);
  report_cost("struck-filters", 4.0f, kRate, [] { render(device, 4.0f, kRate); });
  return finish("struck-filters");
}
