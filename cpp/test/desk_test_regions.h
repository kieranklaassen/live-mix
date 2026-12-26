// The balance of a whole desk (kit/regions.h): four regions of the middle and
// of the sides, the hands that move them, and the law of a desk on top.
// Included by desk_test.cpp.

// A sound that is in all four regions, and other on either side.
Stereo broad(float seconds) {
  Stereo x{sine(60.0f, seconds, 48000.0f, 0.2f), sine(90.0f, seconds, 48000.0f, 0.2f)};
  const std::vector<float> hiss = noise(seconds, 48000.0f, 0.1f), other = noise(seconds, 48000.0f, 0.1f);
  for (size_t i = 0; i < x.left.size(); ++i) x.left[i] += hiss[i], x.right[i] += other[i];
  return x;
}

// The four gains held still, over a sound.
Stereo turned(const Stereo& x, const float (&common)[4], const float (&apart)[4], float share) {
  kit::Regions regions;
  regions.init(48000.0f, 130.0f, 550.0f, 4200.0f);
  regions.aim(common, apart);
  regions.reset();
  Stereo y = x;
  for (size_t i = 0; i < y.left.size(); ++i) {
    if (regions.process(&y.left[i], &y.right[i], share)) regions.aim(common, apart);
  }
  return y;
}

void test_regions() {
  const Stereo x = broad(0.5f);
  const float none[4] = {}, some[4] = {3.0f, -2.0f, 1.0f, -4.0f}, all[4] = {-3.0f, -3.0f, -3.0f, -3.0f};
  Stereo y = turned(x, none, none, 1.0f);
  EXPECT(y.left == x.left && y.right == x.right, "four regions with no gain are a wire, bit for bit");
  y = turned(x, some, all, 0.0f);
  EXPECT(y.left == x.left && y.right == x.right, "and so they are with no share of them");
  y = turned(x, all, all, 1.0f);
  double off = 0.0;
  for (size_t i = 0; i < y.left.size(); ++i) off = std::max(off, std::fabs(static_cast<double>(y.left[i]) - x.left[i] * std::pow(10.0, -0.15)));
  EXPECT(off < 1.0e-5, "the regions add up to the sound: one gain for all is that gain");

  // Each region is at its gain in its own middle; the slopes are 6 dB an octave.
  const float hz[4] = {15.0f, 270.0f, 1500.0f, 20000.0f};
  for (int i = 0; i < 4; ++i) {
    float one[4] = {};
    one[i] = -12.0f;
    const std::vector<float> tone = sine(hz[i], 1.0f, 48000.0f, 0.2f);
    const std::vector<float> same = turned({tone, tone}, one, none, 1.0f).left;
    std::vector<float> against(tone.size());
    for (size_t n = 0; n < tone.size(); ++n) against[n] = -tone[n];
    const double common = db(tone_level(same, hz[i], 48000.0, 24000) / 0.2);
    const Stereo apart = turned({tone, against}, one, none, 1.0f);
    EXPECT(common < (i == 0 || i == 3 ? -9.0 : -4.5), "a region goes down where it lies");
    EXPECT(apart.left == tone && apart.right == against, "and leaves alone what tells the sides apart");
    EXPECT(turned({tone, tone}, none, one, 1.0f).left == tone, "as the other gain leaves what they have in common");
  }

  // Gains that jump at every look go over in straight lines: no click.
  kit::Regions moving;
  moving.init(48000.0f, 130.0f, 550.0f, 4200.0f);
  std::vector<float> l = sine(80.0f, 0.5f, 48000.0f, 0.5f), r = l;
  int looks = 0;
  for (size_t i = 0; i < l.size(); ++i) {
    if (!moving.process(&l[i], &r[i], 1.0f)) continue;
    ++looks;
    if (looks % 100 == 0) moving.aim(looks % 200 ? some : all, none);
  }
  EXPECT(looks == static_cast<int>(l.size() - 1) / kit::Regions::kEvery, "it looks once in so many samples, from the first that is one");
  double worst = 0.0;
  for (size_t i = 100; i < l.size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(l[i]) - l[i - 1]));
  // The wave at its steepest and loudest, and 6 dB of it in one line of kEvery samples.
  const double wave = 1.4125 * 0.5 * 6.2832 * 80.0 / 48000.0, line = 0.5 * (1.4125 - 0.7079) / kit::Regions::kEvery;
  EXPECT(worst < 1.05 * (wave + line), "a gain that is aimed elsewhere makes no step");
  EXPECT(l == r, "what is the same on both sides stays so");
}

void test_what_a_hand_takes() {
  constexpr float kLooks = 1500.0f;
  kit::Highest highest;
  highest.init(kLooks);
  float least = 1.0f, most = 0.0f;
  for (int i = 0; i < 1500; ++i) {
    // The peaks of a wave of 30 Hz, a look at a time.
    const float now = highest.take(std::fabs(std::sin(6.2832f * 30.0f * i / kLooks)));
    if (i > 60) least = std::min(least, now), most = std::max(most, now);
  }
  EXPECT(least > 0.98f && most <= 1.0f, "the highest of a moment ago stands still under a low note");
  for (int i = 0; i < 40; ++i) most = highest.take(0.0f);
  EXPECT(most == 0.0f, "and is gone 25 ms after it");

  kit::Hand hand;
  hand.set_times(0.01f, 0.2f, kLooks);
  for (int i = 0; i < 15; ++i) hand.take(10.0f);
  EXPECT_NEAR(hand.value, 6.32, 0.2, "a hand goes up in its one time");
  for (int i = 0; i < 1500; ++i) hand.take(10.0f);
  EXPECT(hand.value == 10.0f, "and gets there");
  for (int i = 0; i < 300; ++i) hand.take(0.0f);
  EXPECT_NEAR(hand.value, 3.68, 0.1, "and comes down in its other");

  EXPECT(kit::worth(-10.0f, -20.0f, 5.0f) == -10.0f && kit::worth(-20.0f, -20.0f, 5.0f) == -20.0f, "over its floor a level is what it is");
  EXPECT(kit::worth(-26.0f, -20.0f, 5.0f) > -8.0f && kit::worth(-32.0f, -20.0f, 5.0f) == 5.0f && kit::worth(kit::kSilent, -20.0f, 5.0f) == 5.0f,
         "under it a tail is worth less and less, and a silence nothing");
  EXPECT_NEAR(kit::over_home(0.12589254f), 0.0, 1.0e-3, "home is a sine at -18 dBFS");
  EXPECT_NEAR(kit::over_home(1.0f), 18.0, 1.0e-3, "and full scale 18 dB over it");
  EXPECT(kit::over_home(0.0f) == kit::kSilent && kit::over_home(1000.0f) == 24.0f, "with an end both ways");
}

// The plainest law: the lows by the table, the rest down by a tenth of what stands over home.
struct PlainLaw {
  struct Table { float lows, holds; };
  static constexpr Table kPlaces[3] = {{1.0f, 0.1f}, {2.0f, 0.1f}, {3.0f, 0.1f}};
  void init(float) {}
  void reset() {}
  void look(const kit::Regions&, const Table& at, float level, float, float* common, float* apart) {
    common[0] = at.lows;
    for (int i = 1; i < 4; ++i) common[i] = -at.holds * std::max(level, 0.0f);
    for (int i = 0; i < 4; ++i) apart[i] = common[i];
  }
};

void test_character() {
  kit::Character<PlainLaw> desk;
  desk.init(48000.0f, 130.0f, 550.0f, 4200.0f);
  const auto level = [&](float hz, float amplitude, float share) {
    std::vector<float> l = sine(hz, 0.5f, 48000.0f, amplitude), r = l;
    for (size_t i = 0; i < l.size(); ++i) desk.process(&l[i], &r[i], share, 1.0f);
    return db(tone_level(l, hz, 48000.0, 12000) / amplitude);
  };
  EXPECT_NEAR(level(3000.0f, 0.1259f, 1.0f), 0.0, 0.05, "at home the law holds nothing");
  EXPECT_NEAR(level(3000.0f, 1.0f, 1.0f), -1.8, 0.05, "and by so much for each dB over it");
  EXPECT_NEAR(desk.turned(2), -1.8, 0.02, "which is what the meter says");
  EXPECT_NEAR(level(20.0f, 0.1f, 1.0f), 1.0, 0.1, "the lows stand where the place has them");
  desk.set_place(2);
  EXPECT_NEAR(level(20.0f, 0.1f, 1.0f), 3.0, 0.15, "and go to where another has them");
  // A turn of the place under a sound takes its time; before the first sound it is there.
  std::vector<float> under = sine(20.0f, 0.1f, 48000.0f, 0.1f), same = under;
  for (size_t i = 0; i < 2400; ++i) desk.process(&under[i], &same[i], 1.0f, 1.0f);
  desk.set_place(0);
  for (size_t i = 2400; i < 2400 + 2 * kit::Regions::kEvery; ++i) desk.process(&under[i], &same[i], 1.0f, 1.0f);
  EXPECT(desk.turned(0) > 2.3f, "a place that is turned under a sound comes in over some looks");
  desk.reset();
  desk.set_place(2);
  EXPECT_NEAR(desk.turned(0), 3.0, 0.01, "and before the first sound it is there at once");
  EXPECT_NEAR(desk.turned(0), 3.0, 1.0e-3, "to the end");
  std::vector<float> l = noise(0.2f, 48000.0f, 0.9f), r = noise(0.2f, 48000.0f, 0.9f);
  const std::vector<float> was = l;
  for (size_t i = 0; i < l.size(); ++i) desk.process(&l[i], &r[i], 0.0f, 1.0f);
  EXPECT(l == was && desk.turned(0) == 0.0f, "with no share of it the sound is not touched, and the meter knows");
  desk.hold_still();
  l = was;
  for (size_t i = 0; i < l.size(); ++i) desk.process(&l[i], &r[i], 1.0f, 1.0f);
  EXPECT(l == was, "held still it leaves a circuit to be measured by itself");
  // Bend: a standing low note gets no harmonic.
  desk.init(48000.0f, 130.0f, 550.0f, 4200.0f);
  std::vector<float> low = sine(60.0f, 1.0f, 48000.0f, 0.9f), other = low;
  for (size_t i = 0; i < low.size(); ++i) desk.process(&low[i], &other[i], 1.0f, 1.0f);
  for (const int n : {2, 3, 5, 7}) {
    EXPECT(db(tone_level(low, 60.0 * n, 48000.0, 24000) / 0.9) < -100.0, "a gain that follows the level bends no wave");
  }
}
