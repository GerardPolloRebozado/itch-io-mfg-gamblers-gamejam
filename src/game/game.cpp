#include "game/game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "core/ai.hpp"
#include "gfx/gfx.hpp"

using namespace gfx;
using hh::Ev;
using hh::Phase;
using hh::PState;

namespace {

constexpr float kPi = 3.14159265f;
constexpr Vector2 kDeck{18, 104};
constexpr Vector2 kReveal{74, 100};
constexpr Vector2 kDiscard{248, 104};
constexpr Vector2 kDialC{190, 140};
constexpr float kDialR = 38.0f;
constexpr Rectangle kInfo{306, 92, 162, 94};
constexpr Rectangle kFlipBtn{364, 195, 102, 32};
constexpr Rectangle kStashBtn{364, 229, 102, 30};

constexpr int kExprNormal = 0, kExprBlink = 1, kExprDizzy = 2, kExprHappy = 3;

float Lerpf(float a, float b, float t) { return a + (b - a) * t; }

std::string Str(int v) { return std::to_string(v); }

Color SeatColor(int p) {
  switch (p) {
  case 0: return pal::red;
  case 1: return pal::teal;
  case 2: return pal::gold;
  default: return pal::orange;
  }
}

}

GameScene::GameScene() : eng_(app::Opts().seed), aiRng_(app::Opts().seed + 77) {
  needle_.stiffness = 140.0f;
  needle_.damping = 9.0f;
  StartGame();
}

void GameScene::StartGame() {
  eng_.SetupPlayers({hh::Personality::Human, hh::Personality::Cautious,
                     hh::Personality::Greedy, hh::Personality::Reckless},
                    {"YOU", "WHISKERS", "NUGGET", "TURBO"});
  eng_.NewGame();
  for (int i = 0; i < eng_.cardCount(); ++i) {
    cards_[i] = CardVis{};
    cards_[i].pos = kDeck;
  }
  for (auto &p : pv_)
    p = PlayerVis{};
  roundOverlay_ = false;
  gameOver_ = false;
  showFinal_ = false;
  shownMult_ = 1;
  needle_ = fx::Spring{0, 0, 140.0f, 9.0f};
  eng_.BeginRound();
  Digest();
}

bool GameScene::HumanActs() const {
  return eng_.actor() == Human() && !app::Opts().autoplay;
}

void GameScene::Wait(float s) { wait_ = std::max(wait_, s); }

Rectangle GameScene::SeatPanel(int p) const {
  if (p == 0)
    return {10, 190, 460, 72};
  return {10.0f + (p - 1) * 154.0f, 10, 152, 76};
}

Vector2 GameScene::SeatCenter(int p) const {
  if (p == 0)
    return {200, 200};
  Rectangle r = SeatPanel(p);
  return {r.x + r.width / 2, r.y + 30};
}

Vector2 GameScene::CrewSlot(int p, int i, int n) const {
  if (p == 0) {
    float step = n > 1 ? std::min(50.0f, (304.0f - 48.0f) / (n - 1)) : 0.0f;
    return {54.0f + i * step, 195.0f};
  }
  Rectangle r = SeatPanel(p);
  float step = n > 1 ? std::min(21.0f, (144.0f - 20.0f) / (n - 1)) : 0.0f;
  return {r.x + 4 + i * step, r.y + 46};
}

void GameScene::ComputeTargets() {
  const auto &deck = eng_.deck();
  for (size_t i = 0; i < deck.size(); ++i) {
    auto &v = cards_[deck[i]];
    v.target = {kDeck.x, kDeck.y - static_cast<float>(i / 8)};
    v.targetSize = 1;
    v.targetUp = false;
    v.zone = 0;
    v.order = static_cast<int>(i);
  }
  const auto &disc = eng_.discard();
  for (size_t i = 0; i < disc.size(); ++i) {
    int id = disc[i];
    auto &v = cards_[id];
    v.target = {kDiscard.x + static_cast<float>((id * 37) % 7 - 3),
                kDiscard.y + static_cast<float>((id * 53) % 5 - 2)};
    v.targetSize = 1;
    v.targetUp = true;
    v.zone = 1;
    v.order = static_cast<int>(i);
  }
  for (int p = 0; p < hh::kPlayers; ++p) {
    const auto &crew = eng_.player(p).crew;
    int n = static_cast<int>(crew.size());
    for (int i = 0; i < n; ++i) {
      auto &v = cards_[crew[i]];
      v.target = CrewSlot(p, i, n);
      v.targetSize = p == 0 ? 1.0f : 0.0f;
      v.targetUp = true;
      v.zone = p == 0 ? 3 : 2;
      v.order = i;
    }
  }
  if (eng_.revealed() >= 0) {
    auto &v = cards_[eng_.revealed()];
    v.target = kReveal;
    v.targetSize = 1;
    v.targetUp = true;
    v.zone = 4;
    v.order = 0;
  }
}

void GameScene::UpdateCards(float dt) {
  const float rate = fast_ ? 22.0f : 13.0f;
  for (int i = 0; i < eng_.cardCount(); ++i) {
    auto &v = cards_[i];
    v.wobble = std::max(0.0f, v.wobble - dt * 1.5f);
    if (v.hold > 0) {
      v.hold -= dt;
      continue;
    }
    v.pos.x = fx::Approach(v.pos.x, v.target.x, rate, dt);
    v.pos.y = fx::Approach(v.pos.y, v.target.y, rate, dt);
    v.size = fx::Approach(v.size, v.targetSize, rate, dt);
    float dx = v.target.x - v.pos.x, dy = v.target.y - v.pos.y;
    v.moving = dx * dx + dy * dy > 4.0f;
    if (v.flipT >= 1.0f && v.faceUp != v.targetUp) {
      v.flipT = 0.0f;
      v.flipToUp = v.targetUp;
    }
    if (v.flipT < 1.0f) {
      float before = v.flipT;
      v.flipT = std::min(1.0f, v.flipT + dt * (fast_ ? 12.0f : 7.0f));
      if (before < 0.5f && v.flipT >= 0.5f)
        v.faceUp = v.flipToUp;
    }
  }
}

void GameScene::Update(float dt) {
  time_ += dt;
  const float speed = fast_ ? 3.0f : 1.0f;
  wait_ = std::max(0.0f, wait_ - dt * speed);
  bannerT_ = std::max(0.0f, bannerT_ - dt);
  blowoutT_ = std::max(0.0f, blowoutT_ - dt);
  multPop_ = std::max(0.0f, multPop_ - dt * 2.0f);
  if (roundOverlay_)
    overlayT_ += dt;

  for (auto &p : pv_) {
    p.squash.stiffness = 260;
    p.squash.damping = 10;
    p.squash.Update(0.0f, dt);
    p.shake = std::max(0.0f, p.shake - dt * 2.0f);
    p.glow = std::max(0.0f, p.glow - dt);
    if (p.exprT > 0) {
      p.exprT -= dt;
      if (p.exprT <= 0)
        p.expr = kExprNormal;
    }
    p.blinkT -= dt;
    if (p.blinkT < 0) {
      if (p.expr == kExprNormal) {
        p.expr = kExprBlink;
        p.exprT = 0.12f;
      }
      p.blinkT = fx::Rand(1.5f, 4.5f);
    }
  }

  float target = eng_.alarmLevelF();
  if (blowoutT_ > 0)
    target = 11.0f + std::sin(time_ * 40.0f) * 0.15f;
  needle_.Update(std::min(target, 11.3f), dt);
  crank_ = fx::Approach(crank_, crankTarget_, 9.0f, dt);
  {
    float lvl = std::clamp(needle_.x, 0.0f, 11.0f);
    auto &j = app::J();
    j.alarm = blowoutT_ > 0 ? 1.0f : std::clamp((lvl - 5.0f) / 6.0f, 0.0f, 1.0f);
    j.aberration = blowoutT_ > 0 ? 2.0f : (lvl >= 9.0f ? 0.6f : 0.0f);
  }

  const Req req = req_;
  const int arg = reqArg_;
  req_ = Req::None;
  if (req == Req::Title) {
    app::SwitchTo(app::SceneId::Title);
    return;
  }
  if (req == Req::Again) {
    StartGame();
    return;
  }
  if (req == Req::Final || (roundOverlay_ && !showFinal_ && app::Opts().autoplay &&
                            overlayT_ > 3.0f && eng_.phase() == Phase::GameOver)) {
    showFinal_ = true;
    overlayT_ = 0.0f;
  }
  if (req == Req::NextRound && eng_.phase() == Phase::RoundOver) {
    roundOverlay_ = false;
    eng_.BeginRound();
    Digest();
  }

  if (wait_ <= 0.0f && !roundOverlay_) {
    const Phase ph = eng_.phase();
    const int a = eng_.actor();
    bool acted = false;
    if (ph == Phase::RoundOver || ph == Phase::GameOver) {
      roundOverlay_ = true;
      overlayT_ = 0.0f;
      rowsSounded_ = 0;
      for (auto &p : pv_)
        p.frozen = false;
      Play(eng_.player(Human()).lastRoundScore > 0 ? SFX_WIN_ROUND
                                                   : SFX_LOSE_ROUND);
    } else if (HumanActs()) {
      if (ph == Phase::Turn && req == Req::Flip) {
        eng_.Flip();
        acted = true;
      } else if (ph == Phase::Turn && req == Req::Stash) {
        eng_.Stash();
        acted = true;
      } else if (ph == Phase::ForcedFlip) {
        think_ += dt * speed;
        if (think_ > 0.45f) {
          eng_.Flip();
          acted = true;
        }
      } else if (ph == Phase::Reveal) {
        eng_.Resolve();
        acted = true;
      } else if (ph == Phase::ChooseSwipe &&
                 (req == Req::Swipe || req == Req::Keep)) {
        eng_.ChooseSwipe(req == Req::Swipe ? arg : -1);
        acted = true;
      } else if (ph == Phase::ChooseTarget && req == Req::Target) {
        eng_.ChooseTarget(arg);
        acted = true;
      }
    } else {
      think_ += dt * speed;
      const float thinkTime = ph == Phase::Turn ? 0.55f : 0.3f;
      if (ph == Phase::Reveal) {
        eng_.Resolve();
        acted = true;
      } else if (think_ >= thinkTime) {
        switch (ph) {
        case Phase::Turn:
          if (hh::ai::WantsStash(eng_, a, aiRng_))
            eng_.Stash();
          else
            eng_.Flip();
          break;
        case Phase::ForcedFlip:
          eng_.Flip();
          break;
        case Phase::ChooseSwipe:
          eng_.ChooseSwipe(hh::ai::PickSwipe(eng_, a));
          break;
        case Phase::ChooseTarget:
          eng_.ChooseTarget(hh::ai::PickTarget(eng_, a));
          break;
        default:
          break;
        }
        acted = true;
      }
    }
    if (acted) {
      think_ = 0.0f;
      Digest();
    }
  }
  if (roundOverlay_ && app::Opts().autoplay && overlayT_ > 3.0f) {
    if (eng_.phase() == Phase::RoundOver) {
      roundOverlay_ = false;
      eng_.BeginRound();
      Digest();
    }
  }

  ComputeTargets();
  UpdateCards(dt);
}

void GameScene::Digest() {
  auto &j = app::J();
  for (const hh::Event &e : eng_.TakeEvents()) {
    if (std::getenv("HH_LOG"))
      TraceLog(LOG_INFO, "HHEV t=%.2f type=%d p=%d", static_cast<double>(time_), static_cast<int>(e.type), e.player);
    const Vector2 seat = e.player >= 0 ? SeatCenter(e.player) : Vector2{240, 135};
    switch (e.type) {
    case Ev::RoundStart:
      banner_ = "HEIST #" + Str(eng_.round());
      bannerSub_ = "FIRST CREW TO " + Str(hh::kWinScore) + " WINS";
      bannerT_ = 1.8f;
      bannerLen_ = 1.8f;
      bannerColor_ = pal::gold_l;
      shownMult_ = 1;
      Play(SFX_DEAL);
      Wait(1.3f);
      break;
    case Ev::TurnStart:
      pv_[e.player].glow = 1.0f;
      Wait(0.12f);
      break;
    case Ev::Flip: {
      Play(SFX_FLIP, 1.0f, fx::Rand(0.95f, 1.08f));
      crankTarget_ += 2 * kPi;
      int lvl = eng_.alarmLevel();
      Play(SFX_CRANK, 0.8f, 1.0f + lvl * 0.05f);
      Wait(0.5f);
      break;
    }
    case Ev::AlarmTick: {
      int lvl = eng_.alarmLevel();
      j.shake.Add(0.04f + 0.025f * lvl);
      if (lvl >= 9)
        Play(SFX_ALARM, 0.25f + (lvl - 9) * 0.1f, 1.0f + (lvl - 9) * 0.1f);
      break;
    }
    case Ev::MultUp:
      if (e.value > shownMult_) {
        Play(SFX_MULT);
        j.pops.Add("x" + Str(e.value) + "!", {kDialC.x, kDialC.y - 20}, pal::gold_l,
                   true, 1.2f);
        j.shake.Add(0.3f);
        j.Flash(pal::gold, 0.25f);
        j.parts.SpriteBurst({kDialC.x, kDialC.y}, 10, spr::SPARKLE, 140, 0.8f);
        multPop_ = 1.0f;
        Wait(0.5f);
      }
      shownMult_ = e.value;
      break;
    case Ev::AddToCrew: {
      int kind = eng_.kindOf(e.card);
      Play(SFX_PLACE);
      if (hh::IsHamster(kind))
        Play(SFX_SQUEAK, 0.55f, 1.45f - kind * 0.07f);
      Vector2 slot = CrewSlot(e.player, static_cast<int>(eng_.player(e.player).crew.size()) - 1,
                              static_cast<int>(eng_.player(e.player).crew.size()));
      j.parts.Burst({slot.x + 10, slot.y + 4}, 6, pal::gold_l, 70, 0.4f, 100);
      pv_[e.player].squash.v = -4.0f;
      Wait(0.35f);
      break;
    }
    case Ev::Bust: {
      Play(SFX_BUST);
      j.shake.Add(0.7f);
      j.hitstop = 0.12f;
      j.Flash(pal::red, 0.3f);
      j.pops.Add("BUSTED!", {seat.x, seat.y - 8}, pal::red, true, 1.4f);
      j.parts.SpriteBurst(seat, 6, spr::STAR, 130, 1.0f, 200);
      pv_[e.player].expr = kExprDizzy;
      pv_[e.player].exprT = 2.2f;
      pv_[e.player].shake = 1.0f;
      for (int i = 0; i < eng_.cardCount(); ++i) {
        auto &v = cards_[i];
        bool wasCrew = e.player == 0 ? v.zone == 3 : v.zone == 2;
        bool inThisSeat = false;
        if (wasCrew) {
          Rectangle r = SeatPanel(e.player);
          inThisSeat = v.pos.y >= r.y - 4 && v.pos.y <= r.y + r.height &&
                       v.pos.x >= r.x - 4 && v.pos.x <= r.x + r.width;
        }
        if (inThisSeat || i == e.card) {
          v.hold = 0.85f;
          v.wobble = 1.0f;
        }
      }
      Wait(1.3f);
      break;
    }
    case Ev::SpareSaved:
      Play(SFX_SPARE);
      j.pops.Add("SAVED!", {seat.x, seat.y - 8}, pal::aqua, true, 1.2f);
      j.parts.Burst(seat, 18, pal::sky, 120, 0.7f, -40, 2);
      pv_[e.player].expr = kExprHappy;
      pv_[e.player].exprT = 1.2f;
      Wait(0.9f);
      break;
    case Ev::Swipe: {
      const Vector2 vic = SeatCenter(e.other);
      Play(SFX_SWIPE);
      j.pops.Add("SWIPED!", {vic.x, vic.y - 8}, pal::orange, true, 1.2f);
      j.parts.SpriteBurst(vic, 5, spr::COIN, 120, 0.8f);
      pv_[e.other].expr = kExprDizzy;
      pv_[e.other].exprT = 1.4f;
      pv_[e.other].shake = 0.8f;
      pv_[e.player].expr = kExprHappy;
      pv_[e.player].exprT = 1.4f;
      j.shake.Add(0.25f);
      Wait(1.0f);
      break;
    }
    case Ev::SackEmptied:
      j.pops.Add("SACK EMPTY!", {seat.x, seat.y + 6}, pal::red, false, 1.4f, 0.4f);
      Play(SFX_LOSE_ROUND, 0.6f);
      Wait(0.5f);
      break;
    case Ev::Stash:
      Play(SFX_STASH);
      j.parts.SpriteBurst(seat, 8, spr::COIN, 150, 0.9f);
      j.pops.Add("STASHED x" + Str(e.value), {seat.x, seat.y - 6}, pal::lime, false,
                 1.3f);
      pv_[e.player].expr = kExprHappy;
      pv_[e.player].exprT = 1.6f;
      pv_[e.player].squash.v = -5.0f;
      Wait(0.75f);
      break;
    case Ev::Frozen:
      Play(SFX_FREEZE);
      pv_[e.player].frozen = true;
      j.parts.SpriteBurst(seat, 12, spr::SNOWFLAKE, 120, 1.2f, 40, false);
      j.pops.Add("FROZEN!", {seat.x, seat.y - 8}, pal::sky, true, 1.3f);
      j.Flash(pal::sky, 0.25f);
      Wait(1.1f);
      break;
    case Ev::TripleFlip:
      Play(SFX_TRIPLE);
      j.pops.Add("TRIPLE FLIP!", {seat.x, seat.y - 8}, pal::lilac, true, 1.3f);
      pv_[e.player].shake = 0.6f;
      j.shake.Add(0.25f);
      Wait(1.1f);
      break;
    case Ev::Lullaby:
      Play(SFX_LULLABY);
      j.parts.SpriteBurst(kDialC, 8, spr::NOTE, 70, 1.4f, -30, false);
      j.pops.Add("SHHH... -" + Str(hh::kLullabyLevels), {kDialC.x, kDialC.y - 30},
                 pal::lilac, true, 1.4f);
      Wait(1.1f);
      break;
    case Ev::Blowout:
      Play(SFX_BLOWOUT);
      j.shake.Add(1.0f);
      j.Flash(pal::red, 0.8f);
      j.hitstop = 0.25f;
      blowoutT_ = 3.2f;
      banner_ = "ALARM!! CRANKED TO 11!";
      bannerSub_ = "ANYONE STILL IN THE PANTRY GETS CAUGHT";
      bannerColor_ = pal::red;
      bannerT_ = 2.4f;
      bannerLen_ = 2.4f;
      j.parts.SpriteBurst(kDialC, 20, spr::STAR, 220, 1.4f);
      Wait(2.6f);
      break;
    case Ev::Wiped:
      j.pops.Add("CAUGHT!", {seat.x, seat.y}, pal::red, false, 1.8f, 0.6f);
      j.parts.Smoke(seat, 14, pal::grey);
      pv_[e.player].expr = kExprDizzy;
      pv_[e.player].exprT = 3.0f;
      break;
    case Ev::Reshuffle:
      j.pops.Add("RESHUFFLE", {kDeck.x + 24, kDeck.y + 10}, pal::cream);
      Play(SFX_DEAL);
      Wait(0.4f);
      break;
    case Ev::RoundScore:
    case Ev::GameOver:
      break;
    }
  }
}
