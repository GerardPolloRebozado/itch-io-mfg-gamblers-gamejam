#include "core/ai.hpp"

#include <algorithm>

namespace hh::ai {

namespace {

struct Profile {
  float stashAt;
  float maxRisk;
  float alarmFear;
};

Profile ProfileFor(Personality p) {
  switch (p) {
  case Personality::Cautious:
    return {20.0f, 0.27f, 0.9f};
  case Personality::Greedy:
    return {30.0f, 0.34f, 0.6f};
  case Personality::Reckless:
    return {44.0f, 0.45f, 0.12f};
  case Personality::Balanced:
  case Personality::Human:
  default:
    return {24.0f, 0.3f, 0.8f};
  }
}

int Leader(const Engine &e, int except) {
  int best = -1;
  for (int i = 0; i < kPlayers; ++i)
    if (i != except && (best < 0 || e.player(i).score > e.player(best).score))
      best = i;
  return best;
}

}

const char *PersonalityName(Personality p) {
  switch (p) {
  case Personality::Cautious:
    return "CAUTIOUS";
  case Personality::Greedy:
    return "GREEDY";
  case Personality::Reckless:
    return "RECKLESS";
  case Personality::Human:
    return "YOU";
  default:
    return "BALANCED";
  }
}

bool WantsStash(const Engine &e, int p, std::mt19937 &rng) {
  if (!e.CanStash(p))
    return false;
  const Player &me = e.player(p);
  Profile prof = ProfileFor(me.pers);
  float mood = 1.0f + 0.25f * static_cast<float>(me.bonusRoll) / 100.0f;
  float stashAt = prof.stashAt * mood;

  const int value = e.CrewLoot(p) * e.multiplier();
  if (me.score + value >= kWinScore)
    return true;
  int lead = Leader(e, p);
  if (lead >= 0 && e.player(lead).score - me.score > 35)
    stashAt *= 1.35f;

  if (e.NextFlipBlowsOut()) {
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    float dare = me.pers == Personality::Reckless ? 0.35f
               : me.pers == Personality::Greedy   ? 0.1f
                                                  : 0.0f;
    return u(rng) >= dare;
  }

  const int notchesLeft = kAlarmMax * kNotchesPerLevel - e.notches();
  const int flipsBeforeMe = e.ActiveCount() - 1;
  if (notchesLeft <= flipsBeforeMe + 1) {
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    if (u(rng) < prof.alarmFear)
      return true;
  }

  float risk = e.BustChance(p);
  if (e.HasKind(p, kSpare))
    risk *= 0.35f;
  if (risk > prof.maxRisk * mood)
    return true;
  return static_cast<float>(value) >= stashAt;
}

int PickSwipe(const Engine &e, int p) {
  int best = -1;
  int bestVal = -1;
  for (int v : e.swipeOptions()) {
    int val = e.CrewLoot(v) * e.player(v).lockedMult * 10 + e.player(v).score;
    if (val > bestVal) {
      bestVal = val;
      best = v;
    }
  }
  (void)p;
  return best;
}

int PickTarget(const Engine &e, int p) {
  const auto &opts = e.targetOptions();
  if (opts.size() == 1)
    return opts[0];
  const int kind = e.kindOf(e.revealed());
  int best = opts[0];
  if (kind == kFreeze) {
    int bestVal = 1 << 30;
    for (int v : opts) {
      int val = e.CrewLoot(v) * 4 - e.player(v).score / 10;
      if (val < bestVal) {
        bestVal = val;
        best = v;
      }
    }
  } else {
    int bestVal = -1;
    for (int v : opts) {
      int val = e.CrewLoot(v) * 4 + e.player(v).score / 10;
      if (val > bestVal) {
        bestVal = val;
        best = v;
      }
    }
  }
  (void)p;
  return best;
}

}
