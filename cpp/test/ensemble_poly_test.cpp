// Ensemble Poly: conformance, then each thing it has to do as a measurement.
// What measures keys, contours and fingers is in ensemble_poly_checks.h.

#include "../devices/ensemble-poly/ensemble_poly.h"
#include "support/test_kit.h"

#include <cstring>

#include "ensemble_poly_checks.h"

namespace {

void check_levels() {
  for (float hz : {65.41f, 130.81f, 261.63f, 523.25f, 1046.5f}) {
    const Stereo out = Player().note(hz, 3.0f);
    const double top = db(std::max(peak(out.left), peak(out.right)));
    EXPECT(top > -24.0 && top < -10.0, label("one note at %.0f Hz peaks at %.1f dBFS", hz, top));
  }
  Player ten;
  int id = 0;
  for (float hz : {65.4f, 98.0f, 130.8f, 164.8f, 196.0f, 261.6f, 293.7f, 329.6f, 392.0f, 523.3f}) ten.on(++id, hz, 1.0f);
  const Stereo out = ten.play(3.0f);
  const double top = std::max(peak(out.left), peak(out.right));
  EXPECT(top < 0.5, label("ten keys at gain 1 stay under the clip's knee: %.3f", top));
}

void check_tuning() {
  for (int wave = 0; wave < 4; ++wave) {
    for (float hz : {65.41f, 220.0f, 1046.5f}) {
      const double off = cents_off(plain({{kWave, static_cast<float>(wave)}}).note(hz, 1.5f).left, hz, 0.3f, 1.4f);
      // A pulse whose width moves carries its own middle with it, a little.
      EXPECT(std::fabs(off) < (wave == 3 ? 2.5 : 0.5), label("wave %d at %.0f Hz is %.2f cents out", wave, hz, off));
    }
  }
  // The lowered key, in every octave, and none of the eleven others.
  double low = 0.0, other = 0.0;
  for (int note = 40; note < 88; ++note) {
    const float hz = note_hz(note);
    const double off = cents_off(plain({{kLowKey, 5.0f}, {kLowCents, 31.0f}}).note(hz, 0.7f).left, hz, 0.15f, 0.65f);
    double& worst = note % 12 == 4 ? low : other;
    worst = std::max(worst, std::fabs(off + (note % 12 == 4 ? 31.0 : 0.0)));
  }
  EXPECT(low < 0.5 && other < 0.5, label("E is 31 cents down in every octave within %.2f, the others move by %.2f", low, other));
  // A just E, 14 cents under the key, is taken for E and is lowered from there.
  EXPECT_NEAR(cents_off(plain({{kLowKey, 5.0f}, {kLowCents, 20.0f}}).note(327.03f, 0.8f).left, 327.03f, 0.15f, 0.75f), -20.0, 0.5,
              "a key of a just tuning is lowered from where it was");
}

// The sub is read from the same count: its second harmonic keeps its phase
// against the fundamental of the wave above for as long as one likes.
void check_sub() {
  for (int down = 0; down < 2; ++down) {
    const double hz = 220.0, below = hz / (down == 0 ? 2.0 : 4.0);
    const Stereo out = plain({{kSubOctave, static_cast<float>(down)}, {kSub, 1.0f}}).note(220.0f, 9.0f);
    auto turned = [&](double f) { return tone_phase(out.left, f, 48000, 336000, 384000) - tone_phase(out.left, f, 48000, 48000, 96000); };
    double moved = turned(hz) - hz / below * turned(below);
    moved -= 2.0 * testkit::kPi * std::round(moved / (2.0 * testkit::kPi));
    EXPECT(std::fabs(moved) < 0.02, label("the sub %d down moves %.4f radians in 6 s", down + 1, moved));
    EXPECT(partial_db(out.left, below, hz, 48000) > -8.0, "the sub is heard where it should be");
  }
}

void check_filter() {
  // Singing: near the top of Resonance, with the filter on the keys, what is
  // loudest after the wave is a note of the filter's own, an octave and a
  // fifth over the key here.
  for (int note : {48, 60, 72}) {
    const float hz = note_hz(note);
    Stereo out[2];
    for (int sings : {0, 1}) {
      out[sings] = plain({{kCutoff, 784.89f}, {kKeyFollow, 1.0f}, {kSub, 0.0f}, {kResonance, static_cast<float>(sings)}}).note(hz, 1.5f, 0.6f);
    }
    auto rise = [&](double f) { return db(tone_level(out[1].left, f, 48000, 24000) / tone_level(out[0].left, f, 48000, 24000)); };
    EXPECT(rise(hz * 3.0) > 15.0 && rise(hz) > -4.0, label("on key %d the filter sings %.1f dB over none and the bass moves %.1f", note, rise(hz * 3.0), rise(hz)));
  }
  // What folds back from a high saw through an open filter.
  const double hz = 1046.5;
  const Stereo out = plain({{kCutoff, 14000.0f}, {kSub, 0.0f}}).note(1046.5f, 1.2f);
  double worst = 0.0;
  for (double at = 0.5 * hz; at < 16000.0; at += hz) {
    for (double beside : {-0.23, 0.0, 0.19}) worst = std::max(worst, tone_level(out.left, at + beside * hz, 48000, 24000));
  }
  const double folded = db(worst / tone_level(out.left, hz, 48000, 24000));
  EXPECT(folded < -60.0, label("between the partials of a C6 nothing is over %.1f dB", folded));
}

// The four waves by what tells them apart through an open filter.
void check_waves() {
  Stereo out[4];
  for (int w = 0; w < 4; ++w) out[w] = plain({{kWave, static_cast<float>(w)}, {kSub, 0.0f}, {kCutoff, 9000.0f}}).note(220.0f, 6.0f);
  EXPECT(partial_db(out[1].left, 440.0, 220.0) < partial_db(out[0].left, 440.0, 220.0) - 20.0, "the square is hollow and the saw is full");
  EXPECT(partial_db(out[2].left, 1980.0, 220.0) > partial_db(out[0].left, 1980.0, 220.0) + 8.0, "the thin pulse is nasal");
  EXPECT(moves_db(out[3].left, 440.0) > 12.0 && moves_db(out[3].left) < 4.0,
         label("the moving pulse turns its second partial by %.0f dB and keeps its level within %.1f", moves_db(out[3].left, 440.0), moves_db(out[3].left)));
}

void check_unison() {
  // Six oscillators: with Drift at none a few cents apart, and wider with it.
  double spans[2];
  for (int i = 0; i < 2; ++i) {
    const Stereo out = plain({{kPlay, 1.0f}, {kDrift, static_cast<float>(i)}}).note(440.0f, 11.0f);
    double sum = 0.0, square = 0.0;
    for (double c = -60.0; c <= 60.0; c += 1.0) {
      const double power = std::pow(tone_level(out.left, 440.0 * std::exp2(c / 1200.0), 48000, 48000), 2);
      sum += power;
      square += c * c * power;
    }
    spans[i] = std::sqrt(square / sum);
  }
  EXPECT(spans[0] > 1.0 && spans[0] < 4.5 && spans[1] > 2.5 * spans[0], label("unison is %.1f cents wide, and %.1f with all of Drift", spans[0], spans[1]));
  const double louder = db(rms(plain({{kPlay, 1.0f}}).note(220.0f, 4.0f).left, 24000) / rms(plain().note(220.0f, 4.0f).left, 24000));
  EXPECT(louder > -1.0 && louder < 5.0, label("six on one key are %.1f dB louder than one", louder));
}

// The time of every note of the arpeggio, and its pitch.
void check_arpeggio() {
  const float keys[6] = {220.0f, 277.18f, 329.63f, 440.0f, 554.37f, 659.26f};
  const int orders[3][10] = {{0, 1, 2, 3, 4, 5}, {5, 4, 3, 2, 1, 0}, {0, 1, 2, 3, 4, 5, 4, 3, 2, 1}};
  for (int play = 2; play <= 4; ++play) {
    Player p = plain({{kPlay, static_cast<float>(play)}, {kTempo, 75.0f}, {kRelease, 0.01f}});  // five notes a second
    for (int k : {2, 0, 1}) p.on(k + 1, keys[k]);
    const Stereo out = p.play(4.0f);
    int wrong = 0;
    double late = 0.0;
    for (size_t s = 0; s < 20; ++s) {
      const size_t from = s * 9600;
      double best = 0.01;
      int which = -1;
      for (int q = 0; q < 6; ++q) {
        const double level = tone_level(out.left, keys[q], 48000, from + 200, from + 5000);
        if (level > best) which = q;
        best = std::max(best, level);
      }
      wrong += which != orders[play - 2][s % (play == 4 ? 10 : 6)];
      if (s == 0) continue;
      size_t at = from - 1500;  // silence before it, sound right after: where it begins
      while (at < from + 2000 && std::fabs(out.left[at]) < 1.0e-3f) ++at;
      late = std::max(late, std::fabs(static_cast<double>(at) - static_cast<double>(from)));
    }
    EXPECT(wrong == 0 && late < 150.0, label("way of playing %d: %d notes of 20 wrong, begun within %.0f samples of their time", play, wrong, late));
  }
  // Left running goes on when the keys are let go, until another way is chosen.
  Player p = plain({{kPlay, 5.0f}, {kRelease, 0.05f}});
  for (int k = 0; k < 3; ++k) p.on(k + 1, keys[k]);
  p.play(1.0f);
  for (int k = 0; k < 3; ++k) p.off(k + 1);
  const Stereo alone = p.play(20.0f);
  EXPECT(rms(alone.left, 18 * 48000) > 0.3 * rms(alone.left, 0, 48000), "it plays on when it is left");
  p.set({{kPlay, 2.0f}});
  p.play(1.5f);
  EXPECT(peak(p.play(0.5f).left) == 0.0, "and is silent once another way is chosen");
}

void check_effects() {
  auto keys = [](float effect, float amount, std::initializer_list<float> hz, float seconds) {
    Player p = plain({{kEffect, effect}, {kEffectAmount, amount}});
    int id = 0;
    for (float f : hz) p.on(++id, f);
    return p.play(seconds);
  };
  auto chord = [&](float effect, float amount) { return keys(effect, amount, {220.0f, 329.63f}, 6.0f); };
  const Stereo dry = chord(0.0f, 1.0f), none = chord(3.0f, 0.0f);
  EXPECT(dry.left == dry.right, "with no effect the two sides are one");
  EXPECT(rms(mixed(none.left, 1.0f, dry.left, -1.0f)) < 1.0e-6, "at no amount an effect leaves the sound alone");

  const Stereo wet[4] = {dry, chord(1.0f, 0.8f), chord(2.0f, 0.8f), chord(3.0f, 0.8f)};
  double alike[4], folded[4];
  for (int e = 1; e < 4; ++e) {
    alike[e] = correlation(wet[e].left, wet[e].right, 48000);
    const double sides = std::sqrt((std::pow(rms(wet[e].left, 48000), 2) + std::pow(rms(wet[e].right, 48000), 2)) / 2.0);
    folded[e] = db(rms(mono(wet[e]), 48000) / sides);
    EXPECT(std::fabs(db(sides / rms(dry.left, 48000))) < 2.5, label("effect %d keeps the level: %.1f dB", e, db(sides / rms(dry.left, 48000))));
  }
  // Chorus: one side turned over, so the sum of both is the dry sound alone.
  const std::vector<float> added = mono(wet[1]);
  const float scale = static_cast<float>(rms(added, 48000) / rms(dry.left, 48000));
  EXPECT(rms(mixed(added, 1.0f, dry.left, -scale), 48000) < 0.02 * rms(added, 48000), "added up, the chorus is gone and the voices stay");
  EXPECT(alike[1] < 0.65 && alike[2] > 0.75, label("chorus is wide, %.2f, and phase near the middle, %.2f", alike[1], alike[2]));
  EXPECT(moves_db(mono(wet[2]), 1318.5) > 8.0, label("phase sweeps a partial by %.1f dB in mono", moves_db(mono(wet[2]), 1318.5)));
  // Ensemble: wide with the sides never turned over, still at the quick rate,
  // and with the bottom of the sound as it went in.
  EXPECT(alike[3] < 0.6 && alike[3] > 0.0 && folded[3] > -3.0, label("ensemble is wide, %.2f, and loses %.1f dB in mono", alike[3], folded[3]));
  EXPECT(trembling(wet[3].left, 220.0, 6.1) < 0.06, label("and does not flutter: %.3f of its level", trembling(wet[3].left, 220.0, 6.1)));
  for (float hz : {146.83f, 220.0f, 440.0f, 587.33f}) {
    const double moves = moves_db(keys(3.0f, 1.0f, {hz}, 8.0f).left);
    EXPECT(moves < 7.0, label("one note of %.0f Hz never goes out in it: %.1f dB", hz, moves));
  }
  const double bottom = db(tone_level(keys(3.0f, 1.0f, {55.0f}, 4.0f).left, 55.0, 48000, 48000) / tone_level(keys(0.0f, 1.0f, {55.0f}, 4.0f).left, 55.0, 48000, 48000));
  EXPECT(std::fabs(bottom) < 1.5, label("the bottom stays: %.1f dB", bottom));
  // Its two rates are there as sidebands of a high partial.
  const Stereo high = plain({{kEffect, 3.0f}, {kEffectAmount, 1.0f}, {kCutoff, 6000.0f}}).note(440.0f, 12.0f);
  double power[2] = {};
  for (int k = -4; k <= 4; ++k) {
    for (int quick : {0, 1}) {
      if (quick + std::abs(k) > 0) power[quick] += std::pow(tone_level(high.left, 1760.0 + 0.59 * k + 6.1 * quick, 48000, 48000), 2);
    }
  }
  const double carrier = std::pow(tone_level(high.left, 1760.0, 48000, 48000), 2);
  EXPECT(power[0] > carrier && power[1] > 0.03 * power[0] && power[1] < power[0], "the slow rate spreads a partial and the quick one a little");
}

void check_same_everywhere() {
  // Notes, a silence long enough to sleep in, and notes again. Events stand
  // where every block size has a boundary.
  Stereo pieces[3];
  for (int i = 0; i < 3; ++i) {
    const int block = i == 0 ? 128 : i == 1 ? 1 : 2048;
    Player p;
    for (float play : {0.0f, 5.0f}) {
      p.set({{kPlay, play}, {kRelease, 0.15f}});
      p.on(1, 220.0f);
      p.on(2, 330.0f, 0.6f);
      pieces[i] = concat(pieces[i], p.play(2048.0f * 12.0f / 48000.0f, block));
      p.off(1);
      p.off(2);
      p.set({{kPlay, 0.0f}});
      pieces[i] = concat(pieces[i], p.play(2048.0f * 40.0f / 48000.0f, block));
    }
    EXPECT(pieces[i].left == pieces[0].left && pieces[i].right == pieces[0].right, label("blocks of %d give the same sound", block));
  }
  double loud[3], bright[3];
  for (int i = 0; i < 3; ++i) {
    const float rate = i == 0 ? 48000.0f : i == 1 ? 44100.0f : 96000.0f;
    const Stereo out = plain({{kCutoff, 3000.0f}}, rate).note(440.0f, 1.5f);
    const size_t from = static_cast<size_t>(0.5f * rate);
    loud[i] = db(rms(out.left, from));
    bright[i] = db(tone_level(out.left, 4400.0, rate, from));
    EXPECT(std::fabs(loud[i] - loud[0]) < 0.3 && std::fabs(bright[i] - bright[0]) < 1.0 && std::fabs(cents_off(out.left, 440.0, 0.4f, 1.4f, rate)) < 0.5,
           label("at %.0f Hz: %.2f dB, tenth partial %.2f dB from 48 kHz", rate, loud[i] - loud[0], bright[i] - bright[0]));
  }
}

// What a chord has where none of its notes has a partial: the dirt of the sum.
void check_smooth() {
  for (float touch : {0.7f, 1.0f}) {
    Player p = plain({{kSub, 0.0f}});
    int id = 0;
    // Every partial a multiple of 50, but one key is seven hertz off: what the
    // two bend together stands between the partials of both.
    for (float hz : {200.0f, 257.0f, 300.0f, 500.0f}) p.on(++id, hz, touch);
    const Stereo out = p.play(2.5f);
    double dirt = 0.0;
    for (int hz = 33; hz < 6000; hz += 50) {
      if (hz % 257 >= 3 && hz % 257 <= 254) dirt += std::pow(tone_level(out.left, hz, 48000, 24000, 72000), 2) / 2.0;
    }
    const double under = db(std::sqrt(dirt * 24.0) / rms(out.left, 24000, 72000));
    EXPECT(under < -46.0, label("a chord of touch %.1f stays clean: %.1f dB of dirt", touch, under));
  }
  // The bucket lines: a chord at -12 dBFS less the same chord a thousandth as
  // loud, in the same sweep.
  static livemix::ensemble_poly_detail::BucketEffects line;
  for (int kind = 1; kind < 4; ++kind) {
    std::vector<float> kept[2];
    for (int pass = 0; pass < 2; ++pass) {
      line.prepare(48000.0f, 16);
      line.set(kind, 1.0f);
      line.wake();
      for (int i = 0; i < 48000; ++i) {
        if (i % 16 == 0) line.control();
        double x = 0.0;
        for (double hz : {146.9, 220.7, 349.3, 523.9}) x += 0.177 * std::sin(2.0 * testkit::kPi * hz * i / 48000.0);
        float left, right;
        line.process(static_cast<float>(x) * (pass == 0 ? 0.001f : 1.0f), &left, &right);
        kept[pass].push_back(left);
      }
    }
    const double bent = db(rms(mixed(kept[1], 1.0f, kept[0], -1000.0f), 4800) / rms(kept[1], 4800));
    EXPECT(bent < -50.0, label("effect %d bends a chord by %.1f dB", kind, bent));
  }
}

// A preset ends once its keys are let go, or whoever renders it waits for ever.
void check_presets() {
  std::FILE* file = std::fopen("cpp/devices/ensemble-poly/device.json", "r");
  static char text[65536];
  const size_t size = file ? std::fread(text, 1, sizeof text - 1, file) : 0;
  if (file) std::fclose(file);
  text[size] = 0;
  const char* presets = strstr(text, "\"presets\"");
  EXPECT(presets && !strstr(presets, "\"play\": 5"), "no preset is left running");
}

}  // namespace

int main() {
  Conformance spec{"ensemble-poly", kNumParams, kParamMin, kParamMax, kParamDefault};
  spec.tail_seconds = 6.0f;
  spec.max_peak = 1.01f;
  check_instrument(device, spec);
  for (auto check : {check_levels, check_tuning, check_sub, check_filter, check_waves, check_unison, check_arpeggio,
                     check_effects, check_contour, check_line, check_clicks, check_keys, check_fingers,
                     check_same_everywhere, check_smooth, check_presets}) {
    check();
  }
  device.init(48000.0f);
  for (int i = 0; i < 8; ++i) device.note_on(i + 1, 110.0f * std::exp2(static_cast<float>(i) / 4.0f), 0.7f);
  report_cost("ensemble-poly, eight keys", 5.0f, 48000.0f, [] { render(device, 5.0f, 48000.0f); });
  return finish("ensemble-poly");
}
