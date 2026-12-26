#pragma once

#include "string_section_strings.h"

namespace livemix {
namespace string_section {

inline float smooth_step(float x) {
  x = clamp(x, 0.0f, 1.0f);
  return x * x * (3.0f - 2.0f * x);
}

enum Group { kLowest = 0, kFirsts = 4, kGroups };  // basses, cellos, violas, seconds, firsts
enum Way { kJoined = 0, kEachBow, kShort, kThrown, kTrembling, kPlucked };

constexpr int kRowsOfGroup = 2;                       // four players in each
constexpr int kRowsInAll = kGroups * kRowsOfGroup;    // from the basses at the back to the firsts
constexpr int kPlayersOfGroup = 4 * kRowsOfGroup;
constexpr int kWoodRows = 16;

// What an instrument of one group is made of, and where the group sits.
struct Kind {
  float open[4];       // its strings, as notes, from the lowest up
  float impedance[4];  // kg/s, sideways
  float edge[4];       // Hz: where one trip along the stopped string costs 3 dB
  float ring;          // seconds a stopped string rings, times Hz
  float stiffness;     // inharmonicity of the open string
  float bow;           // metres a second at a middling touch
  float slow;          // how much longer than a violin it takes to speak
  float roll, wide;    // turns a second of the hand, and semitones to each side
  float easy_low, easy_high, low, high;  // notes it likes to play, and those it can
  float loud;          // dB, so that the five groups stand beside each other evenly
  float pan, spread, back;  // from left, -1, to right, 1; how wide the group sits; how far behind, 0 to 1
  float wood[4], wood_db[4];  // the low resonances with a name of their own
  float air;           // how much of the finest edge gets past the wood
  float at[5], db[5];  // the outline over them, whose ends are those of the crowd
};

constexpr Kind kKinds[kGroups] = {
    // Basses, sounding as deep as they are.
    {{28.0f, 33.0f, 38.0f, 43.0f}, {4.2f, 3.2f, 2.4f, 1.8f}, {1300.0f, 1700.0f, 2300.0f, 3000.0f}, 330.0f, 1.2e-4f, 0.17f, 2.6f, 4.7f, 0.08f,
     28.0f, 45.0f, 24.0f, 58.0f, -7.0f, 0.62f, 0.26f, 1.0f,
     {61.0f, 99.0f, 148.0f, 212.0f}, {-1.0f, 0.0f, 0.0f, -1.0f}, 0.10f,
     {260.0f, 500.0f, 900.0f, 1500.0f, 3200.0f}, {-1.0f, -2.0f, 0.0f, -4.0f, -16.0f}},
    // Cellos.
    {{36.0f, 43.0f, 50.0f, 57.0f}, {1.5f, 1.0f, 0.72f, 0.55f}, {1900.0f, 2900.0f, 4000.0f, 5600.0f}, 390.0f, 6.0e-5f, 0.17f, 1.6f, 5.2f, 0.12f,
     40.0f, 60.0f, 35.0f, 76.0f, -1.0f, 0.42f, 0.34f, 0.35f,
     {98.0f, 174.0f, 206.0f, 285.0f}, {-2.0f, 0.0f, 0.0f, 0.0f}, 0.32f,
     {370.0f, 800.0f, 1500.0f, 2300.0f, 4800.0f}, {-1.0f, -2.0f, 1.0f, 4.0f, -4.0f}},
    // Violas.
    {{48.0f, 55.0f, 62.0f, 69.0f}, {0.52f, 0.41f, 0.32f, 0.26f}, {2900.0f, 3900.0f, 5000.0f, 6000.0f}, 330.0f, 4.0e-5f, 0.18f, 1.15f, 5.4f, 0.14f,
     53.0f, 70.0f, 48.0f, 86.0f, 2.0f, 0.12f, 0.30f, 0.45f,
     {222.0f, 352.0f, 408.0f, 505.0f}, {0.0f, 0.0f, 1.0f, -1.0f}, 0.5f,
     {640.0f, 1000.0f, 1700.0f, 2500.0f, 5900.0f}, {-1.5f, -1.5f, 0.0f, 1.0f, -3.0f}},
    // Second violins.
    {{55.0f, 62.0f, 69.0f, 76.0f}, {0.36f, 0.29f, 0.23f, 0.19f}, {4000.0f, 5000.0f, 6200.0f, 7500.0f}, 300.0f, 3.0e-5f, 0.19f, 1.0f, 5.6f, 0.14f,
     60.0f, 81.0f, 55.0f, 98.0f, 2.0f, -0.24f, 0.30f, 0.30f,
     {272.0f, 415.0f, 458.0f, 548.0f}, {0.0f, -4.0f, 1.0f, 2.0f}, 0.7f,
     {690.0f, 1100.0f, 1800.0f, 2700.0f, 6900.0f}, {-1.0f, -2.5f, -1.5f, 1.5f, -1.0f}},
    // First violins, who sit in front.
    {{55.0f, 62.0f, 69.0f, 76.0f}, {0.36f, 0.29f, 0.23f, 0.19f}, {4000.0f, 5000.0f, 6200.0f, 7500.0f}, 300.0f, 3.0e-5f, 0.19f, 1.0f, 5.7f, 0.145f,
     67.0f, 91.0f, 55.0f, 103.0f, 3.0f, -0.6f, 0.34f, 0.1f,
     {278.0f, 402.0f, 446.0f, 560.0f}, {0.0f, -4.0f, 1.0f, 2.0f}, 0.7f,
     {700.0f, 1100.0f, 1900.0f, 2800.0f, 7300.0f}, {-1.0f, -2.5f, -1.5f, 2.0f, 0.0f}}};

// How the wood answers a string that is drawn. The violins and violas then have a hill
// from 2 to 4 kHz and sharp resonances which a whole group has about alike, so that each
// note has a pattern of its own. A string left to ring gives the plainer wood above.
struct Drawn {
  float wood_db[4], at[5], db[5];
  float narrow, uneven;  // how sharp the crowd is, and how many dB each stands out
  bool alike;
};
constexpr Drawn kDrawn[kGroups] = {
    {{-1.0f, 0.0f, 0.0f, -1.0f}, {260.0f, 500.0f, 900.0f, 1500.0f, 3200.0f}, {-1.0f, -2.0f, 0.0f, -4.0f, -16.0f}, 8.0f, 3.0f, false},
    {{-2.0f, 0.0f, 0.0f, 0.0f}, {370.0f, 800.0f, 1500.0f, 2300.0f, 4800.0f}, {-1.0f, -2.0f, 1.0f, 4.0f, -4.0f}, 8.0f, 3.0f, false},
    {{1.0f, 1.0f, 1.0f, -4.0f}, {640.0f, 1000.0f, 1600.0f, 2400.0f, 5900.0f}, {-4.0f, -4.0f, -1.0f, 3.0f, -3.0f}, 11.0f, 5.0f, true},
    {{-1.0f, -6.0f, 1.0f, 2.5f}, {610.0f, 1120.0f, 1650.0f, 2700.0f, 7000.0f}, {2.0f, -9.0f, -7.0f, 8.0f, -13.0f}, 14.0f, 5.0f, true},
    {{-1.0f, -6.0f, 1.0f, 2.5f}, {620.0f, 1150.0f, 1700.0f, 2900.0f, 7300.0f}, {2.0f, -9.0f, -7.0f, 8.0f, -13.0f}, 14.0f, 5.0f, true}};

// What short bows take from the plain wood and give it, in dB at so many hertz.
constexpr float kLeanAt[5] = {420.0f, 560.0f, 950.0f, 2300.0f, 7000.0f}, kLean[5] = {2.0f, -10.0f, -10.0f, 3.0f, -1.0f};

// What the knobs ask of everybody, worked out when one is moved.
struct Asked {
  int way = kJoined;
  bool harmonics = false;
  float swell = 0.65f, breath = 0.5f, attack = 0.12f, release = 0.35f;
  float press = 0.5f, place = 0.4f;
  float vibrato = 0.5f, vibrato_rate = 1.0f, slide = 0.3f;
  float apart = 0.5f, tuning = 0.4f, hand = 0.5f;
  float beats = 9.0f;  // strokes a second of a trembling bow
  float touch = 0.6f;
};

// From these notes on a group sounds rounder the higher it plays: the string is short, and
// the pad of the finger as wide as ever.
constexpr float kRounder[kGroups] = {50.0f, 63.0f, 63.0f, 65.0f, 65.0f};

// How much hair is heard at the front of a stroke, one figure for each way to play.
constexpr float kFront[6] = {1.2f, 2.5f, 5.0f, 0.0f, 1.2f, 0.0f};

// Hertz over which a player's touch makes the tone brighter or duller.
constexpr float kRound[kGroups] = {330.0f, 600.0f, 850.0f, 1100.0f, 1200.0f};

// The rosin, for the hair and for the law of the two edges.
constexpr float kCold = 0.86f, kWarm = 0.3f, kSoftens = 2.5f, kSets = 0.35f;

}  // namespace string_section
}  // namespace livemix
