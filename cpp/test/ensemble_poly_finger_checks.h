#pragma once

// For ensemble_poly_test.cpp: the same sound at every block size and rate,
// how clean a chord stays, and what a finger does to the note it lies on.

namespace {

void check_same_everywhere() {
  // Notes, a silence long enough to sleep in, and notes again. Events stand
  // where every block size has a boundary.
  auto piece = [](int block) {
    Player p;
    Stereo out;
    for (int play : {0, 5}) {
      p.set(kPlay, static_cast<float>(play));
      p.set(kRelease, 0.15f);
      p.on(1, 220.0f, 0.7f);
      p.on(2, 330.0f, 0.6f);
      out = concat(out, render(device, 2048.0f * 12.0f / 48000.0f, 48000.0f, block));
      p.off(1);
      p.off(2);
      p.set(kPlay, 0.0f);
      out = concat(out, render(device, 2048.0f * 40.0f / 48000.0f, 48000.0f, block));
    }
    return out;
  };
  const Stereo usual = piece(128);
  for (int block : {1, 2048}) {
    const Stereo other = piece(block);
    EXPECT(other.left == usual.left && other.right == usual.right, label("blocks of %.0f give the same sound", static_cast<double>(block)));
  }
  double loud[3], bright[3], off[3];
  const float rates[3] = {44100.0f, 48000.0f, 96000.0f};
  for (int i = 0; i < 3; ++i) {
    Player p = plain(rates[i]);
    p.set(kCutoff, 3000.0f);
    p.on(1, 440.0f, 0.7f);
    const Stereo out = p.play(1.5f);
    const size_t from = static_cast<size_t>(0.5f * rates[i]);
    loud[i] = db(rms(out.left, from));
    bright[i] = db(tone_level(out.left, 4400.0, rates[i], from));
    off[i] = cents_off(out.left, 440.0, 0.4f, 1.4f, rates[i]);
  }
  for (int i : {0, 2}) {
    EXPECT(std::fabs(loud[i] - loud[1]) < 0.3 && std::fabs(bright[i] - bright[1]) < 1.0 && std::fabs(off[i]) < 0.5,
           label("at %.0f Hz: %.2f dB, tenth partial %.2f dB from 48 kHz", rates[i], loud[i] - loud[1], bright[i] - bright[1]));
  }
}

// What a chord of whole-number pitches has where none of its notes has a
// partial: dirt of the sum, in dB under the chord.
void check_smooth() {
  const int keys[4] = {200, 250, 300, 500};  // every partial a multiple of 50
  for (int i = 0; i < 2; ++i) {
    Player p = plain();
    p.set(kSub, 0.0f);
    for (int k = 0; k < 4; ++k) {
      // Seven hertz off for one of them: what the two bend together stands
      // between the partials of both.
      p.on(k + 1, static_cast<float>(keys[k] + (k == 1 ? 7 : 0)), i == 0 ? 0.7f : 1.0f);
    }
    const Stereo out = p.play(2.5f);
    double dirt = 0.0;
    int count = 0;
    for (int hz = 33; hz < 6000; hz += 50) {
      if (hz % 257 < 3 || hz % 257 > 254) continue;
      const double level = tone_level(out.left, hz, 48000, 24000, 24000 + 48000);
      dirt += level * level / 2.0;
      ++count;
    }
    const double under = db(std::sqrt(dirt * 24.0) / rms(out.left, 24000, 72000));
    EXPECT(under < -46.0, label("a chord of touch %.1f stays clean: %.1f dB of dirt in %.0f places", i == 0 ? 0.7 : 1.0, under, count));
  }
  // The bucket lines: a chord at -12 dBFS less the same chord a thousandth as
  // loud, in the same sweep.
  static livemix::ensemble_poly_detail::BucketEffects line;
  static float kept[2][48000];
  for (int kind = 1; kind < 4; ++kind) {
    for (int pass = 0; pass < 2; ++pass) {
      line.prepare(48000.0f, 16);
      line.set(kind, 1.0f);
      line.wake();
      for (int i = 0; i < 48000; ++i) {
        if (i % 16 == 0) line.control();
        double x = 0.0;
        for (double hz : {146.9, 220.7, 349.3, 523.9}) x += 0.177 * std::sin(2.0 * testkit::kPi * hz * i / 48000.0);
        float right;
        line.process(static_cast<float>(x) * (pass == 0 ? 0.001f : 1.0f), &kept[pass][i], &right);
      }
    }
    double whole = 0.0, bent = 0.0;
    for (int i = 4800; i < 48000; ++i) {
      const double rest = kept[1][i] - 1000.0 * kept[0][i];
      whole += kept[1][i] * static_cast<double>(kept[1][i]);
      bent += rest * rest;
    }
    EXPECT(bent < 1.0e-5 * whole, label("effect %.0f bends a chord by %.1f dB", static_cast<double>(kind), 10.0 * std::log10(bent / whole)));
  }
}

void check_fingers() {
  // None sent: not a bit is changed by fingers of keys that are not there.
  Player p;
  p.on(1, 220.0f, 0.7f);
  const Stereo alone = p.play(1.0f);
  p = Player();
  p.on(1, 220.0f, 0.7f);
  for (int axis = -1; axis < 5; ++axis) {
    device.note_finger(99, axis, 0.3f);
    device.note_finger(1, axis, std::nanf(""));
  }
  const Stereo untouched = p.play(1.0f);
  EXPECT(alone.left == untouched.left && alone.right == untouched.right, "a note with no finger sent sounds as it did, bit for bit");

  // Bend: an octave down and up again, and to both ends.
  p = plain();
  p.on(1, 440.0f, 0.7f);
  p.play(0.3f);
  for (float to : {-12.0f, 0.0f, 7.5f, 48.0f, -48.0f, 0.0f}) {
    for (int i = 1; i <= 40; ++i) {
      static float from = 0.0f;
      device.note_finger(1, 0, from + (to - from) * static_cast<float>(i) / 40.0f);
      p.play(0.005f);
      if (i == 40) from = to;
    }
    p.play(0.08f);
    const double hz = 440.0 * std::exp2(to / 12.0);
    const Stereo there = p.play(1.0f);
    EXPECT(finite(there.left), "a bend stays finite");
    // Past the top of what the instrument plays it holds there.
    if (to < 48.0f) EXPECT(std::fabs(cents_off(there.left, hz, 0.05f, 0.95f)) < 1.0, label("bent by %.1f it is %.2f cents out", to, cents_off(there.left, hz, 0.05f, 0.95f)));
  }

  // Press: level and tone go up together; slide: the filter, about its knob.
  double loud[3], bright[3], front[3];
  for (int i = 0; i < 3; ++i) {
    p = plain();
    p.on(1, 220.0f, 0.6f);
    device.note_finger(1, 1, 0.1f + 0.4f * static_cast<float>(i));
    p.play(0.5f);
    const Stereo pressed = p.play(0.5f);
    loud[i] = db(rms(pressed.left));
    bright[i] = db(tone_level(pressed.left, 2200.0, 48000) / tone_level(pressed.left, 220.0, 48000));
    p = plain();
    p.on(1, 220.0f, 0.6f);
    device.note_finger(1, 2, 0.5f * static_cast<float>(i));
    p.play(0.5f);
    const Stereo slid = p.play(0.5f);
    front[i] = db(tone_level(slid.left, 2200.0, 48000) / tone_level(slid.left, 220.0, 48000));
  }
  EXPECT(loud[2] - loud[0] > 6.0 && loud[1] > loud[0] && bright[2] - bright[0] > 6.0 && bright[1] > bright[0],
         label("press: %.1f dB louder, tenth partial %.1f dB up", loud[2] - loud[0], bright[2] - bright[0]));
  EXPECT(front[1] - front[0] > 8.0 && front[2] - front[1] > 4.0, label("slide: %.1f dB to the middle, %.1f to the back", front[1] - front[0], front[2] - front[1]));

  // One note of a chord moves and the others stay; a note bends as it rings.
  p = plain();
  p.set(kRelease, 4.0f);
  p.set(kSub, 0.0f);
  p.on(1, 220.0f, 0.7f);
  p.on(2, 330.0f, 0.7f);
  p.play(0.2f);
  p.off(2);
  device.note_finger(2, 0, 2.0f);
  p.play(0.1f);
  const Stereo both = p.play(0.6f);
  EXPECT(std::fabs(cents_off(both.left, 220.0, 0.0f, 0.6f)) < 1.0, "the other note stays");
  EXPECT(tone_level(both.left, 330.0 * std::exp2(1.0 / 6.0), 48000) > 10.0 * tone_level(both.left, 330.0, 48000), "a note bends while it rings on");

  // Two hundred steps a second on a dark note have no edge.
  p = dark();
  p.on(1, 110.0f, 0.7f);
  p.play(1.0f);
  const Stereo steady = p.play(1.0f);
  const double quiet = edge(steady.left, 0, steady.size());
  double worst = 0.0;
  for (int i = 0; i < 200; ++i) {
    const float turn = std::sin(static_cast<float>(i) * 0.1f);
    device.note_finger(1, 0, 2.0f * turn);
    device.note_finger(1, 1, 0.7f + 0.2f * turn);
    device.note_finger(1, 2, 0.45f + 0.05f * turn);
    const Stereo out = p.play(0.005f);
    worst = std::max(worst, edge(out.left, 0, out.size()));
  }
  EXPECT(worst < std::max(4.0 * quiet, kNoEdge), label("a moving finger makes no edge: %.1f dBFS, %.1f over a still one", db(worst), db(worst / quiet)));

  // A thousand values of any kind.
  p = Player();
  for (int i = 0; i < 1000; ++i) {
    if (i % 90 == 0) p.on(i % 7, 110.0f * static_cast<float>(1 + i % 5), 0.8f);
    if (i % 130 == 60) p.off(i % 7);
    device.note_finger(i % 7, i % 3, white() * (i % 11 == 0 ? 1.0e20f : 50.0f));
    const Stereo out = p.play(0.004f);
    if (!finite(out.left) || peak(out.left) > 1.01) {
      EXPECT(false, "a thousand random fingers stay in bounds");
      break;
    }
  }
}

}  // namespace
