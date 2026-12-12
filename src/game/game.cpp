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
    // HACK(gerard): event log lives behind HH_LOG so it doesn't spam RetroCrow.
    // turn it on when the turn loop acts up again (it will)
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
      // j.shake.Add(0.9f); // tried this, shook the entire table off screen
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

float GameScene::MusicIntensity() const {
  if (roundOverlay_)
    return 2.0f;
  return std::clamp(needle_.x, 0.0f, 11.0f);
}

void GameScene::Draw() {
  DrawTable();
  DrawBeams();
  for (int p = 0; p < hh::kPlayers; ++p)
    DrawSeat(p);
  DrawDial();
  DrawCards();
  DrawInfo();
  DrawHumanControls();
  DrawBanner();
  if (roundOverlay_) {
    if (eng_.phase() == Phase::GameOver && showFinal_)
      DrawGameOver();
    else
      DrawRoundOverlay();
  }
}

void GameScene::DrawTable() {
  DrawTexture(TableTex(), 0, 0, WHITE);
  Text("DECK " + Str(static_cast<int>(eng_.deck().size())), static_cast<int>(kDeck.x) + 2,
       static_cast<int>(kDeck.y) + 69, pal::tan, Fnt::Tiny);
  RectLines(static_cast<int>(kReveal.x) - 1, static_cast<int>(kReveal.y) - 1, 50, 66,
            pal::felt_l);
  RectLines(static_cast<int>(kDiscard.x) - 1, static_cast<int>(kDiscard.y) - 1, 50, 66,
            pal::felt_l);
  if (eng_.discard().empty())
    TextCentered("DISCARD", static_cast<int>(kDiscard.x) + 24,
                 static_cast<int>(kDiscard.y) + 29, pal::felt_l, Fnt::Tiny, false);
  if (eng_.revealed() < 0)
    TextCentered("FLIP!", static_cast<int>(kReveal.x) + 24,
                 static_cast<int>(kReveal.y) + 29, pal::felt_l, Fnt::Tiny, false);
}

void GameScene::DrawBeams() {
  const float lvl = std::clamp(needle_.x, 0.0f, 11.0f);
  if (lvl < 7.0f && blowoutT_ <= 0)
    return;
  const Vector2 o{kDialC.x, kDialC.y - kDialR - 6};
  const float speed = blowoutT_ > 0 ? 9.0f : 1.0f + (lvl - 7.0f) * 0.9f;
  const float alpha = blowoutT_ > 0 ? 0.32f : 0.08f + (lvl - 7.0f) * 0.04f;
  const float len = 600.0f;
  for (int b = 0; b < 2; ++b) {
    float a = time_ * speed + b * kPi;
    float w = 0.22f;
    Vector2 p1{o.x + std::cos(a - w) * len, o.y + std::sin(a - w) * len * 0.6f};
    Vector2 p2{o.x + std::cos(a + w) * len, o.y + std::sin(a + w) * len * 0.6f};
    DrawTriangle(o, p2, p1, Fade(pal::red, alpha));
    DrawTriangle(o, p1, p2, Fade(pal::red, alpha));
  }
}

void GameScene::DrawSeat(int p) {
  const auto &pl = eng_.player(p);
  auto &v = pv_[p];
  Rectangle r = SeatPanel(p);
  const bool isTurn = (eng_.phase() == Phase::Turn || eng_.phase() == Phase::ForcedFlip ||
                       eng_.phase() == Phase::ChooseSwipe ||
                       eng_.phase() == Phase::ChooseTarget || eng_.phase() == Phase::Reveal) &&
                      eng_.actor() == p && !roundOverlay_;
  bool targetable = false;
  if (HumanActs() && wait_ <= 0 && !roundOverlay_) {
    if (eng_.phase() == Phase::ChooseTarget)
      targetable = std::find(eng_.targetOptions().begin(), eng_.targetOptions().end(),
                             p) != eng_.targetOptions().end();
    if (eng_.phase() == Phase::ChooseSwipe)
      targetable = std::find(eng_.swipeOptions().begin(), eng_.swipeOptions().end(),
                             p) != eng_.swipeOptions().end();
  }
  float shake = v.shake > 0 ? std::sin(time_ * 70.0f) * v.shake * 2.0f : 0.0f;
  r.x += std::round(shake);

  Color base = pal::plum, light = pal::mauve, dark = pal::night;
  if (pl.state == PState::Busted || pl.state == PState::Wiped) {
    base = pal::night;
    light = pal::plum;
    dark = pal::ink;
  } else if (v.frozen) {
    base = pal::blue_d;
    light = pal::blue;
    dark = pal::ink;
  }
  if (targetable && Hover(r)) {
    base = Lerp(base, pal::gold_d, 0.5f);
    SetWantsHand(true);
  }
  Panel(r, base, light, dark);
  if (isTurn || targetable) {
    float pulse = 0.5f + 0.5f * std::sin(time_ * 8.0f);
    Color g = targetable ? Lerp(pal::gold, pal::white, pulse) : Lerp(pal::gold_d, pal::gold_l, pulse);
    RectLines(static_cast<int>(r.x) - 1, static_cast<int>(r.y) - 1,
              static_cast<int>(r.width) + 2, static_cast<int>(r.height) + 2, g);
    if (isTurn && p != 0) {
      int ay = static_cast<int>(r.y + r.height + 2 + std::fabs(std::sin(time_ * 6)) * 3);
      int ax = static_cast<int>(r.x + r.width / 2);
      for (int i = 0; i < 4; ++i)
        Rect(ax - 3 + i, ay + i, 7 - 2 * i, 1, pal::gold_l);
    }
  }
  if (targetable && Clicked(r)) {
    req_ = eng_.phase() == Phase::ChooseTarget ? Req::Target : Req::Swipe;
    reqArg_ = p;
  }

  const int px = static_cast<int>(r.x) + (p == 0 ? 4 : 3);
  const int py = static_cast<int>(r.y) + (p == 0 ? 4 : 3);
  PanelInset({static_cast<float>(px), static_cast<float>(py), 36, 36},
             v.frozen ? pal::sky : pal::cream);
  Rect(px + 1, py + 26, 34, 9, v.frozen ? pal::blue : Lerp(pal::cream, SeatColor(p), 0.35f));
  float sq = std::clamp(v.squash.x * 0.05f, -0.25f, 0.25f);
  float bob = (pl.state == PState::Active) ? std::sin(time_ * 3.0f + p) * 0.6f : 0.0f;
  SpriteSquash(spr::BOSS[pl.boss][v.expr], px + 18, py + 35 + bob, 1.0f - sq, 1.0f + sq,
               v.frozen ? Color{170, 210, 255, 255} : WHITE);
  if (v.frozen) {
    Sprite(spr::SNOWFLAKE, px + 2, py + 2);
    Sprite(spr::SNOWFLAKE, px + 28, py + 10);
  }
  if (pl.state == PState::Busted || pl.state == PState::Wiped) {
    for (int i = 0; i < 2; ++i) {
      float a = time_ * 4.0f + i * kPi;
      Sprite(spr::STAR, px + 15 + std::cos(a) * 10, py + 4 + std::sin(a) * 3);
    }
  }

  const int tx = p == 0 ? px : static_cast<int>(r.x) + 41;
  if (p == 0) {
    TextShadow("YOU", px + 9, py + 39, pal::cream, Fnt::Tiny, pal::ink);
    TextOutlined(Str(pl.score), px + 18 - TextWidth(Str(pl.score)) / 2, py + 48, pal::gold_l);
  } else {
    TextShadow(pl.name, tx, static_cast<int>(r.y) + 5, pal::cream, Fnt::Big, pal::ink);
    Text(hh::ai::PersonalityName(pl.pers), tx, static_cast<int>(r.y) + 15, pal::lilac,
         Fnt::Tiny);
    Sprite(spr::COIN, tx, static_cast<int>(r.y) + 23);
    TextShadow(Str(pl.score), tx + 12, static_cast<int>(r.y) + 24, pal::gold_l, Fnt::Big,
               pal::ink);
  }

  std::string status;
  Color sc = pal::cream;
  switch (pl.state) {
  case PState::Active:
    status = isTurn ? (eng_.phase() == Phase::ForcedFlip ? "FORCED!" : "FLIPPING")
                    : "IN PANTRY";
    sc = isTurn ? pal::gold_l : pal::grey_l;
    break;
  case PState::Stashed:
    status = (v.frozen ? "FROZEN x" : "STASHED x") + Str(pl.lockedMult);
    sc = v.frozen ? pal::sky : pal::lime;
    break;
  case PState::Busted:
    status = "BUSTED";
    sc = pal::red;
    break;
  case PState::Wiped:
    status = "CAUGHT";
    sc = pal::red;
    break;
  }
  const int loot = eng_.CrewLoot(p);
  if (p != 0) {
    int sx = static_cast<int>(r.x + r.width) - 5 - TextWidth(status, Fnt::Tiny);
    Text(status, sx, static_cast<int>(r.y) + 6, sc, Fnt::Tiny);
    if (pl.state == PState::Stashed)
      Sprite(spr::SACK, r.x + r.width - 28, r.y + 14);
    if (loot > 0 || pl.state == PState::Active) {
      std::string l = "LOOT " + Str(loot);
      Text(l, static_cast<int>(r.x + r.width) - 5 - TextWidth(l, Fnt::Tiny),
           static_cast<int>(r.y) + 38, pal::gold_l, Fnt::Tiny);
    }
  } else {
    int sx = 358 - TextWidth(status, Fnt::Tiny);
    Text(status, sx, 252, sc, Fnt::Tiny);
    if (pl.state == PState::Stashed)
      Sprite(spr::SACK, sx - 26, 236);
  }
}

void GameScene::DrawCards() {
  std::vector<int> ids;
  for (int i = 0; i < eng_.cardCount(); ++i)
    ids.push_back(i);
  std::stable_sort(ids.begin(), ids.end(), [&](int a, int b) {
    const auto &A = cards_[a], &B = cards_[b];
    if (A.moving != B.moving)
      return !A.moving;
    if (A.zone != B.zone)
      return A.zone < B.zone;
    return A.order < B.order;
  });
  hoverCard_ = -1;
  int liftId = -1;
  for (int id : ids) {
    const auto &v = cards_[id];
    if (!v.faceUp || v.zone == 0)
      continue;
    float w = Lerpf(20, 48, v.size), h = Lerpf(26, 64, v.size);
    if (Hover({v.pos.x, v.pos.y, w, h}))
      hoverCard_ = id;
  }
  if (hoverCard_ >= 0 && cards_[hoverCard_].zone == 3)
    liftId = hoverCard_;

  const int rk = eng_.revealed() >= 0 ? eng_.kindOf(eng_.revealed()) : -1;
  const bool swipeMode = eng_.phase() == Phase::ChooseSwipe;
  for (int id : ids) {
    const auto &v = cards_[id];
    DrawCard(id, v, id == liftId);
    if (swipeMode && v.zone == 2 && eng_.kindOf(id) == rk) {
      float pulse = 0.5f + 0.5f * std::sin(time_ * 10.0f);
      float w = Lerpf(20, 48, v.size), h = Lerpf(26, 64, v.size);
      RectLines(static_cast<int>(v.pos.x) - 1, static_cast<int>(v.pos.y) - 1,
                static_cast<int>(w) + 2, static_cast<int>(h) + 2,
                Lerp(pal::orange, pal::gold_l, pulse));
    }
  }
}

void GameScene::DrawCard(int id, const CardVis &v, bool lift) {
  const int kind = eng_.kindOf(id);
  float w = Lerpf(20, 48, v.size), h = Lerpf(26, 64, v.size);
  float sx = v.flipT < 1.0f ? std::fabs(std::cos(v.flipT * kPi)) : 1.0f;
  float dw = std::max(1.0f, std::round(w * sx));
  float x = v.pos.x + (w - dw) / 2;
  float y = v.pos.y - (lift ? 6.0f : 0.0f);
  if (v.wobble > 0)
    x += std::round(std::sin(time_ * 60.0f + id) * 2.0f * v.wobble);
  float so = v.moving ? 4.0f : 1.0f;
  DrawRectangle(static_cast<int>(x + so), static_cast<int>(y + so + 1), static_cast<int>(dw),
                static_cast<int>(h) - 1, Fade(pal::ink, 0.45f));
  const bool full = v.size > 0.5f;
  Rectangle src = v.faceUp ? (full ? spr::CARD[kind] : spr::MINI[kind])
                           : (full ? spr::CARD_BACK : spr::MINI_BACK);
  SpriteScaled(src, {x, y, dw, h});
}

void GameScene::DrawDial() {
  const Vector2 c = kDialC;
  const float R = kDialR;
  const float lvl = std::clamp(needle_.x, -0.3f, 11.3f);
  auto ang = [](float L) { return (135.0f + L / 11.0f * 270.0f); };
  float shake = blowoutT_ > 0 ? std::sin(time_ * 50.0f) * 1.5f : (lvl > 9.5f ? std::sin(time_ * 40.0f) * 0.6f : 0.0f);
  Vector2 cc{std::round(c.x + shake), c.y};

  {
    Vector2 axle{cc.x + R + 6, cc.y + 18};
    DrawRectangle(static_cast<int>(cc.x + R - 2), static_cast<int>(axle.y) - 3, 10, 6, pal::ink);
    DrawRectangle(static_cast<int>(cc.x + R - 2), static_cast<int>(axle.y) - 2, 9, 4, pal::grey);
    float a = crank_;
    Vector2 knob{axle.x + std::cos(a) * 11.0f, axle.y + std::sin(a) * 11.0f};
    DrawLineEx(axle, knob, 4.0f, pal::ink);
    DrawLineEx(axle, knob, 2.0f, pal::grey_l);
    DrawCircleV(axle, 4.0f, pal::ink);
    DrawCircleV(axle, 3.0f, pal::grey);
    DrawCircleV(knob, 4.0f, pal::ink);
    DrawCircleV(knob, 3.0f, pal::red);
    DrawRectangle(static_cast<int>(knob.x) - 1, static_cast<int>(knob.y) - 2, 1, 1, pal::orange);
  }

  DrawCircleV(cc, R + 5, pal::ink);
  DrawCircleV(cc, R + 4, pal::grey_d);
  DrawCircleV({cc.x - 1, cc.y - 1}, R + 2, pal::grey);
  DrawCircleV(cc, R + 1, pal::ink);
  DrawCircleV(cc, R, pal::cream);
  DrawCircleV({cc.x + 2, cc.y + 3}, R - 4, pal::white);
  DrawCircleV({cc.x, cc.y}, R - 3, pal::cream);

  struct Zone {
    float a, b;
    Color c;
  };
  const Zone zones[] = {{0, 3.5f, pal::green},
                        {3.5f, 6.5f, pal::gold},
                        {6.5f, 10.5f, pal::orange},
                        {10.5f, 11.0f, pal::red}};
  for (const auto &z : zones)
    DrawRing(cc, R - 8, R - 2, ang(z.a), ang(z.b), 24, z.c);
  DrawRing(cc, R - 9, R - 8, ang(0), ang(11), 48, pal::ink);
  for (int L = 0; L <= 11; ++L) {
    float a = ang(static_cast<float>(L)) * kPi / 180.0f;
    Vector2 p1{cc.x + std::cos(a) * (R - 9), cc.y + std::sin(a) * (R - 9)};
    Vector2 p2{cc.x + std::cos(a) * (R - 2), cc.y + std::sin(a) * (R - 2)};
    DrawLineV(p1, p2, pal::ink);
    std::string s = Str(L);
    Vector2 tp{cc.x + std::cos(a) * (R - 15), cc.y + std::sin(a) * (R - 15)};
    Color col = L == 11 ? pal::red : (static_cast<int>(lvl + 0.5f) == L ? pal::ink : pal::mauve);
    if (L == 11 && (lvl > 9.5f) && (static_cast<int>(time_ * 8) & 1))
      col = pal::red_d;
    Text(s, static_cast<int>(tp.x) - TextWidth(s, Fnt::Tiny) / 2, static_cast<int>(tp.y) - 2,
         col, Fnt::Tiny);
  }
  int mult = eng_.multiplier();
  std::string ms = "x" + Str(mult);
  float pop = fx::EaseOutBack(1.0f - multPop_) ;
  int my = static_cast<int>(cc.y + 16 - (multPop_ > 0 ? (1.0f - pop) * 6.0f : 0.0f));
  Rectangle win{cc.x - 14, static_cast<float>(my) - 2, 28, 21};
  PanelInset(win, pal::night);
  Text(ms, static_cast<int>(cc.x) - TextWidth(ms, Fnt::Huge) / 2, my + 1,
       mult == 1 ? pal::lime : (mult == 2 ? pal::gold : pal::orange), Fnt::Huge);
  Text("ALARM", static_cast<int>(cc.x) - TextWidth("ALARM", Fnt::Tiny) / 2,
       static_cast<int>(cc.y) - 16, pal::mauve, Fnt::Tiny);

  float a = ang(lvl) * kPi / 180.0f;
  Vector2 tip{cc.x + std::cos(a) * (R - 6), cc.y + std::sin(a) * (R - 6)};
  Vector2 tail{cc.x - std::cos(a) * 6, cc.y - std::sin(a) * 6};
  DrawLineEx({tail.x + 1, tail.y + 1}, {tip.x + 1, tip.y + 1}, 3.0f, Fade(pal::ink, 0.4f));
  DrawLineEx(tail, tip, 3.0f, pal::ink);
  DrawLineEx(tail, tip, 1.0f, pal::red);
  DrawCircleV(cc, 4.0f, pal::ink);
  DrawCircleV(cc, 3.0f, pal::red);
  DrawRectangle(static_cast<int>(cc.x) - 1, static_cast<int>(cc.y) - 2, 1, 1, pal::orange);

  const bool on = (lvl >= 6.5f && (static_cast<int>(time_ * (2 + lvl)) & 1)) || blowoutT_ > 0;
  Sprite(on ? spr::BEACON_ON : spr::BEACON, cc.x - 8, cc.y - R - 15);
}

void GameScene::DrawInfo() {
  PanelInset(kInfo, pal::night);
  const int x = static_cast<int>(kInfo.x) + 5;
  int y = static_cast<int>(kInfo.y) + 4;
  Text("HEIST #" + Str(eng_.round()), x, y, pal::lilac, Fnt::Tiny);
  std::string goal = "GOAL " + Str(hh::kWinScore);
  Text(goal, static_cast<int>(kInfo.x + kInfo.width) - 5 - TextWidth(goal, Fnt::Tiny), y,
       pal::gold, Fnt::Tiny);
  y += 9;
  Rect(x, y, static_cast<int>(kInfo.width) - 10, 1, pal::plum);
  y += 4;

  const auto &me = eng_.player(Human());
  const Phase ph = eng_.phase();
  const bool mine = eng_.actor() == Human();
  std::string title, body;
  Color tc = pal::cream;
  if (hoverCard_ >= 0) {
    int k = eng_.kindOf(hoverCard_);
    title = hh::IsHamster(k) ? std::string(spr::HAM_NAME[k]) + "  LOOT " + Str(k + 1)
                             : spr::SPECIAL_NAME[k - hh::kFreeze];
    tc = hh::IsHamster(k) ? spr::HAM_COLOR[k][2] : pal::gold_l;
    body = CardHelp(k);
  } else if (roundOverlay_) {
    title = "ROUND OVER";
  } else if (mine && ph == Phase::Turn) {
    title = "YOUR MOVE!";
    tc = pal::gold_l;
    if (eng_.NextFlipBlowsOut())
      body = "DANGER! THE NEXT FLIP SETS OFF THE ALARM. STASH NOW OR LOSE IT ALL!";
    else if (me.crew.empty())
      body = "FLIP A CARD TO START YOUR CREW.";
    else
      body = "FLIP FOR MORE LOOT, OR STASH YOUR CREW TO LOCK IT IN.";
  } else if (mine && ph == Phase::ForcedFlip) {
    title = "TRIPLE FLIP! " + Str(eng_.forcedLeft() + 1) + " LEFT";
    tc = pal::lilac;
    body = "NO CHOICE... HOLD ON TO YOUR WHISKERS!";
  } else if (mine && ph == Phase::ChooseSwipe) {
    title = "SWIPE IT?";
    tc = pal::orange;
    body = "CLICK A GLOWING RIVAL TO STEAL THEIR " +
           std::string(spr::HAM_NAME[eng_.kindOf(eng_.revealed())]) +
           ", OR KEEP THE ONE YOU FLIPPED.";
  } else if (mine && ph == Phase::ChooseTarget) {
    int k = eng_.kindOf(eng_.revealed());
    title = k == hh::kFreeze ? "FREEZE WHO?" : "TRIPLE FLIP WHO?";
    tc = pal::sky;
    body = k == hh::kFreeze ? "CLICK A RIVAL: THEY MUST STASH RIGHT NOW."
                            : "CLICK A RIVAL: THEY MUST FLIP 3 CARDS IN A ROW.";
  } else {
    const auto &a = eng_.player(eng_.actor());
    title = a.name + (ph == Phase::ForcedFlip ? " FLIPS (FORCED)" : " IS UP");
    tc = SeatColor(eng_.actor());
    if (me.state == PState::Stashed)
      body = "YOUR SACK IS SAFE x" + Str(me.lockedMult) +
             "... UNLESS SOMEONE SWIPES FROM IT!";
    else if (me.state == PState::Busted)
      body = "YOU BUSTED. WATCH THE OTHERS SWEAT.";
    else
      body = "WAIT FOR YOUR TURN...";
  }
  TextShadow(title, x, y, tc, Fnt::Big, pal::ink);
  y += 11;
  TextWrapped(body, x, y, static_cast<int>(kInfo.width) - 10, pal::grey_l, Fnt::Tiny, 2);

  if (me.state == PState::Active && hoverCard_ < 0 && !roundOverlay_) {
    int ry = static_cast<int>(kInfo.y + kInfo.height) - 22;
    float risk = eng_.BustChance(Human());
    bool spare = eng_.HasKind(Human(), hh::kSpare);
    std::string rs = "BUST RISK " + Str(static_cast<int>(risk * 100 + 0.5f)) + "%";
    if (spare)
      rs += " (SPARE!)";
    Text(rs, x, ry, risk > 0.3f ? pal::orange : pal::grey_l, Fnt::Tiny);
    int bw = 70;
    Rect(x, ry + 7, bw, 4, pal::ink);
    Rect(x + 1, ry + 8, static_cast<int>((bw - 2) * std::min(1.0f, risk)), 2,
         risk > 0.3f ? pal::red : pal::lime);
    std::string lv = "CREW " + Str(eng_.CrewLoot(Human())) + " x" + Str(eng_.multiplier());
    Text(lv, x + 80, ry, pal::gold_l, Fnt::Tiny);
  }

  Rectangle fastR{kInfo.x + kInfo.width - 40, kInfo.y + kInfo.height - 12, 17, 10};
  Rectangle muteR{kInfo.x + kInfo.width - 21, kInfo.y + kInfo.height - 12, 17, 10};
  for (int i = 0; i < 2; ++i) {
    Rectangle r = i == 0 ? fastR : muteR;
    bool on = i == 0 ? fast_ : !Muted();
    bool hv = Hover(r);
    if (hv)
      SetWantsHand(true);
    Rect(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width),
         static_cast<int>(r.height), hv ? pal::mauve : (on ? pal::plum : pal::ink));
    Rectangle icon = i == 0 ? spr::ICON_FAST : (Muted() ? spr::ICON_MUTE : spr::ICON_SOUND);
    Sprite(icon, r.x + 4, r.y + 1, on ? pal::gold_l : pal::grey);
    if (hv && ClickedAnywhere()) {
      Play(SFX_CLICK);
      if (i == 0)
        fast_ = !fast_;
      else
        SetMuted(!Muted());
    }
  }
}

std::string GameScene::CardHelp(int k) const {
  switch (k) {
  case hh::kFreeze:
    return "PICK A RIVAL STILL FLIPPING: THEY MUST STASH IMMEDIATELY.";
  case hh::kTriple:
    return "PICK A RIVAL: THEY MUST FLIP 3 CARDS IN A ROW. CHAOS!";
  case hh::kSpare:
    return "SITS IN YOUR CREW. ABSORBS ONE DUPLICATE SO YOU DON'T BUST.";
  case hh::kLullaby:
    return "SHHH... LOWERS THE ALARM BY 2.";
  default:
    break;
  }
  return "TWO OF THE SAME HAMSTER BUMP INTO EACH OTHER: BUST! 5 COPIES IN THE DECK.";
}

void GameScene::DrawHumanControls() {
  if (roundOverlay_)
    return;
  const Phase ph = eng_.phase();
  const bool mine = HumanActs() && wait_ <= 0.0f;
  const auto &me = eng_.player(Human());
  if (ph == Phase::ChooseSwipe && mine) {
    Button(kFlipBtn, "SWIPE?", RedButton(), false, Fnt::Huge);
    if (Button(kStashBtn, "KEEP IT", GreenButton(), true))
      req_ = Req::Keep;
    return;
  }
  const bool canFlip = mine && ph == Phase::Turn;
  const bool canStash = canFlip && eng_.CanStash(Human());
  float pulse = canFlip ? 0.25f + 0.25f * std::sin(time_ * 6.0f) : 0.0f;
  std::string flipLabel = eng_.NextFlipBlowsOut() && canFlip ? "FLIP?!" : "FLIP";
  Rectangle deckR{kDeck.x, kDeck.y - 8, 48, 72};
  if (canFlip && Hover(deckR)) {
    SetWantsHand(true);
    RectLines(static_cast<int>(kDeck.x) - 2, static_cast<int>(kDeck.y) - 10, 52, 76,
              Lerp(pal::gold_d, pal::gold_l, 0.5f + 0.5f * std::sin(time_ * 8.0f)));
    if (ClickedAnywhere()) {
      Play(SFX_CLICK);
      req_ = Req::Flip;
    }
  }
  if (Button(kFlipBtn, flipLabel, eng_.NextFlipBlowsOut() ? RedButton() : GoldButton(),
             canFlip, Fnt::Huge, pulse))
    req_ = Req::Flip;
  std::string st = me.state == PState::Stashed ? "STASHED" : "STASH x" + Str(eng_.multiplier());
  if (Button(kStashBtn, st, GreenButton(), canStash, Fnt::Big))
    req_ = Req::Stash;
}

void GameScene::DrawBanner() {
  if (bannerT_ <= 0)
    return;
  float t = bannerLen_ - bannerT_;
  float x;
  if (t < 0.4f)
    x = Lerpf(-200, 240, fx::EaseOutBack(t / 0.4f));
  else if (t < bannerLen_ - 0.4f)
    x = 240;
  else
    x = Lerpf(240, 700, fx::EaseOutCubic((t - (bannerLen_ - 0.4f)) / 0.4f));
  int y = 112;
  Rect(0, y - 6, kW, 34, Fade(pal::ink, 0.75f));
  Color edge = bannerColor_.r == pal::red.r ? pal::red_d : pal::gold_d;
  Rect(0, y - 6, kW, 1, edge);
  Rect(0, y + 27, kW, 1, edge);
  int w = TextWidth(banner_, Fnt::Huge);
  Text(banner_, static_cast<int>(x) - w / 2, y - 2, bannerColor_, Fnt::Huge);
  TextCentered(bannerSub_, static_cast<int>(x), y + 17, pal::cream, Fnt::Tiny, false);
}

void GameScene::DrawRoundOverlay() {
  Rect(0, 0, kW, kH, Fade(pal::ink, 0.6f));
  Rectangle r{100, 30, 280, 210};
  float in = fx::EaseOutBack(std::min(1.0f, overlayT_ / 0.35f));
  r.y = Lerpf(-220, 30, in);
  Panel(r, pal::plum, pal::mauve, pal::night);
  const int x0 = static_cast<int>(r.x), y0 = static_cast<int>(r.y);
  std::string title = "HEIST #" + Str(eng_.round()) + " HAUL";
  Text(title, x0 + 140 - TextWidth(title, Fnt::Huge) / 2, y0 + 7, pal::gold_l, Fnt::Huge);

  int leader = 0;
  for (int p = 1; p < hh::kPlayers; ++p)
    if (eng_.player(p).score > eng_.player(leader).score)
      leader = p;
  for (int p = 0; p < hh::kPlayers; ++p) {
    float appear = overlayT_ - 0.45f - p * 0.3f;
    if (appear < 0)
      continue;
    if (p >= rowsSounded_) {
      rowsSounded_ = p + 1;
      Play(SFX_COIN, 0.7f, 1.0f + p * 0.08f);
    }
    const auto &pl = eng_.player(p);
    int y = y0 + 30 + p * 38;
    int slide = static_cast<int>((1.0f - fx::EaseOutCubic(appear / 0.25f)) * 30);
    Rectangle row{static_cast<float>(x0 + 8 + slide), static_cast<float>(y), 264, 34};
    PanelInset(row, pal::night);
    int rx = static_cast<int>(row.x);
    int expr = pl.lastRoundScore > 0 ? kExprHappy : (pl.state == PState::Stashed ? 0 : kExprDizzy);
    Sprite(spr::BOSS[pl.boss][expr], rx + 2, y + 1);
    if (p == leader && pl.score > 0)
      Sprite(spr::STAR, rx + 1, y + 1);
    TextShadow(pl.name, rx + 38, y + 5, pal::cream, Fnt::Big, pal::ink);
    std::string detail;
    switch (pl.state) {
    case PState::Stashed:
      detail = "SACK " + Str(eng_.CrewLoot(p)) + " x" + Str(pl.lockedMult);
      if (pl.lastFullHeist)
        detail += " +" + Str(hh::kFullHeistBonus) + " FULL HEIST!";
      if (eng_.CrewLoot(p) == 0)
        detail = "EMPTY SACK...";
      break;
    case PState::Busted: detail = "BUSTED - NOTHING"; break;
    case PState::Wiped: detail = "CAUGHT BY THE ALARM!"; break;
    default: detail = "-"; break;
    }
    Text(detail, rx + 38, y + 16, pl.lastFullHeist ? pal::gold_l : pal::grey_l, Fnt::Tiny);
    std::string pts = "+" + Str(pl.lastRoundScore);
    Text(pts, rx + 200 - TextWidth(pts, Fnt::Big), y + 5,
         pl.lastRoundScore > 0 ? pal::lime : pal::grey, Fnt::Big);
    std::string tot = Str(pl.score);
    TextOutlined(tot, rx + 256 - TextWidth(tot, Fnt::Big), y + 13, pal::gold_l);
    Text("TOTAL", rx + 232, y + 4, pal::mauve, Fnt::Tiny);
    int bw = 58;
    Rect(rx + 200, y + 25, bw, 4, pal::ink);
    Rect(rx + 201, y + 26,
         static_cast<int>((bw - 2) * std::min(1.0f, pl.score / static_cast<float>(hh::kWinScore))),
         2, SeatColor(p));
  }
  if (overlayT_ > 1.8f) {
    const bool over = eng_.phase() == Phase::GameOver;
    if (Button({r.x + 80, r.y + r.height - 26, 120, 20}, over ? "FINAL RESULTS >" : "NEXT HEIST >",
               GoldButton()))
      req_ = over ? Req::Final : Req::NextRound;
  }
}

void GameScene::DrawGameOver() {
  Rect(0, 0, kW, kH, Fade(pal::ink, 0.7f));
  const int w = eng_.winner();
  const bool youWin = w == Human();
  if (!gameOver_) {
    gameOver_ = true;
    Play(youWin ? SFX_FANFARE : SFX_GAMEOVER);
    if (youWin)
      app::J().parts.Confetti({240, 60}, 120);
  }
  if (youWin && static_cast<int>(overlayT_ * 10) % 7 == 0 && overlayT_ < 6.0f)
    app::J().parts.Confetti({fx::Rand(80, 400), 0}, 3);
  Rectangle r{110, 24, 260, 222};
  float in = fx::EaseOutBack(std::min(1.0f, overlayT_ / 0.4f));
  r.y = Lerpf(-240, 24, in);
  Panel(r, youWin ? pal::gold_d : pal::plum, youWin ? pal::gold : pal::mauve, pal::night);
  const int cx = static_cast<int>(r.x + r.width / 2);
  const int y0 = static_cast<int>(r.y);
  std::string t = youWin ? "YOU WIN!" : eng_.player(w).name + " WINS";
  Text(t, cx - TextWidth(t, Fnt::Huge) / 2, y0 + 8, youWin ? pal::gold_l : pal::red, Fnt::Huge);
  TextCentered(youWin ? "THE PANTRY IS YOURS, BOSS." : "THEY GOT THE GOOD SEEDS...", cx, y0 + 28,
               pal::cream, Fnt::Tiny, false);
  float hop = std::fabs(std::sin(overlayT_ * 5.0f)) * 6.0f;
  Rect(cx - 22, y0 + 76, 44, 8, pal::ink);
  Rect(cx - 21, y0 + 77, 42, 6, pal::gold);
  Rect(cx - 21, y0 + 77, 42, 1, pal::gold_l);
  SpriteSquash(spr::BOSS[eng_.player(w).boss][kExprHappy], cx, y0 + 77 - hop, 1, 1);
  Sprite(spr::STAR, cx - 4, y0 + 34 - hop);

  std::array<int, hh::kPlayers> order{0, 1, 2, 3};
  std::sort(order.begin(), order.end(),
            [&](int a, int b) { return eng_.player(a).score > eng_.player(b).score; });
  for (int i = 0; i < hh::kPlayers; ++i) {
    const auto &pl = eng_.player(order[i]);
    int y = y0 + 92 + i * 16;
    PanelInset({r.x + 30, static_cast<float>(y), 200, 14}, pal::night);
    Text(Str(i + 1) + ".", static_cast<int>(r.x) + 35, y + 4, pal::mauve, Fnt::Tiny);
    TextShadow(pl.name, static_cast<int>(r.x) + 48, y + 3, i == 0 ? pal::gold_l : pal::cream,
               Fnt::Big, pal::ink);
    std::string s = Str(pl.score);
    Text(s, static_cast<int>(r.x) + 224 - TextWidth(s, Fnt::Big), y + 3, pal::gold_l,
         Fnt::Big);
  }
  if (overlayT_ > 1.0f) {
    if (Button({r.x + 20, r.y + r.height - 32, 104, 22}, "PLAY AGAIN", GoldButton()))
      req_ = Req::Again;
    if (Button({r.x + 136, r.y + r.height - 32, 104, 22}, "TITLE", PlumButton()))
      req_ = Req::Title;
  }
}
