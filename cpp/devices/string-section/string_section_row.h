#pragma once

#include "string_section_stage.h"

namespace livemix {
namespace string_section {

// Four players who sit together: their strings, their wood and their ears.
class Row {
 public:
  static constexpr int kStretch = 128;

  void init(int group, int number, float rate) {
    group_ = group;
    rate_ = rate;
    strings_.set_rate(rate);
    Rng rng;
    rng.seed(0x51E7u + 977u * static_cast<uint32_t>(group * kRowsOfGroup + number));
    const Kind& kind = kKinds[group];
    for (int p = 0; p < 4; ++p) {
      players[p] = Player();
      players[p].sit(group, number * 4 + p, rng.next_u32() | 1u, rate);
      // Four offsets that lie round the note.
      carve(kind, p, rng);
    }
    float cents[4], middle = 0.0f, wide = 0.0f;
    for (int p = 0; p < 4; ++p) middle += 0.25f * (cents[p] = rng.gaussian() + (p & 1 ? 0.8f : -0.8f));
    for (int p = 0; p < 4; ++p) wide += 0.25f * (cents[p] - middle) * (cents[p] - middle);
    for (int p = 0; p < 4; ++p) players[p].tune(6.0f * (cents[p] - middle) / std::sqrt(max(wide, 0.05f)));
    strings_.hair.seed(0xB0Au + 31u * static_cast<uint32_t>(group * kRowsOfGroup + number));
    round_a_ = four(std::exp(-kTwoPi * kRound[group] / rate));
    muted_ = -1.0f;
    awake_ = false;
    clean_ = false;
    clear();
    set_mute(0.0f);
    chance_.seed(0x5A1u + 13u * static_cast<uint32_t>(group * kRowsOfGroup + number));
    turn_at_ = 0;
    wood_.leads(-1);
    for (int k = 0; k < kWoodRows; ++k) {
      pushed_[k] = swayed_[k] = four(0.0f);
      wood_.shade(k, dressed_[k]);
    }
  }

  Player players[4];

  bool awake() const { return awake_; }
  float level() const { return seen_; }
  // Puts to nothing what is under hearing already; a piece of work, so the section
  // asks for it one row at a time.
  bool needs_clearing() const { return !awake_ && !clean_; }
  void clear() {
    strings_.silence();
    wood_.silence();
    round_ = was_ = hair_ = hoarse_ = four(0.0f);
    gain_ = sharp_ = rasp_ = gain_to_ = sharp_to_ = rasp_to_ = four(0.0f);
    re_ = im_ = last_re_ = last_im_ = four(0.0f);
    phase_re_ = four(1.0f);
    phase_im_ = four(0.0f);
    for (int p = 0; p < 4; ++p) {
      listened_[p] = 0.0f;
      heard_[p] = 0;
    }
    seen_ = peak_ = 0.0f;
    clean_ = true;
  }

  // Nobody holds an instrument still. As it turns with the arm each of its resonances
  // comes to the ear a little stronger or weaker, one by one and slowly, and so the
  // partials of a held note move against each other.
  void sways(float hand, float per) {
    turn_at_ = (turn_at_ + 1) & 3;
    wood_.leads(turn_at_);
    for (int k = 4 * turn_at_; k < 4 * turn_at_ + 4; ++k) {
      pushed_[k] += four(0.05f) * (four(9.5f) * chance_.next() - pushed_[k]);
      swayed_[k] += four(0.06f) * (pushed_[k] - swayed_[k]);
      const Four gain = most(least(four(1.0f) + swayed_[k] * four(0.42f * hand), four(1.9f)), four(0.3f));
      wood_.lead(k, dressed_[k] * gain, per);
    }
  }

  // One step of the control clock, `n` samples before the next.
  void control(const Asked& ask, const Key* keys, int n, float dt) {
    bool busy = false;
    for (Player& player : players) {
      const int held = player.key_after(dt);
      const Key* key = held >= 0 ? &keys[held] : nullptr;
      player.step(ask, key ? &key->felt : nullptr, key ? key->gain : 0.7f, dt);
      busy = busy || player.sounds() || player.rings();
      const int p = static_cast<int>(&player - players), drawn = player.rests() ? 0 : (player.is_short() ? 2 : 1);
      if (player.sounds() && drawn != drawn_[p]) takes_wood(p, drawn);
      if (player.asks_wood()) tell(p);
    }
    seen_ = peak_;
    if (!awake_) {
      if (!busy) return;
      if (!clean_) clear();
      awake_ = true;
    } else if (!busy && peak_ < 3.0e-7f) {
      awake_ = false;
      return;
    }
    const bool still = clean_;
    clean_ = false;
    peak_ = 0.0f;
    if (!still) listen(dt);
    for (int p = 0; p < 4; ++p) players[p].lay(ask, strings_, p, n, &gain_to_, &sharp_to_, &rasp_to_, still);
    const float per = 1.0f / static_cast<float>(n);
    for (int p = 0; p < 4; ++p) {
      const float w = static_cast<float>(kEar) * kTwoPi * min(players[p].hz, 0.11f * rate_) / rate_;
      turn_re_[p] = std::cos(w);
      turn_im_[p] = -std::sin(w);
      round_a_[p] = std::exp(-kTwoPi * players[p].round_hz(ask.harmonics) / rate_);
      // Drawn hair is hoarse rather than sharp; a pluck or a landing bow is left as it is.
      const float hoarse = players[p].rests() ? 1.0f : 1.0f - std::exp(-kTwoPi * 1100.0f / rate_);
      hoarse_[p] += (hoarse - hoarse_[p]) * (still ? 1.0f : 0.35f);
      fade_[p] = std::exp(-static_cast<float>(kEar) * players[p].hz / (3.0f * rate_));
    }
    sways(2.0f * ask.hand, per);
    gain_step_ = (gain_to_ - gain_) * per;
    sharp_step_ = (sharp_to_ - sharp_) * per;
    rasp_step_ = (rasp_to_ - rasp_) * per;
  }

  // `n` samples; `at` says how far into the stretch they begin.
  const Four* run(int n, int at) {
    bool falls = false;
    for (int p = 0; p < 4; ++p) falls = falls || strings_.fade[p] > 0.0f;
    if (falls) {
      strings_.run<true>(n, wave_, hiss_);
    } else {
      strings_.run<false>(n, wave_, hiss_);
    }
    for (int i = (kEar - at % kEar) % kEar; i < n; i += kEar) {
      const Four r = phase_re_ * turn_re_ - phase_im_ * turn_im_;
      phase_im_ = phase_re_ * turn_im_ + phase_im_ * turn_re_;
      phase_re_ = r;
      re_ = wave_[i] * phase_re_ + re_ * fade_;
      im_ = wave_[i] * phase_im_ + im_ * fade_;
    }
    Four round = round_, gain = gain_, sharp = sharp_, rasp = rasp_, was = was_, hair = hair_;
    const Four air = four(kKinds[group_].air);
    for (int i = 0; i < n; ++i) {
      hair += (hiss_[i] - hair) * hoarse_;
      const Four x = wave_[i] + rasp * hair;
      round = x + (round - x) * round_a_;
      const Four y = gain * (x + sharp * (x - round));
      wave_[i] = y;
      gain += gain_step_;
      sharp += sharp_step_;
      rasp += rasp_step_;
      sound_[i] = air * (y - was);
      was = y;
    }
    round_ = round;
    hair_ = hair;
    was_ = was;
    gain_ = gain;
    sharp_ = sharp;
    rasp_ = rasp;
    wood_.run(n, wave_, sound_);
    Four top = four(0.0f);
    for (int i = 0; i < n; ++i) top = most(top, size_of(sound_[i]));
    for (int p = 0; p < 4; ++p) peak_ = max(peak_, top[p]);
    return sound_;
  }

  // A small weight on the bridge: it takes the brilliance and leaves the bottom.
  void set_mute(float amount) {
    if (amount == muted_) return;
    muted_ = amount;
    for (int k = 0; k < kWoodRows; ++k) {
      for (int p = 0; p < 4; ++p) dressed_[k][p] = woods_[drawn_[p]].plain[k][p] * (1.0f + (woods_[drawn_[p]].veiled[k][p] - 1.0f) * amount);
    }
  }

 private:
  struct Wood {
    float plain[kWoodRows][4], veiled[kWoodRows][4];   // how strongly each resonance is heard, and with a weight on the bridge
    float stands[kWoodRows][4], narrow[kWoodRows][4];  // its hertz and sharpness
    void stand(int k, int p, float hz, float q, float db, float sign, float rate) {
      const bool there = hz < 0.42f * rate;
      plain[k][p] = there ? sign * db_to_gain(db) : 0.0f;
      const float up = std::log2(max(hz, 200.0f) / 700.0f);
      veiled[k][p] = db_to_gain(up < 0.0f ? 2.0f : max(2.0f - 16.0f * up, -30.0f));
      stands[k][p] = there ? hz : 1000.0f;
      narrow[k][p] = q;
    }
  };

  static constexpr int kEar = 4;  // the ear takes one sample of so many: it only wants the pitch

  // The power player `p` gets out of one of the woods for a tone of so many hertz.
  float rings_out(const Wood& w, int p, float hz) const {
    float re = 0.0f, im = 0.0f;
    for (int k = 0; k < kWoodRows; ++k) {
      const float x = hz / w.stands[k][p], a = 1.0f - x * x, b = x / w.narrow[k][p];
      const float g = w.plain[k][p] * b / (a * a + b * b);
      re += g * b;
      im += g * a;
    }
    return re * re + im * im;
  }
  // What the plain wood makes of a note, in dB.
  float answers(int p, float hz) const {
    float power = 0.0f;
    for (int n = 1; n <= 6; ++n) power += rings_out(woods_[0], p, hz * static_cast<float>(n)) / static_cast<float>(n * n);
    return 10.0f * std::log10(power + 1.0e-9f);
  }
  // Tells a player at a new note how it will sound, partial by partial, plain and as it is drawn.
  void tell(int p) {
    const float hz = players[p].means();
    float plain[Player::kHeard], drawn[Player::kHeard];
    for (int n = 0; n < Player::kHeard; ++n) {
      const float at = hz * static_cast<float>(n + 1), by = hears(at) / static_cast<float>((n + 1) * (n + 1));
      plain[n] = by * rings_out(woods_[0], p, at);
      drawn[n] = by * rings_out(woods_[drawn_[p] == 2 ? 2 : 1], p, at);
    }
    players[p].hears_wood(answers(p, hz) - usual_[p], plain, drawn);
  }
  // The power an ear gives a tone of so many hertz, against one of 1 kHz: half way
  // between what a soft tone and a loud one is given.
  static float hears(float hz) {
    const float f = hz * hz, g = 1.4884e8f * f * f / ((f + 424.36f) * std::sqrt((f + 11599.29f) * (f + 544496.41f)) * (f + 1.4884e8f));
    return 1.259f * g;
  }

  // The wood of one instrument: no two of a group are cut from one tree. It is carved
  // once for a string left to ring and once for a drawn one, from the same draws. For
  // short bows the plain one is leaner under 1 kHz and has a hill of its own.
  void carve(const Kind& kind, int p, Rng& rng) {
    const Drawn& bow = kDrawn[group_];
    Rng plan;
    plan.seed(0x913u + 101u * static_cast<uint32_t>(group_));
    const int crowd = kWoodRows - 4;
    for (int k = 0; k < kWoodRows; ++k) {
      if (k < 4) {
        const float hz = kind.wood[k] * (1.0f + 0.05f * rng.bipolar()), q = 7.0f + 3.0f * rng.uniform(), own = 2.0f * rng.bipolar();
        const float sign = k & 1 ? -1.0f : 1.0f;
        woods_[0].stand(k, p, hz, q, kind.wood_db[k] + own, sign, rate_);
        woods_[1].stand(k, p, hz, q, bow.wood_db[k] + own, sign, rate_);
        continue;
      }
      const float aside = rng.bipolar(), sharp = rng.uniform(), stands = rng.bipolar(), sign = rng.uniform() < 0.5f ? 1.0f : -1.0f;
      const float last = k == kWoodRows - 1 ? 0.3f : 1.0f, place = static_cast<float>(k - 4);
      const auto among = [&](const float* at, float beside) { return at[0] * std::pow(at[4] / at[0], (place + beside * last) / static_cast<float>(crowd - 1)); };
      const float hz = among(kind.at, 0.7f * aside);
      woods_[0].stand(k, p, hz, 6.0f + 4.0f * sharp, outline(kind.at, kind.db, hz) + 3.0f * stands, sign, rate_);
      if (bow.alike) {
        // Built to one plan and heard from one place in the room, a group lifts and drops
        // about the same tones, each a little beside the others.
        const float drawn = among(bow.at, 0.7f * plan.bipolar() + 0.2f * aside);
        const float db = outline(bow.at, bow.db, drawn) + bow.uneven * (0.55f * plan.bipolar() + 0.5f * stands);
        woods_[1].stand(k, p, drawn, bow.narrow * (0.7f + 0.6f * sharp), db, plan.uniform() < 0.5f ? 1.0f : -1.0f, rate_);
      } else {
        const float drawn = among(bow.at, 0.7f * aside);
        woods_[1].stand(k, p, drawn, 6.0f + 4.0f * sharp, outline(bow.at, bow.db, drawn) + 3.0f * stands, sign, rate_);
      }
    }
    for (int k = 0; k < kWoodRows; ++k) {
      const float hz = woods_[0].stands[k][p];
      woods_[2].plain[k][p] = woods_[0].plain[k][p] * db_to_gain(outline(kLeanAt, kLean, hz));
      woods_[2].veiled[k][p] = woods_[0].veiled[k][p];
      woods_[2].stands[k][p] = hz;
      woods_[2].narrow[k][p] = woods_[0].narrow[k][p];
    }
    float sum = 0.0f;
    constexpr int kNotes = 12;
    for (int i = 0; i < kNotes; ++i) sum += answers(p, midi_to_hz(lerp(kind.easy_low - 4.0f, kind.easy_high, static_cast<float>(i) / (kNotes - 1))));
    usual_[p] = sum / kNotes;
    takes_wood(p, 0);
  }
  static float outline(const float* at, const float* db, float hz) {
    if (hz <= at[0]) return db[0];
    for (int i = 1; i < 5; ++i) {
      if (hz < at[i]) return db[i - 1] + (db[i] - db[i - 1]) * std::log(hz / at[i - 1]) / std::log(at[i] / at[i - 1]);
    }
    return db[4];
  }
  // Player `p` begins a stroke of the other kind.
  void takes_wood(int p, int drawn) {
    drawn_[p] = drawn;
    const Wood& w = woods_[drawn];
    for (int k = 0; k < kWoodRows; ++k) {
      wood_.set(k, p, w.stands[k][p], w.narrow[k][p], rate_);
      dressed_[k][p] = w.plain[k][p] * (1.0f + (w.veiled[k][p] - 1.0f) * max(muted_, 0.0f));
      wood_.shade_one(k, p, dressed_[k][p]);
    }
  }

  // Each hears their own string against the pitch they mean, after whole periods.
  void listen(float dt) {
    for (int p = 0; p < 4; ++p) {
      listened_[p] += dt;
      const float hz = players[p].hz;
      const float periods = clamp(std::ceil(0.02f * hz), 2.0f, 6.0f);
      if (listened_[p] + 0.5f * dt < periods / hz) continue;
      const float seconds = listened_[p];
      listened_[p] = 0.0f;
      const float cross = last_re_[p] * im_[p] - last_im_[p] * re_[p], dot = last_re_[p] * re_[p] + last_im_[p] * im_[p];
      const float size = re_[p] * re_[p] + im_[p] * im_[p], before = last_re_[p] * last_re_[p] + last_im_[p] * last_im_[p];
      last_re_[p] = re_[p];
      last_im_[p] = im_[p];
      const float grown = 1.5f - 0.5f * (phase_re_[p] * phase_re_[p] + phase_im_[p] * phase_im_[p]);
      phase_re_[p] *= grown;
      phase_im_[p] *= grown;
      if (!players[p].bowed()) {
        heard_[p] = 0;
        continue;
      }
      if (++heard_[p] < 3 || size < 1.0e-12f || before < 0.2f * size || size < 0.2f * before) continue;
      players[p].mend(1731.2f * std::atan2(cross, dot) / (kTwoPi * seconds * hz), seconds);
    }
  }

  Strings strings_;
  Woods<kWoodRows> wood_;
  Wood woods_[3] = {};
  float usual_[4] = {};
  int drawn_[4] = {};
  Four dressed_[kWoodRows] = {}, pushed_[kWoodRows] = {}, swayed_[kWoodRows] = {};
  Chance chance_;
  int turn_at_ = 0;
  Four wave_[kStretch] = {}, hiss_[kStretch] = {}, sound_[kStretch] = {};
  Four round_ = {}, was_ = {}, hair_ = {}, hoarse_ = {}, round_a_ = {}, gain_ = {}, gain_to_ = {}, gain_step_ = {}, sharp_ = {}, sharp_to_ = {}, sharp_step_ = {}, rasp_ = {}, rasp_to_ = {}, rasp_step_ = {};
  Four re_ = {}, im_ = {}, last_re_ = {}, last_im_ = {}, phase_re_ = {1, 1, 1, 1}, phase_im_ = {}, turn_re_ = {}, turn_im_ = {}, fade_ = {};
  float listened_[4] = {};
  int heard_[4] = {};
  int group_ = 0;
  float rate_ = 48000.0f, peak_ = 0.0f, seen_ = 0.0f, muted_ = -1.0f;
  bool awake_ = false, clean_ = false;
};

}  // namespace string_section
}  // namespace livemix
