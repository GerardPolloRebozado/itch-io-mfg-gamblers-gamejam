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
