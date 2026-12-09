#include "core/rules.hpp"

#include <algorithm>
#include <set>

namespace hh {

Engine::Engine(uint32_t seed) : rng_(seed) {
  for (int k = 0; k < kHamsterTypes; ++k)
    for (int c = 0; c < kCopiesPerHamster; ++c)
      kinds_.push_back(k);
  for (int s = kFreeze; s <= kLullaby; ++s)
    for (int c = 0; c < kCopiesPerSpecial; ++c)
      kinds_.push_back(s);
  players_.resize(kPlayers);
}

void Engine::SetupPlayers(const std::array<Personality, kPlayers> &pers,
                          const std::array<std::string, kPlayers> &names) {
  for (int i = 0; i < kPlayers; ++i) {
    players_[i].pers = pers[i];
    players_[i].human = pers[i] == Personality::Human;
    players_[i].name = names[i];
    players_[i].boss = i;
  }
}

void Engine::NewGame() {
  deck_.clear();
  discard_.clear();
  for (int i = 0; i < cardCount(); ++i)
    deck_.push_back(i);
  std::shuffle(deck_.begin(), deck_.end(), rng_);
  for (auto &p : players_) {
    p.score = 0;
    p.crew.clear();
    p.lastRoundScore = 0;
    p.lastFullHeist = false;
  }
  round_ = 0;
  winner_ = -1;
  startPlayer_ = 0;
}

void Engine::BeginRound() {
  ++round_;
  for (int i = 0; i < kPlayers; ++i) {
    DiscardCrew(i);
    auto &p = players_[i];
    p.state = PState::Active;
    p.lockedMult = 1;
    p.lastRoundScore = 0;
    p.lastFullHeist = false;
    p.bonusRoll = std::uniform_int_distribution<int>(-100, 100)(rng_);
  }
  notches_ = 0;
  revealed_ = -1;
  forcedLeft_ = 0;
  turnOwner_ = actor_ = startPlayer_;
  startPlayer_ = (startPlayer_ + 1) % kPlayers;
  phase_ = Phase::Turn;
  Emit(Ev::RoundStart);
  Emit(Ev::TurnStart, actor_);
}

int Engine::alarmLevel() const {
  return std::min(kAlarmMax, notches_ / kNotchesPerLevel);
}

int Engine::MultiplierFor(int level) {
  if (level <= 3)
    return 1;
  if (level <= 6)
    return 2;
  return 3;
}

bool Engine::HasKind(int p, int kind) const {
  for (int c : players_[p].crew)
    if (kinds_[c] == kind)
      return true;
  return false;
}

int Engine::CrewLoot(int p) const {
  int sum = 0;
  for (int c : players_[p].crew)
    sum += LootOf(kinds_[c]);
  return sum;
}

int Engine::DistinctTypes(int p) const {
  std::set<int> s;
  for (int c : players_[p].crew)
    if (IsHamster(kinds_[c]))
      s.insert(kinds_[c]);
  return static_cast<int>(s.size());
}

int Engine::ActiveCount() const {
  int n = 0;
  for (auto &p : players_)
    n += p.state == PState::Active;
  return n;
}

bool Engine::CanStash(int p) const {
  return phase_ == Phase::Turn && p == actor_ &&
         players_[p].state == PState::Active && CrewLoot(p) > 0;
}

float Engine::BustChance(int p) const {
  const auto &pool = deck_.empty() ? discard_ : deck_;
  if (pool.empty())
    return 0.0f;
  int bad = 0;
  for (int c : pool)
    if (IsHamster(kinds_[c]) && HasKind(p, kinds_[c]))
      ++bad;
  return static_cast<float>(bad) / static_cast<float>(pool.size());
}

void Engine::Emit(Ev t, int p, int c, int o, int v) {
  events_.push_back(Event{t, p, c, o, v});
}

std::vector<Event> Engine::TakeEvents() {
  std::vector<Event> out;
  out.swap(events_);
  return out;
}

int Engine::Draw() {
  if (deck_.empty()) {
    deck_.swap(discard_);
    std::shuffle(deck_.begin(), deck_.end(), rng_);
    Emit(Ev::Reshuffle);
  }
  if (deck_.empty())
    return -1;
  int c = deck_.back();
  deck_.pop_back();
  return c;
}

void Engine::AddCard(int p, int card) {
  players_[p].crew.push_back(card);
  Emit(Ev::AddToCrew, p, card);
}

void Engine::DiscardCrew(int p) {
  for (int c : players_[p].crew)
    discard_.push_back(c);
  players_[p].crew.clear();
}

void Engine::Flip() {
  if (phase_ != Phase::Turn && phase_ != Phase::ForcedFlip)
    return;
  if (phase_ == Phase::ForcedFlip)
    --forcedLeft_;
  int c = Draw();
  if (c < 0) {
    StashPlayer(actor_);
    EndTurn();
    return;
  }
  revealed_ = c;
  Emit(Ev::Flip, actor_, c);

  if (RaiseAlarm(1))
    return;
  phase_ = Phase::Reveal;
}

bool Engine::RaiseAlarm(int amount) {
  int oldMult = multiplier();
  notches_ += amount;
  Emit(Ev::AlarmTick, -1, -1, -1, notches_);
  if (alarmLevel() >= kAlarmMax) {
    if (revealed_ >= 0)
      discard_.push_back(revealed_);
    revealed_ = -1;
    Emit(Ev::Blowout);
    for (int i = 0; i < kPlayers; ++i) {
      if (players_[i].state == PState::Active) {
        players_[i].state = PState::Wiped;
        Emit(Ev::Wiped, i);
        DiscardCrew(i);
      }
    }
    forcedLeft_ = 0;
    EndRound();
    return true;
  }
  if (multiplier() != oldMult)
    Emit(Ev::MultUp, -1, -1, -1, multiplier());
  return false;
}

void Engine::Resolve() {
  if (phase_ != Phase::Reveal)
    return;
  const int p = actor_;
  const int c = revealed_;
  const int kind = kinds_[c];
  auto &pl = players_[p];

  if (IsHamster(kind)) {
    if (HasKind(p, kind)) {
      auto spare = std::find_if(pl.crew.begin(), pl.crew.end(),
                                [&](int id) { return kinds_[id] == kSpare; });
      if (spare != pl.crew.end()) {
        int sid = *spare;
        pl.crew.erase(spare);
        discard_.push_back(sid);
        discard_.push_back(c);
        revealed_ = -1;
        Emit(Ev::SpareSaved, p, c, sid);
      } else {
        revealed_ = -1;
        Emit(Ev::Bust, p, c);
        discard_.push_back(c);
        DiscardCrew(p);
        pl.state = PState::Busted;
        forcedLeft_ = 0;
        if (RaiseAlarm(kBustNoise))
          return;
      }
      AfterResolution();
      return;
    }
    swipeOptions_.clear();
    for (int i = 0; i < kPlayers; ++i)
      if (i != p && players_[i].state == PState::Stashed && HasKind(i, kind))
        swipeOptions_.push_back(i);
    if (!swipeOptions_.empty()) {
      phase_ = Phase::ChooseSwipe;
      return;
    }
    revealed_ = -1;
    AddCard(p, c);
    AfterResolution();
    return;
  }

  if (kind == kSpare) {
    revealed_ = -1;
    AddCard(p, c);
    AfterResolution();
    return;
  }
  if (kind == kLullaby) {
    revealed_ = -1;
    discard_.push_back(c);
    int oldMult = multiplier();
    notches_ = std::max(0, notches_ - kLullabyLevels * kNotchesPerLevel);
    Emit(Ev::Lullaby, p, c, -1, notches_);
    if (multiplier() != oldMult)
      Emit(Ev::MultUp, -1, -1, -1, multiplier());
    AfterResolution();
    return;
  }
  targetOptions_.clear();
  for (int i = 0; i < kPlayers; ++i)
    if (i != p && players_[i].state == PState::Active)
      targetOptions_.push_back(i);
  if (targetOptions_.empty())
    targetOptions_.push_back(p);
  phase_ = Phase::ChooseTarget;
  if (targetOptions_.size() == 1)
    ChooseTarget(targetOptions_[0]);
}
}
