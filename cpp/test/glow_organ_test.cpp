// Native harness of the glow organ: what every instrument has to keep, then
// what makes this one what it is, each line a measurement.

#include "../devices/glow-organ/glow_organ.h"

#include <ctime>

#include "glow_organ_measures.h"

using namespace livemix;
using namespace livemix::glow_organ;
using namespace glow_measures;

namespace {

GlowOrgan organ;  // one static instance, as in the module

// The bare tones: one stop on a wire, with nothing that detunes or adds.
void bare(float rate = kRate) {
  organ.init(rate);
  for (int id : {kFour, kTwo, kVibrato, kAge, kRub, kDrive, kHum, kSpring, kClick, kCabinet}) organ.set_param(id, 0.0f);
}

void levels_and_tuning() {
  for (int tab = 0; tab < 5; ++tab) {
    for (int midi = 36; midi <= 84; midi += 6) {
      organ.init(kRate);
      organ.set_param(kTab, static_cast<float>(tab));
      organ.note_on(1, key(midi), 0.7f);
      const double level = db(loudest(render(organ, 0.8f, kRate)));
      if (level <= -24.0 || level >= -10.0) std::printf("tab %d, key %d: %.1f dBFS\n", tab, midi, level);
      EXPECT(level > -24.0 && level < -10.0, "one key peaks between -24 and -10 dBFS");
    }
  }
  // A scale is even: what the room gives back does not swallow single keys.
  double before = 0.0, most = 0.0;
  for (int midi = 48; midi <= 84; ++midi) {
    organ.init(kRate);
    organ.set_param(kVibrato, 0.0f);
    organ.set_param(kSpring, 0.0f);
    organ.note_on(1, key(midi), 0.7f);
    const Stereo s = render(organ, 0.8f, kRate);
    const double level = db(std::hypot(rms(s.left, at(0.3), at(0.8)), rms(s.right, at(0.3), at(0.8))));
    if (midi > 48) most = std::max(most, std::fabs(level - before));
    before = level;
  }
  std::printf("a scale at the defaults: %.1f dB from one key to the next at most\n", most);
  EXPECT(most < 4.0, "neighbouring keys are nearly as loud");
  // At the defaults, with the vibrato still: no key is more than 3 cents out.
  for (int midi = 36; midi <= 84; midi += 7) {
    organ.init(kRate);
    organ.set_param(kVibrato, 0.0f);
    organ.note_on(1, key(midi), 0.7f);
    const Stereo s = render(organ, 2.0f, kRate);
    EXPECT_NEAR(cents(pitch_near(s.left, key(midi), 0.5, 2.0), key(midi)), 0.0, 3.0, "a key is in tune at the defaults");
  }
  // A tuning of nineteen steps gets nineteen oscillators, to a tenth of a cent.
  const auto step = [](int n) { return 220.0 * std::pow(2.0, n * 4 / 19.0); };
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    bare(rate);
    for (int n = 0; n < 5; ++n) organ.note_on(n, static_cast<float>(step(n)), 0.7f);
    const Stereo s = render(organ, 3.0f, rate);
    for (int n = 0; n < 5; ++n) {
      EXPECT_NEAR(cents(pitch_near(s.left, step(n), 0.5, 3.0, rate), step(n)), 0.0, 0.1, "a frequency is taken as it is given");
    }
  }
}

// Sixty-one keys that share no pitch, so that each fundamental stands alone.
void every_key_at_once() {
  bare();
  organ.set_param(kTab, 4.0f);
  const auto hz = [](int n) { return 70.0f * std::pow(2.0f, static_cast<float>(n) * 0.913f / 12.0f); };
  for (int n = 0; n < 61; ++n) organ.note_on(n, hz(n), 0.8f);
  const Stereo all = render(organ, 4.0f, kRate);
  std::vector<double> level;
  for (int n = 0; n < 61; ++n) level.push_back(db(tone_level(all.left, hz(n), kRate, at(1.0), at(4.0))));
  const double least = *std::min_element(level.begin(), level.end());
  const double most = *std::max_element(level.begin(), level.end());
  std::printf("61 keys down: each sounds, between %.1f and %.1f dBFS; peak %.1f dBFS\n", least, most, db(loudest(all)));
  EXPECT(most - least < 16.0, "with 61 keys down each is still there");
  // One key goes: only that one is missing.
  organ.note_off(30);
  const Stereo rest = render(organ, 4.0f, kRate);
  EXPECT(db(tone_level(rest.left, hz(30), kRate, at(1.0), at(4.0))) < level[30] - 25.0, "a key that is let go is gone");
  for (int n : {0, 29, 31, 60}) {
    EXPECT_NEAR(db(tone_level(rest.left, hz(n), kRate, at(1.0), at(4.0))), level[n], 1.0, "and no other");
  }
}

// The chord of ten keys at full touch, 32 keys side by side, and ten with every
// stop out and the hardest contacts there are, all closing in one moment.
void headroom() {
  double worst = 0.0;
  for (int cabinet = 0; cabinet < 3; ++cabinet) {
    for (int tab = 0; tab < 5; ++tab) {
      for (int way = 0; way < 3; ++way) {
        organ.init(kRate);
        organ.set_param(kTab, static_cast<float>(tab));
        organ.set_param(kCabinet, static_cast<float>(cabinet));
        if (way == 2) {
          for (int id : {kEight, kFour, kTwo, kClick}) organ.set_param(id, 1.0f);
          organ.set_param(kAttack, 0.002f);
        }
        for (int n = 0; n < (way == 1 ? 32 : 10); ++n) organ.note_on(n, key(way == 1 ? 36 + n : 48 + 12 * (n / 3) + 4 * (n % 3)), 1.0f);
        worst = std::max(worst, loudest(render(organ, 1.0f, kRate)));
      }
    }
  }
  std::printf("ten and 32 keys at full touch peak at %.1f dBFS at most\n", db(worst));
  EXPECT(worst < 0.5, "ten and 32 keys stay under the knee of the clip");
}

void octaves_are_locked() {
  bare();
  for (float hz : {110.0f, 220.0f, 880.0f}) organ.note_on(static_cast<int>(hz), hz, 0.7f);
  const Stereo s = render(organ, 62.0f, kRate);
  double worst = 0.0;
  for (double hz : {110.0, 220.0, 440.0, 880.0, 1760.0}) {
    const double first = tone_phase(s.left, hz, kRate, at(1.0), at(2.0)), last = tone_phase(s.left, hz, kRate, at(61.0), at(62.0));
    // Every partial has turned by a whole share of the lowest one's turning.
    const double low = tone_phase(s.left, 110.0, kRate, at(61.0), at(62.0)) - tone_phase(s.left, 110.0, kRate, at(1.0), at(2.0));
    worst = std::max(worst, std::fabs(std::remainder(last - first - low * hz / 110.0, 2.0 * kPi)));
    EXPECT_NEAR(db(tone_level(s.left, hz, kRate, at(1.0), at(2.0))), db(tone_level(s.left, hz, kRate, at(61.0), at(62.0))), 0.02,
                "octaves neither beat nor drift in a minute");
  }
  std::printf("octaves after a minute: %.4f rad apart at most\n", worst);
  EXPECT(worst < 0.03, "the phase between octaves is the same after a minute");
}

void fifths_beat_as_tuned() {
  const double expected = 660.0 - 2.0 * key(64);
  double depth[2], rate[2];
  for (int just : {0, 1}) {
    bare();
    organ.set_param(kTab, 4.0f);
    organ.note_on(1, 220.0f, 0.7f);
    organ.note_on(2, just ? 330.0f : key(64), 0.7f);
    beat(render(organ, 12.0f, kRate), 660.0, expected, &depth[just], &rate[just]);
  }
  std::printf("a tempered fifth beats %.3f times a second (%.3f by its tuning), %.1f dB deep\n", rate[0], expected, depth[0]);
  EXPECT_NEAR(rate[0], expected, 0.03, "a fifth beats as its tuning says");
  EXPECT(depth[0] > 3.0, "and one hears it");
  EXPECT(depth[1] < 0.05, "a just fifth stands still");
}

void keys_rub() {
  double at_full = 0.0;
  for (float rub : {0.0f, 0.35f, 1.0f}) {
    bare();
    organ.set_param(kRub, rub);
    organ.note_on(1, key(72), 0.7f);
    organ.note_on(2, key(76), 0.7f);
    const Stereo s = render(organ, 4.0f, kRate);
    const double low = pitch_near(s.left, key(72), 1.0, 4.0), high = pitch_near(s.left, key(76), 1.0, 4.0);
    const double tone = db(tone_level(s.left, low, kRate, at(1.0), at(4.0)));
    const double under = db(tone_level(s.left, high - low, kRate, at(1.0), at(4.0))) - tone;
    const double over = db(tone_level(s.left, high + low, kRate, at(1.0), at(4.0))) - tone;
    std::printf("rub %.2f: difference tone %.1f dB, sum tone %.1f dB to the key\n", rub, under, over);
    if (rub == 0.0f) EXPECT(under < -95.0 && over < -95.0, "no key adds a note nobody pressed at Rub 0");
    if (rub == 0.35f) EXPECT(under > -42.0 && under < -28.0, "at the default they are felt and hardly heard");
    if (rub == 1.0f) at_full = under;
  }
  EXPECT(at_full > -18.0, "at Rub 1 they are plainly there");
  // A cluster comes in under a held key: that dips, is bent by cents, and comes back.
  for (float rub : {0.0f, 0.35f, 1.0f}) {
    bare();
    organ.set_param(kRub, rub);
    organ.note_on(1, key(85), 0.7f);
    render(organ, 2.0f, kRate);
    for (int n = 0; n < 6; ++n) organ.note_on(10 + n, key(60 + n), 0.8f);
    const Stereo with = render(organ, 3.0f, kRate);
    double most = 0.0;
    for (double t = 0.02; t < 0.3; t += 0.02) most = std::max(most, std::fabs(cents(pitch_near(with.left, key(85), t, t + 0.1), key(85))));
    const double rest = std::fabs(cents(pitch_near(with.left, key(85), 2.0, 3.0), key(85)));
    std::printf("rub %.2f: a cluster bends a held key by up to %.2f cents, later by %.2f\n", rub, most, rest);
    if (rub == 0.0f) EXPECT(most < 0.3 && rest < 0.05, "at Rub 0 no key moves another");
    if (rub == 0.35f) EXPECT(most > 1.5 && most < 8.0 && rest < 3.0, "at the default a held key gives way a little, and is in tune again");
    if (rub == 1.0f) EXPECT(most > 10.0 && most < 40.0 && rest < 0.6 * most, "at Rub 1 one hears it bent");
  }
}

void it_bends_smoothly() {
  const auto still = [] {
    organ.init(kRate);
    for (int id : {kVibrato, kAge, kHum, kSpring, kClick}) organ.set_param(id, 0.0f);
  };
  double all = 0.0, top = 0.0;
  const std::vector<float> chord = {key(50), key(57), key(65), key(72), key(76)};
  const auto listen = [&] {
    for (size_t n = 0; n < chord.size(); ++n) organ.note_on(static_cast<int>(n), chord[n], 0.7f);
    dirt(render(organ, 3.8f, kRate), chord, &all, &top);
  };
  for (int tab = 0; tab < 5; ++tab) {
    still();
    organ.set_param(kTab, static_cast<float>(tab));
    listen();
    std::printf("a chord at the defaults, tab %d: %.1f dB between its partials, %.1f over 3 kHz\n", tab, all, top);
    EXPECT(top < -58.0 && all < -30.0, "the rub of a chord is felt and is not dirt");
  }
  // Drive goes up a slope with no corner in it: every step adds, each less than the last.
  double before = 0.0, step_before = 99.0;
  for (int n = 1; n <= 8; ++n) {
    still();
    organ.set_param(kRub, 0.0f);
    organ.set_param(kDrive, 0.125f * static_cast<float>(n));
    listen();
    if (n > 1) {
      EXPECT(all > before + 0.5 && all - before < step_before + 1.0, "drive climbs with no corner");
      step_before = all - before;
    }
    if (n == 1 || n == 4 || n == 8) std::printf("drive %.3f: %.1f dB between the partials, %.1f over 3 kHz\n", 0.125 * n, all, top);
    before = all;
  }
  EXPECT(all > -26.0 && all < -15.0 && top < -45.0, "at the end it growls and does not rasp");
}

void contacts_click() {
  // The same strike with and without its contacts: what is left is the click.
  std::vector<std::vector<float>> clicks;
  for (float click : {0.0f, 1.0f}) {
    bare();
    organ.set_param(kClick, click);
    for (size_t strike = 0; strike < 6; ++strike) {
      organ.note_on(1, 220.0f, 0.7f);
      const Stereo s = render(organ, 0.3f, kRate);
      organ.note_off(1);
      render(organ, 0.5f, kRate);
      if (click == 0.0f) clicks.push_back(s.left);
      for (size_t i = 0; click > 0.0f && i < s.size(); ++i) clicks[strike][i] = s.left[i] - clicks[strike][i];
    }
  }
  bare();
  organ.note_on(1, 220.0f, 0.7f);
  const double tone = loudest(render(organ, 0.6f, kRate));
  double alike = 0.0, loud = 0.0, quiet = 1.0, late = 0.0;
  for (size_t a = 0; a < clicks.size(); ++a) {
    loud = std::max(loud, peak(clicks[a]));
    quiet = std::min(quiet, peak(clicks[a]));
    late = std::max(late, peak(clicks[a], at(0.06)));
    for (size_t b = 0; b < a; ++b) alike = std::max(alike, std::fabs(correlation(clicks[a], clicks[b], 0, at(0.02))));
  }
  std::printf("clicks: %.1f to %.1f dB to the tone, the two most alike correlate %.2f\n", db(quiet / tone), db(loud / tone), alike);
  EXPECT(alike < 0.95, "no click comes twice");
  EXPECT(loud < tone * 1.1 && quiet > tone * 0.08, "a click is heard and stays under its key");
  EXPECT(late < tone * 0.01, "a click is over in 60 ms");
}

void vibrato_is_common() {
  bare();
  organ.set_param(kVibrato, 1.0f);
  organ.set_param(kVibratoRate, 5.0f);
  organ.note_on(1, 440.0f, 0.7f);
  organ.note_on(2, 440.0f * 1.3347f, 0.7f);
  const Stereo s = render(organ, 3.0f, kRate);
  double most[2] = {0.0, 0.0}, least[2] = {1.0e9, 1.0e9}, apart = 0.0;
  for (double t = 1.0; t < 1.4; t += 0.02) {
    double c[2];
    for (int k = 0; k < 2; ++k) {
      const double hz = k == 0 ? 440.0 : 440.0 * 1.3347;
      c[k] = cents(dominant_frequency(s.left, kRate, hz * 0.96, hz * 1.04, at(t), at(t + 0.04)), hz);
      most[k] = std::max(most[k], c[k]);
      least[k] = std::min(least[k], c[k]);
    }
    apart = std::max(apart, std::fabs(c[0] - c[1]));
  }
  std::printf("vibrato: %.0f cents up and down, two keys at most %.1f cents apart in it\n", most[0] - least[0], apart);
  EXPECT(most[0] - least[0] > 40.0 && most[0] - least[0] < 75.0, "the vibrato is a third of a semitone each way at most");
  EXPECT(apart < 6.0, "all oscillators swing together");
}

void one_finger_chords() {
  static constexpr int kSteps[3][4] = {{0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}};
  double weakest = 0.0, strongest_other = -200.0;
  for (int root = 36; root < 48; ++root) {
    for (int kind = 0; kind < 3; ++kind) {
      bare();
      organ.set_param(kLower, 2.0f);
      organ.set_param(kChord, static_cast<float>(kind));
      organ.set_param(kLowerLevel, 1.0f);
      organ.note_on(1, key(root), 0.7f);
      const Stereo s = render(organ, 0.9f, kRate);
      for (int pc = 1; pc < 12; ++pc) {
        // The octave from the E flat under middle C, where the chords lie.
        const double level = db(tone_level(s.left, key(51 + (root + pc - 51 + 120) % 12), kRate, at(0.2), at(0.9)));
        const bool played = pc == kSteps[kind][1] || pc == kSteps[kind][2] || pc == kSteps[kind][3];
        (played ? weakest : strongest_other) = played ? std::min(weakest, level) : std::max(strongest_other, level);
      }
    }
  }
  std::printf("chords: each of their notes is over %.1f dBFS, any other under %.1f\n", weakest, strongest_other);
  EXPECT(weakest > -40.0 && weakest > strongest_other + 8.0, "one lower key plays major, minor and seventh on every root");
  // With the hands on a just third the chord takes theirs.
  bare();
  organ.set_param(kLower, 2.0f);
  organ.note_on(2, key(36) * 5.0f, 0.7f);
  organ.note_on(1, key(36), 0.7f);
  const Stereo s = render(organ, 3.0f, kRate);
  EXPECT_NEAR(cents(pitch_near(s.left, key(36) * 2.5, 0.5, 3.0), key(36) * 2.5), 0.0, 0.5, "a chord takes the tuning of the hands");
}

void choices_are_far_apart() {
  const auto chord = [](int id, float value) {
    organ.init(kRate);
    organ.set_param(kTone, 12000.0f);
    organ.set_param(id, value);
    const int keys[5] = {50, 57, 65, 72, 76};
    for (int n = 0; n < 5; ++n) organ.note_on(n, key(keys[n]), 0.7f);
    return print_of(render(organ, 2.0f, kRate));
  };
  const auto nearest = [](const std::vector<Print>& of) {
    double least = 99.0;
    for (size_t a = 0; a < of.size(); ++a) {
      for (size_t b = 0; b < a; ++b) least = std::min(least, print_distance(of[a], of[b]));
    }
    return least;
  };
  std::vector<Print> tabs, boxes;
  for (int t = 0; t < 5; ++t) tabs.push_back(chord(kTab, static_cast<float>(t)));
  for (int c = 0; c < 3; ++c) boxes.push_back(chord(kCabinet, static_cast<float>(c)));
  // The lower keys by themselves, their level up: one finger, one key after the other.
  std::vector<Print> lower;
  for (int l = 0; l < 3; ++l) {
    organ.init(kRate);
    organ.set_param(kLower, static_cast<float>(l));
    organ.set_param(kLowerLevel, 1.0f);
    organ.note_on(1, key(40), 0.7f);
    Stereo s = render(organ, 1.2f, kRate);
    organ.note_off(1);
    organ.note_on(2, key(45), 0.7f);
    s = concat(s, render(organ, 1.2f, kRate));
    lower.push_back(print_of(s));
  }
  std::printf("the two nearest ways of the lower keys %.1f\n", nearest(lower));
  EXPECT(nearest(lower) > 3.0, "the three ways of the lower keys are over 3 dB apart");
  std::printf("the two nearest tabs are %.1f dB of print distance apart, the two nearest cabinets %.1f\n", nearest(tabs), nearest(boxes));
  EXPECT(nearest(tabs) > 3.0, "the five tabs are over 3 dB apart");
  EXPECT(nearest(boxes) > 3.0, "the three cabinets are over 3 dB apart");
}

void spring_hum_swell_touch() {
  for (float spring : {0.0f, 1.0f}) {
    organ.init(kRate);
    organ.set_param(kSpring, spring);
    organ.set_param(kHum, 0.0f);
    organ.note_on(1, 440.0f, 0.8f);
    render(organ, 0.4f, kRate);
    organ.note_off(1);
    const Stereo s = render(organ, 1.0f, kRate);
    const double tail = db(rms(s.left, at(0.4), at(0.9)));
    std::printf("spring %.0f: half a second after the key %.1f dBFS\n", spring, tail);
    EXPECT(spring == 0.0f ? tail < -110.0 : tail > -50.0, "the spring rings behind the keys, and not at 0");
  }
  double hum[3];  // under one key, under eight, and with the knob at 0
  for (int k = 0; k < 3; ++k) {
    bare();
    organ.set_param(kHum, k < 2 ? 1.0f : 0.0f);
    for (int n = 0; n < (k == 1 ? 8 : 1); ++n) organ.note_on(n, key(69 + 2 * n), 0.7f);
    hum[k] = db(tone_level(render(organ, 2.5f, kRate).left, 100.0, kRate, at(1.0), at(2.5)));
  }
  std::printf("hum: %.1f dBFS under one key, %.1f under eight, %.1f with Hum at 0\n", hum[0], hum[1], hum[2]);
  EXPECT(hum[1] > hum[0] + 1.5 && hum[1] < -30.0, "the hum grows with the keys and stays a hum");
  EXPECT(hum[2] < -120.0, "the hum goes to none");

  const auto one = [](float tab, float swell, float touch) {
    organ.init(kRate);
    organ.set_param(kTab, tab);
    organ.set_param(kSwell, swell);
    organ.set_param(kTone, 9000.0f);
    organ.set_param(kCabinet, 0.0f);
    organ.note_on(1, key(60), touch);
    return render(organ, 1.0f, kRate);
  };
  const Stereo shut = one(4.0f, 0.0f, 0.7f), open = one(4.0f, 1.0f, 0.7f);
  EXPECT(db(rms(open.left) / rms(shut.left)) > 20.0, "the pedal opens the level");
  const double highs = 10.0 * std::log10(energy_above(open.left, 1500.0, kRate, at(0.3)) / energy_above(shut.left, 1500.0, kRate, at(0.3)));
  std::printf("pedal down to up: %.1f dB louder, the share over 1.5 kHz %.1f dB more\n", db(rms(open.left) / rms(shut.left)), highs);
  EXPECT(highs > 3.0, "and the brightness with it");
  const Stereo soft = one(0.0f, 0.8f, 0.2f), hard = one(0.0f, 0.8f, 1.0f);
  const double louder = db(rms(hard.left, at(0.3)) / rms(soft.left, at(0.3)));
  const double brighter = brightness(hard.left, key(60), 0.3, 1.0) - brightness(soft.left, key(60), 0.3, 1.0);
  std::printf("touch 0.2 to 1: %.1f dB louder, %.1f semitones brighter\n", louder, brighter);
  EXPECT(louder > 3.0 && brighter > 2.0, "touch changes the tone as well as the level");
}

void knobs_do_not_click() {
  // The reference has no event in it: the same chord at rest at either end.
  const auto chord = [] {
    organ.init(kRate);
    organ.set_param(kClick, 0.0f);
    organ.set_param(kLower, 2.0f);
    for (int midi : {43, 62, 65, 69}) organ.note_on(midi, key(midi), 0.7f);
  };
  for (int id = 0; id < kNumParams; ++id) {
    const float lo = kParamMin[id], hi = kParamMax[id];
    const bool choice = id == kTab || id == kLower || id == kChord || id == kCabinet;
    double still = 0.0;
    const int places = choice ? static_cast<int>(hi) : 2;
    for (int place = 0; place <= places; ++place) {
      chord();
      organ.set_param(id, lo + static_cast<float>(place) / static_cast<float>(places) * (hi - lo));
      const Stereo s = render(organ, 0.7f, kRate);
      still = std::max(still, std::max(jerk(s.left, 0.2, 0.7), jerk(s.right, 0.2, 0.7)));
    }
    chord();
    Stereo s = render(organ, 0.3f, kRate);
    const int steps = choice ? 12 : 60;
    for (int n = 0; n <= steps; ++n) {
      const float share = 0.5f - 0.5f * std::cos(2.0f * static_cast<float>(kPi) * static_cast<float>(n) / static_cast<float>(steps));
      organ.set_param(id, choice ? static_cast<float>(n % (static_cast<int>(hi) + 1)) : lo + share * (hi - lo));
      s = concat(s, render(organ, choice ? 0.08f : 0.012f, kRate));
    }
    const double moved = std::max(jerk(s.left, 0.25, 9.0), jerk(s.right, 0.25, 9.0));
    if (moved >= 1.8 * still) std::printf("knob %d: %.2f times the sharpest at rest\n", id, moved / still);
    EXPECT(moved < 1.8 * still, "a knob that moves under held keys does not click");
  }
}

void one_id_at_two_pitches() {
  for (float second : {330.0f, 100.0f}) {
    organ.init(kRate);
    organ.set_param(kLower, 1.0f);
    for (float hz : {220.0f, second, 220.0f}) {
      organ.note_on(1, hz, 0.7f);
      render(organ, 0.1f, kRate);
    }
    organ.note_off(1);
    render(organ, 9.0f, kRate);
    EXPECT(loudest(render(organ, 0.2f, kRate)) == 0.0, "one release ends an id that was struck at two pitches");
  }
}

void blocks_are_alike() {
  // A phrase, a silence long enough to fall asleep in, knobs turned in it, and
  // another phrase with a finger that moves.
  const Script script = [](int n) {
    if (n == 0) organ.set_param(kSpring, 0.0f);
    if (n == 1 || n == 3) organ.note_on(n, 110.3f * static_cast<float>(n), 0.7f);
    if (n == 6 || n == 8) organ.note_off(n == 6 ? 1 : 3);
    if (n == 60) organ.set_param(kTab, 3.0f);
    if (n == 130) organ.note_on(5, 262.0f, 0.6f);
    if (n == 131) organ.note_on(4, 131.0f, 0.6f);
    if (n > 131 && n < 140) organ.note_finger(5, 0, static_cast<float>(n - 131) * 0.5f);
    if (n == 140) organ.set_param(kCabinet, 2.0f);
    if (n == 142) organ.note_off(5);
  };
  std::vector<Stereo> out;
  for (int block : {1, 7, 128, 2048}) {
    organ.init(kRate);
    out.push_back(played(organ, script, 150, block));
  }
  EXPECT(out[0].left == out[1].left && out[1].left == out[2].left && out[2].left == out[3].left && out[0].right == out[3].right,
         "blocks of 1, 7, 128 and 2048 give the same samples across a silence");
  EXPECT(loudest(out[0], 6.0, 6.45) == 0.0 && loudest(out[0], 6.6, 7.4) > 0.01, "it slept between the phrases");
}

void rates_are_alike() {
  double level[3], bright[3];
  int k = 0;
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    organ.init(rate);
    organ.set_param(kVibrato, 0.0f);
    organ.set_param(kTab, 4.0f);
    for (int midi : {50, 57, 65, 72, 76}) organ.note_on(midi, key(midi), 0.7f);
    const Stereo s = render(organ, 3.0f, rate);
    level[k] = db(rms(s.left, at(0.5, rate)));
    // The meter's own filter reads a little less at a low rate; that is put back.
    bright[k++] = 10.0 * std::log10(energy_above(s.left, 1500.0, rate, at(0.5, rate))) + 8.686 * 2.0 * kPi * 1500.0 / rate;
  }
  std::printf("44.1, 48 and 96 kHz: %.2f, %.2f, %.2f dBFS, over 1.5 kHz %.1f, %.1f, %.1f dB\n", level[0], level[1], level[2], bright[0], bright[1], bright[2]);
  EXPECT(std::fabs(level[0] - level[1]) < 0.7 && std::fabs(level[2] - level[1]) < 0.7, "as loud at every sample rate");
  EXPECT(std::fabs(bright[0] - bright[1]) < 1.0 && std::fabs(bright[2] - bright[1]) < 1.0, "and as bright");
}

void nothing_folds_back() {
  // Three octaves over middle C with everything open: what is no partial.
  bare();
  organ.set_param(kTab, 3.0f);
  organ.set_param(kTone, 12000.0f);
  organ.set_param(kTwo, 1.0f);
  organ.set_param(kDrive, 1.0f);
  const double hz = 2099.0;
  organ.note_on(1, static_cast<float>(hz), 0.7f);
  const Stereo s = render(organ, 2.0f, kRate);
  double fold = 0.0;
  for (int n = 8; n < 40; ++n) {
    const double back = std::fabs(std::remainder(n * hz, kRate));
    if (back > 200.0 && std::fabs(std::remainder(back, hz)) > 50.0) fold = std::max(fold, tone_level(s.left, back, kRate, at(0.5), at(2.0)));
  }
  const double under = db(fold / tone_level(s.left, hz, kRate, at(0.5), at(2.0)));
  std::printf("folded back at 2.1 kHz, driven hard: %.1f dB to the key\n", under);
  EXPECT(under < -80.0, "what the bent stages fold back is not heard");
}

#include "glow_organ_fingers.h"

void more_keys_than_there_are() {
  organ.init(kRate);
  for (int n = 0; n < 200; ++n) organ.note_on(n, 20.0f + 11.3f * static_cast<float>(n), 1.0f);
  const Stereo s = render(organ, 0.3f, kRate);
  EXPECT(finite(s.left) && loudest(s) < 1.0, "two hundred keys are survived");
  organ.note_on(500, std::nanf(""), 1.0f);
  organ.note_on(501, INFINITY, 1.0f);
  organ.note_on(502, -3.0f, -INFINITY);
  for (int n = 0; n < 600; ++n) organ.note_off(n);
  render(organ, 9.0f, kRate);
  EXPECT(loudest(render(organ, 0.1f, kRate)) == 0.0, "and all let go");
  // A key whose last ramp ends in the very chunk it is struck again in. Every
  // moment around the end of its tail is tried, so one of them is that chunk.
  int lost = 0;
  constexpr int kTries = 900;
  for (int n = 0; n < kTries; ++n) {
    bare();
    organ.note_on(1, key(57), 0.7f);
    render(organ, 0.05f, kRate);
    organ.note_off(1);
    if (n > 0) render(organ, static_cast<float>(n * 16) / kRate, kRate);
    organ.note_on(1, key(57), 0.7f);
    if (rms(render(organ, 0.06f, kRate).left, at(0.03), at(0.06)) < 0.003) ++lost;
    organ.note_off(1);
  }
  char label[96];
  std::snprintf(label, sizeof label, "a key struck again as it dies away always sounds: %d of %d lost", lost, kTries);
  EXPECT(lost == 0, label);
}

void cost() {
  for (int keys : {8, 32}) {
    organ.init(kRate);
    for (int n = 0; n < keys; ++n) organ.note_on(n, key(40 + n), 0.7f);
    const std::clock_t start = std::clock();
    render(organ, 4.0f, kRate);
    const double share = static_cast<double>(std::clock() - start) / CLOCKS_PER_SEC / 4.0;
    std::printf("%d keys: %.2f%% of one core (native, processor time)\n", keys, 100.0 * share);
  }
}

}  // namespace

int main() {
  Conformance spec{"glow-organ", kNumParams, kParamMin, kParamMax, kParamDefault};
  spec.tail_seconds = 9.0f;
  spec.max_peak = 1.01f;
  check_instrument(organ, spec, kRate);
  const auto checks = {
      levels_and_tuning, every_key_at_once, headroom, octaves_are_locked, fifths_beat_as_tuned, keys_rub, it_bends_smoothly,
      contacts_click, vibrato_is_common, one_finger_chords, choices_are_far_apart, spring_hum_swell_touch, knobs_do_not_click,
      one_id_at_two_pitches, blocks_are_alike, rates_are_alike, nothing_folds_back, fingers_bend, fingers_press_and_slide,
      fingers_stay_on_their_key, fingers_leave_others_alone, a_strike_starts_at_rest, more_keys_than_there_are, cost,
  };
  for (void (*check)() : checks) check();
  return finish("glow-organ");
}
