#include "game/title.hpp"

#include <cmath>
#include <string>

#include "core/rules.hpp"
#include "gfx/gfx.hpp"

using namespace gfx;

namespace {
constexpr float kParadeY = 251.0f;
}

TitleScene::TitleScene() {
  for (int i = 0; i < 11; ++i) {
    parade_[i].x = 26.0f + i * 41.0f;
    parade_[i].blinkT = fx::Rand(0.5f, 4.0f);
  }
}

void TitleScene::Update(float dt) {
  t_ += dt;
  app::J().alarm = 0.0f;
  app::J().aberration = 0.0f;
  if (howTo_)
    howToT_ += dt;
  for (int i = 0; i < 11; ++i) {
    auto &w = parade_[i];
    Rectangle r{w.x - 16, kParadeY - 32 + w.y, 32, 32};
    bool hv = !howTo_ && Hover(r);
    if (hv) {
      SetWantsHand(true);
      if (ClickedAnywhere() || !w.hovered) {
        if (w.y >= 0.0f) {
          w.hop = -150.0f;
          Play(SFX_SQUEAK, 0.7f, 1.5f - i * 0.07f);
        }
        w.happyT = 0.8f;
      }
    }
    w.hovered = hv;
    w.hop += 600.0f * dt;
    w.y += w.hop * dt;
    if (w.y > 0) {
      w.y = 0;
      w.hop = 0;
    }
    w.happyT = std::fmax(0.0f, w.happyT - dt);
    w.blinkT -= dt;
    if (w.blinkT < -0.12f)
      w.blinkT = fx::Rand(1.5f, 5.0f);
  }
  if (fx::RandInt(0, 20) == 0) {
    app::J().parts.Add({{fx::Rand(20, 460), -6}, {fx::Rand(-10, 10), fx::Rand(20, 50)},
                        4.0f, 4.0f, 60.0f, 0.2f, fx::PKind::Sprite, WHITE, spr::COIN, 1,
                        false});
  }
  if (start_)
    app::SwitchTo(app::SceneId::Game);
}

void TitleScene::Draw() {
  DrawTexture(TableTex(), 0, 0, WHITE);
  const Vector2 o{240, 70};
  for (int b = 0; b < 2; ++b) {
    float a = t_ * 0.8f + b * 3.14159f;
    Vector2 p1{o.x + std::cos(a - 0.25f) * 500, o.y + std::sin(a - 0.25f) * 300};
    Vector2 p2{o.x + std::cos(a + 0.25f) * 500, o.y + std::sin(a + 0.25f) * 300};
    DrawTriangle(o, p2, p1, Fade(pal::red, 0.1f));
    DrawTriangle(o, p1, p2, Fade(pal::red, 0.1f));
  }

  float in = fx::EaseOutBack(std::fmin(1.0f, t_ / 0.7f), 2.2f);
  float ly = -90.0f + (22.0f - -90.0f) * in + std::sin(t_ * 2.0f) * 2.0f;
  Sprite(spr::LOGO, 240 - spr::LOGO.width / 2, ly);
  if (t_ > 0.6f) {
    const char *sub = "CRANKED TO 11!";
    float jitter = std::fmin(1.0f, (t_ - 0.6f) / 3.0f);
    int sx = 240 - TextWidth(sub, Fnt::Huge) / 2 +
             static_cast<int>(std::round(std::sin(t_ * 47.0f) * jitter));
    int sy = static_cast<int>(ly + spr::LOGO.height + 4 +
                              std::round(std::cos(t_ * 39.0f) * jitter));
    Text(sub, sx, sy, pal::red, Fnt::Huge);
  }

  if (!howTo_) {
    float pulse = 0.25f + 0.25f * std::sin(t_ * 5.0f);
    if (Button({176, 150, 128, 26}, "START HEIST", GoldButton(), true, Fnt::Big, pulse))
      start_ = true;
    if (Button({176, 182, 128, 20}, "HOW TO PLAY", PlumButton())) {
      howTo_ = true;
      howToT_ = 0.0f;
    }
  }

  for (int i = 0; i < 11; ++i) {
    const auto &w = parade_[i];
    int expr = w.happyT > 0 ? 3 : (w.blinkT < 0 ? 1 : 0);
    float bob = std::sin(t_ * 4.0f + i * 0.7f);
    float sq = w.y < 0 ? 0.12f : bob * 0.04f;
    DrawEllipse(static_cast<int>(w.x), static_cast<int>(kParadeY), 11, 2, Fade(pal::ink, 0.35f));
    SpriteSquash(spr::HAM[i][expr], w.x, kParadeY + w.y, 1.0f - sq, 1.0f + sq);
  }
  Text("MOUSE ONLY", 14, 12, pal::felt_l, Fnt::Tiny);
  std::string goal = "FIRST TO " + std::to_string(hh::kWinScore) + " WINS";
  Text(goal, 466 - TextWidth(goal, Fnt::Tiny), 12, pal::felt_l, Fnt::Tiny);

  if (howTo_)
    DrawHowTo();
}
