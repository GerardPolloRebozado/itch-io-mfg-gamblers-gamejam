#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace hh {

inline constexpr int kHamsterTypes = 11;
inline constexpr int kSpecialKinds = 4;
inline constexpr int kPlayers = 4;
inline constexpr int kCopiesPerHamster = 5;
inline constexpr int kCopiesPerSpecial = 3;
#ifndef HH_NPL
#define HH_NPL 1
#endif
inline constexpr int kNotchesPerLevel = HH_NPL;
inline constexpr int kAlarmMax = 11;
inline constexpr int kFullHeistTypes = 5;
inline constexpr int kFullHeistBonus = 11;
inline constexpr int kWinScore = 111;
inline constexpr int kLullabyLevels = 2;
inline constexpr int kTripleFlips = 3;
#ifndef HH_BUST_NOISE
#define HH_BUST_NOISE 1
#endif
inline constexpr int kBustNoise = HH_BUST_NOISE;

enum Kind : int {
  kFreeze = 11,
  kTriple = 12,
  kSpare = 13,
  kLullaby = 14,
  kKindCount = 15
};

inline bool IsHamster(int kind) { return kind >= 0 && kind < kHamsterTypes; }
inline int LootOf(int kind) { return IsHamster(kind) ? kind + 1 : 0; }

enum class Personality { Human, Cautious, Greedy, Reckless, Balanced };

enum class PState { Active, Stashed, Busted, Wiped };

struct Player {
  std::string name;
  int boss = 0;
  bool human = false;
  Personality pers = Personality::Balanced;
  int score = 0;
  int lastRoundScore = 0;
  bool lastFullHeist = false;
  std::vector<int> crew;
  PState state = PState::Active;
  int lockedMult = 1;
  int bonusRoll = 0;
};

enum class Phase {
  Turn,
  ForcedFlip,
  Reveal,
  ChooseSwipe,
  ChooseTarget,
  RoundOver,
  GameOver
};

enum class Ev {
  RoundStart,
  TurnStart,
  Flip,
  AddToCrew,
  Bust,
  SpareSaved,
  Swipe,
  SackEmptied,
  Stash,
  Frozen,
  TripleFlip,
  Lullaby,
  AlarmTick,
  MultUp,
  Blowout,
  Wiped,
  Reshuffle,
  RoundScore,
  GameOver,
};

struct Event {
  Ev type;
  int player = -1;
  int card = -1;
  int other = -1;
  int value = 0;
};

class Engine {
public:
  explicit Engine(uint32_t seed = 0);

  void SetupPlayers(const std::array<Personality, kPlayers> &pers,
                    const std::array<std::string, kPlayers> &names);
  void NewGame();
  void BeginRound();

  Phase phase() const { return phase_; }
  int actor() const { return actor_; }
  int turnOwner() const { return turnOwner_; }
  int revealed() const { return revealed_; }
  int notches() const { return notches_; }
  float alarmLevelF() const {
    return static_cast<float>(notches_) / kNotchesPerLevel;
  }
  int alarmLevel() const;
  int multiplier() const { return MultiplierFor(alarmLevel()); }
  static int MultiplierFor(int level);
  int forcedLeft() const { return forcedLeft_; }
  int round() const { return round_; }
  int winner() const { return winner_; }
  int kindOf(int card) const { return kinds_[card]; }
  int cardCount() const { return static_cast<int>(kinds_.size()); }
  const std::vector<int> &deck() const { return deck_; }
  const std::vector<int> &discard() const { return discard_; }
  const std::vector<Player> &players() const { return players_; }
  const Player &player(int i) const { return players_[i]; }
  const std::vector<int> &swipeOptions() const { return swipeOptions_; }
  const std::vector<int> &targetOptions() const { return targetOptions_; }
  bool HasKind(int p, int kind) const;
  int CrewLoot(int p) const;
  int DistinctTypes(int p) const;
  int ActiveCount() const;
  bool CanStash(int p) const;
  float BustChance(int p) const;
  bool NextFlipBlowsOut() const {
    return notches_ + 1 >= kAlarmMax * kNotchesPerLevel;
  }

  void Flip();
  void Stash();
  void Resolve();
  void ChooseSwipe(int who);
  void ChooseTarget(int who);

  std::vector<Event> TakeEvents();

  std::mt19937 &rng() { return rng_; }

private:
  void Emit(Ev t, int p = -1, int c = -1, int o = -1, int v = 0);
  int Draw();
  void AddCard(int p, int card);
  void DiscardCrew(int p);
  void AfterResolution();
  void EndTurn();
  void EndRound();
  void ApplyFreeze(int target, int by);
  void ApplyTriple(int target, int by);
  void StashPlayer(int p);
  bool RaiseAlarm(int amount);

  std::mt19937 rng_;
  std::vector<int> kinds_;
  std::vector<int> deck_;
  std::vector<int> discard_;
  std::vector<Player> players_;
  std::vector<int> swipeOptions_;
  std::vector<int> targetOptions_;
  std::vector<Event> events_;
  Phase phase_ = Phase::RoundOver;
  int actor_ = 0;
  int turnOwner_ = 0;
  int startPlayer_ = 0;
  int revealed_ = -1;
  int notches_ = 0;
  int forcedLeft_ = 0;
  int round_ = 0;
  int winner_ = -1;
};

}
