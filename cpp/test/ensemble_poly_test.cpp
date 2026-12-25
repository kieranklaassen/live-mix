// Ensemble Poly: conformance, then each thing it has to do as a measurement.
// Parts of the harness that measure keys, contours and fingers are in
// ensemble_poly_checks.h, those of fingers and of blocks beside it.

#include "../devices/ensemble-poly/ensemble_poly.h"
#include "support/test_kit.h"

#include "ensemble_poly_checks.h"
#include "ensemble_poly_finger_checks.h"

namespace {

// Six voices, their level and their pitch.
void check_levels() {
  for (float hz : {65.41f, 130.81f, 261.63f, 523.25f, 1046.5f}) {
    Player p;
    p.on(1, hz, 0.7f);
    const Stereo out = p.play(3.0f);
    const double top = db(std::max(peak(out.left), peak(out.right)));
    EXPECT(top > -24.0 && top < -10.0, label("one note at %.0f Hz peaks at %.1f dBFS", hz, top));
  }
  Player ten;
  const float keys[10] = {65.4f, 98.0f, 130.8f, 164.8f, 196.0f, 261.6f, 293.7f, 329.6f, 392.0f, 523.3f};
  for (int i = 0; i < 10; ++i) ten.on(i + 1, keys[i], 1.0f);
  const Stereo out = ten.play(3.0f);
  EXPECT(peak(out.left) < 0.5 && peak(out.right) < 0.5,
         label("ten keys at gain 1 stay under the clip's knee: %.3f", std::max(peak(out.left), peak(out.right))));
}

void check_tuning() {
  for (int wave = 0; wave < 4; ++wave) {
    for (float hz : {65.41f, 220.0f, 1046.5f}) {
      Player p = plain();
      p.set(kWave, static_cast<float>(wave));
      p.on(1, hz, 0.7f);
      const Stereo out = p.play(1.5f);
      const double off = cents_off(out.left, hz, 0.3f, 1.4f);
      // A pulse whose width moves carries its own middle with it, a little.
      EXPECT(std::fabs(off) < (wave == 3 ? 2.5 : 0.5), label("wave %d at %.0f Hz is %.2f cents out", wave, hz, off));
    }
  }
  // The lowered key, in every octave, and none of the eleven others.
  double worst_low = 0.0, worst_other = 0.0;
  for (int note = 40; note < 88; ++note) {
    Player p = plain();
    p.set(kLowKey, 5.0f);  // E
    p.set(kLowCents, 31.0f);
    const float hz = note_hz(note);
    p.on(1, hz, 0.7f);
    const Stereo out = p.play(0.7f);
    const double off = cents_off(out.left, hz, 0.15f, 0.65f);
    if (note % 12 == 4) {
      worst_low = std::max(worst_low, std::fabs(off + 31.0));
    } else {
      worst_other = std::max(worst_other, std::fabs(off));
    }
  }
  EXPECT(worst_low < 0.5, label("the low key is 31 cents down in every octave, within %.2f", worst_low));
  EXPECT(worst_other < 0.5, label("no other key moves: %.2f cents", worst_other));
  // A just E, 14 cents under the key, is taken for E and is lowered from there.
  Player just = plain();
  just.set(kLowKey, 5.0f);
  just.set(kLowCents, 20.0f);
  just.on(1, 327.03f, 0.7f);
  EXPECT_NEAR(cents_off(just.play(0.8f).left, 327.03f, 0.15f, 0.75f), -20.0, 0.5,
              "a key of a just tuning is lowered from where it was");
}

// The sub is read from the same count: its second harmonic keeps its phase
// against the fundamental of the wave above for as long as one likes.
void check_sub() {
  for (int down = 0; down < 2; ++down) {
    Player p = plain();
    p.set(kSubOctave, static_cast<float>(down));
    p.set(kSub, 1.0f);
    const float hz = 220.0f;
    p.on(1, hz, 0.7f);
    const Stereo out = p.play(9.0f);
    const double below = down == 0 ? hz / 2.0 : hz / 4.0;
    const size_t span = 48000;
    const double early_top = tone_phase(out.left, hz, 48000, 48000, 48000 + span);
    const double early_low = tone_phase(out.left, below, 48000, 48000, 48000 + span);
    const double late_top = tone_phase(out.left, hz, 48000, 7 * 48000, 7 * 48000 + span);
    const double late_low = tone_phase(out.left, below, 48000, 7 * 48000, 7 * 48000 + span);
    double moved = (late_top - early_top) - (down == 0 ? 2.0 : 4.0) * (late_low - early_low);
    moved -= 2.0 * testkit::kPi * std::round(moved / (2.0 * testkit::kPi));
    EXPECT(std::fabs(moved) < 0.02, label("the sub %d down moves %.4f radians in 6 s", down + 1, moved));
    EXPECT(tone_level(out.left, below, 48000, 48000) > 0.4 * tone_level(out.left, hz, 48000, 48000),
           "the sub is heard where it should be");
  }
}

void check_filter() {
  // Singing: near the top of Resonance, with the filter on the keys, what is
  // loudest after the wave is a note of the filter's own, an octave and a
  // fifth over the key here.
  for (int note : {48, 60, 72}) {
    const float hz = note_hz(note);
    Player p = plain();
    p.set(kCutoff, 261.63f * 3.0f);
    p.set(kKeyFollow, 1.0f);
    p.set(kResonance, 1.0f);
    p.set(kSub, 0.0f);
    p.on(1, hz, 0.6f);
    const Stereo out = p.play(1.5f);
    const double sings = tone_level(out.left, hz * 3.0f, 48000, 24000);
    p = plain();
    p.set(kCutoff, 261.63f * 3.0f);
    p.set(kKeyFollow, 1.0f);
    p.set(kResonance, 0.0f);
    p.set(kSub, 0.0f);
    p.on(1, hz, 0.6f);
    const Stereo dull = p.play(1.5f);
    const double rise = db(sings / tone_level(dull.left, hz * 3.0f, 48000, 24000));
    const double bass = db(tone_level(out.left, hz, 48000, 24000) / tone_level(dull.left, hz, 48000, 24000));
    EXPECT(rise > 15.0, label("the filter sings on key %d: %.1f dB over none", note, rise));
    EXPECT(bass > -4.0, label("and keeps the bass on key %d: %.1f dB", note, bass));
  }
  // What folds back from a high saw through an open filter.
  Player p = plain();
  p.set(kCutoff, 14000.0f);
  p.set(kSub, 0.0f);
  const double hz = 1046.5;
  p.on(1, static_cast<float>(hz), 0.7f);
  const Stereo out = p.play(1.2f);
  double worst = 0.0;
  for (double at = 0.5 * hz; at < 16000.0; at += hz) {
    for (double beside : {-0.23, 0.0, 0.19}) {
      worst = std::max(worst, tone_level(out.left, at + beside * hz, 48000, 24000));
    }
  }
  const double folded = db(worst / tone_level(out.left, hz, 48000, 24000));
  EXPECT(folded < -60.0, label("between the partials of a C6 nothing is over %.1f dB", folded));
}

void check_unison() {
  // Six oscillators: with Drift at none a few cents apart, and wider with it.
  double spans[2];
  for (int i = 0; i < 2; ++i) {
    Player p = plain();
    p.set(kPlay, 1.0f);
    p.set(kDrift, i == 0 ? 0.0f : 1.0f);
    p.on(1, 440.0f, 0.7f);
    const Stereo out = p.play(11.0f);
    // The second moment of the energy round the eighth partial, in cents.
    double sum = 0.0, square = 0.0;
    for (double c = -60.0; c <= 60.0; c += 1.0) {
      const double level = tone_level(out.left, 440.0 * std::exp2(c / 1200.0), 48000, 48000);
      sum += level * level;
      square += c * c * level * level;
    }
    spans[i] = std::sqrt(square / sum);
  }
  EXPECT(spans[0] > 1.0 && spans[0] < 4.5, label("unison without drift is %.1f cents wide", spans[0]));
  EXPECT(spans[1] > 2.5 * spans[0], label("and %.1f with all of it", spans[1]));
  Player one = plain(), six = plain();
  six.set(kPlay, 1.0f);
  one.on(1, 220.0f, 0.7f);
  six.on(1, 220.0f, 0.7f);
  const double louder = db(rms(six.play(4.0f).left, 24000) / rms(one.play(4.0f).left, 24000));
  EXPECT(louder > -1.0 && louder < 5.0, label("six on one key are %.1f dB louder than one", louder));
}

// The time of every note of the arpeggio to the sample's neighbourhood, and
// its pitch.
void check_arpeggio() {
  const float keys[3] = {220.0f, 277.18f, 329.63f};
  const int up[6] = {0, 1, 2, 3, 4, 5};
  const int down[6] = {5, 4, 3, 2, 1, 0};
  const int both[10] = {0, 1, 2, 3, 4, 5, 4, 3, 2, 1};
  for (int play = 2; play <= 4; ++play) {
    Player p = plain();
    p.set(kPlay, static_cast<float>(play));
    p.set(kTempo, 75.0f);  // five notes a second
    p.set(kRelease, 0.01f);
    for (int k : {2, 0, 1}) p.on(k + 1, keys[k], 0.7f);
    const Stereo out = p.play(4.0f);
    int wrong = 0;
    double late = 0.0;
    for (int s = 0; s < 20; ++s) {
      const int place = play == 2 ? up[s % 6] : play == 3 ? down[s % 6] : both[s % 10];
      const double hz = keys[place % 3] * (place >= 3 ? 2.0 : 1.0);
      const size_t from = static_cast<size_t>(s) * 9600;
      double best = 0.0;
      int which = -1;
      for (int q = 0; q < 6; ++q) {
        const double level = tone_level(out.left, keys[q % 3] * (q >= 3 ? 2.0 : 1.0), 48000, from + 200, from + 5000);
        if (level > best) {
          best = level;
          which = q;
        }
      }
      if (which != place || !(tone_level(out.left, hz, 48000, from + 200, from + 5000) > 0.01)) ++wrong;
      if (s > 0) {
        // Silence before it, sound right after: where it begins.
        size_t at = from - 1500;
        while (at < from + 2000 && std::fabs(out.left[at]) < 1.0e-3f) ++at;
        late = std::max(late, std::fabs(static_cast<double>(at) - static_cast<double>(from)));
      }
    }
    EXPECT(wrong == 0, label("way of playing %d: %d notes out of 20 are not the ones it should play", play, wrong));
    EXPECT(late < 150.0, label("way of playing %d begins its notes within %.0f samples of their time", play, late));
  }
  // Left running goes on when the keys are let go, until new ones are pressed
  // or another way is chosen, and does not go round in a circle.
  Player p = plain();
  p.set(kPlay, 5.0f);
  p.set(kRelease, 0.05f);
  for (int k = 0; k < 3; ++k) p.on(k + 1, keys[k], 0.7f);
  p.play(1.0f);
  for (int k = 0; k < 3; ++k) p.off(k + 1);
  const Stereo alone = p.play(20.0f);
  EXPECT(rms(alone.left, 18 * 48000) > 0.3 * rms(alone.left, 0, 48000), "it plays on when it is left");
  p.set(kPlay, 2.0f);
  p.play(1.5f);
  EXPECT(peak(p.play(0.5f).left) == 0.0, "and is silent once another way is chosen");
}

void check_effects() {
  // At none, and with Effect Amount at none, the voices as they are.
  auto chord = [](int effect, float amount) {
    Player p = plain();
    p.set(kEffect, static_cast<float>(effect));
    p.set(kEffectAmount, amount);
    p.on(1, 220.0f, 0.7f);
    p.on(2, 329.63f, 0.7f);
    return p.play(6.0f);
  };
  const Stereo dry = chord(0, 1.0f);
  EXPECT(dry.left == dry.right, "with no effect the two sides are one");
  const Stereo none = chord(3, 0.0f);
  EXPECT(rms(difference(none.left, dry.left)) < 1.0e-6, "at no amount an effect leaves the sound alone");

  const Stereo chorus = chord(1, 0.8f), phase = chord(2, 0.8f), ensemble = chord(3, 0.8f);
  const double dry_level = rms(dry.left, 48000);
  // Chorus: one side turned over, so the sum of both is the dry sound alone.
  const std::vector<float> folded = sum(chorus);
  const double scale = rms(folded, 48000) / dry_level;
  std::vector<float> rest = folded;
  for (size_t i = 0; i < rest.size(); ++i) rest[i] -= static_cast<float>(scale) * dry.left[i];
  EXPECT(rms(rest, 48000) < 0.02 * rms(folded, 48000), "added up, the chorus is gone and the voices stay");
  EXPECT(correlation(chorus.left, chorus.right, 48000) < 0.6,
         label("chorus is wide: %.2f", correlation(chorus.left, chorus.right, 48000)));
  // Phase: nearly in the middle, and there when the sides are added up.
  EXPECT(correlation(phase.left, phase.right, 48000) > 0.75,
         label("phase is near the middle: %.2f", correlation(phase.left, phase.right, 48000)));
  EXPECT(sweep_db(sum(phase), 1318.5) > 8.0, label("phase sweeps a partial by %.1f dB in mono", sweep_db(sum(phase), 1318.5)));
  // Ensemble: wide, as loud in mono, still in level at the quick rate.
  EXPECT(correlation(ensemble.left, ensemble.right, 48000) < 0.55,
         label("ensemble is wide: %.2f", correlation(ensemble.left, ensemble.right, 48000)));
  for (const Stereo* wet : {&chorus, &phase, &ensemble}) {
    const double level = db(std::sqrt((std::pow(rms(wet->left, 48000), 2) + std::pow(rms(wet->right, 48000), 2)) / 2.0) / dry_level);
    EXPECT(std::fabs(level) < 2.5, label("an effect keeps the level: %.1f dB", level));
  }
  const double mono = db(rms(sum(ensemble), 48000) / rms(ensemble.left, 48000));
  EXPECT(mono > -4.0, label("ensemble in mono: %.1f dB", mono));
  const double flutter = trembling(ensemble.left, 220.0, 6.1);
  EXPECT(flutter < 0.06, label("and does not flutter: %.3f of its level at the quick rate", flutter));
  // Its two rates are there as sidebands of a high partial, on both sides.
  const Stereo wet = [] {
    Player p = plain();
    p.set(kEffect, 3.0f);
    p.set(kEffectAmount, 1.0f);
    p.set(kCutoff, 6000.0f);
    p.on(1, 440.0f, 0.7f);
    return p.play(12.0f);
  }();
  const double carrier = tone_level(wet.left, 1760.0, 48000, 48000);
  double beside[2] = {0.0, 0.0};
  for (int k = -4; k <= 4; ++k) {
    for (int quick : {0, 1}) {
      if (quick == 0 && k == 0) continue;
      const double level = tone_level(wet.left, 1760.0 + 0.59 * k + 6.1 * quick, 48000, 48000);
      beside[quick] += level * level;
    }
  }
  EXPECT(beside[0] > carrier * carrier, label("the slow rate spreads a partial: %.1f dB", 10.0 * std::log10(beside[0] / (carrier * carrier))));
  EXPECT(beside[1] > 0.03 * beside[0] && beside[1] < beside[0], label("the quick one a little: %.1f dB under it", 10.0 * std::log10(beside[1] / beside[0])));
}

}  // namespace

int main() {
  Conformance spec{"ensemble-poly", kNumParams, kParamMin, kParamMax, kParamDefault};
  spec.tail_seconds = 6.0f;
  spec.max_peak = 1.01f;
  check_instrument(device, spec);
  check_levels();
  check_tuning();
  check_sub();
  check_filter();
  check_unison();
  check_arpeggio();
  check_effects();
  check_contour();
  check_line();
  check_clicks();
  check_keys();
  check_same_everywhere();
  check_smooth();
  check_fingers();
  device.init(48000.0f);
  for (int i = 0; i < 8; ++i) device.note_on(i + 1, 110.0f * std::exp2(static_cast<float>(i) / 4.0f), 0.7f);
  report_cost("ensemble-poly, eight keys", 5.0f, 48000.0f, [] { render(device, 5.0f, 48000.0f); });
  return finish("ensemble-poly");
}
