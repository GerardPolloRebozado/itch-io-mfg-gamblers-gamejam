#include "fx/fx.hpp"

#include <algorithm>
#include <random>

#include "gfx/gfx.hpp"

namespace fx {

namespace {
std::mt19937 &Rng() {
  static std::mt19937 r(1234);
  return r;
}
}

float Rand(float a, float b) {
  return std::uniform_real_distribution<float>(a, b)(Rng());
}
int RandInt(int a, int b) {
  return std::uniform_int_distribution<int>(a, b)(Rng());
}

void Particles::Update(float dt) {
  for (auto &p : ps_) {
    p.life -= dt;
    p.vel.y += p.gravity * dt;
    float d = std::exp(-p.drag * dt);
    p.vel.x *= d;
    p.vel.y *= d;
    p.pos.x += p.vel.x * dt;
    p.pos.y += p.vel.y * dt;
  }
  ps_.erase(std::remove_if(ps_.begin(), ps_.end(),
                           [](const Particle &p) { return p.life <= 0; }),
            ps_.end());
}

void Particles::Draw() const {
  for (const auto &p : ps_) {
    float t = p.life / p.maxLife;
    if (p.blink && t < 0.3f && (static_cast<int>(p.life * 30) & 1))
      continue;
    if (p.kind == PKind::Pixel) {
      int s = p.size;
      if (t < 0.4f && s > 1)
        s -= 1;
      DrawRectangle(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), s, s,
                    p.color);
    } else {
      gfx::Sprite(p.src, p.pos.x - p.src.width / 2, p.pos.y - p.src.height / 2,
                  p.color);
    }
  }
}

void Particles::Burst(Vector2 at, int n, Color c, float speed, float life,
                      float gravity, int size) {
  for (int i = 0; i < n; ++i) {
    float a = Rand(0, 6.2832f);
    float s = Rand(speed * 0.3f, speed);
    ps_.push_back({at, {std::cos(a) * s, std::sin(a) * s - speed * 0.4f},
                   Rand(life * 0.5f, life), life, gravity, 2.0f, PKind::Pixel,
                   c, {}, size, true});
  }
}

void Particles::SpriteBurst(Vector2 at, int n, Rectangle src, float speed,
                            float life, float gravity, bool blink) {
  for (int i = 0; i < n; ++i) {
    float a = Rand(3.6f, 5.8f);
    float s = Rand(speed * 0.4f, speed);
    ps_.push_back({at, {std::cos(a) * s, std::sin(a) * s},
                   Rand(life * 0.6f, life), life, gravity, 1.2f, PKind::Sprite,
                   WHITE, src, 1, blink});
  }
}

void Particles::Confetti(Vector2 at, int n) {
  const Color cols[] = {pal::gold, pal::red, pal::sky, pal::lime, pal::pink,
                        pal::lilac, pal::white};
  for (int i = 0; i < n; ++i) {
    float a = Rand(3.5f, 5.9f);
    float s = Rand(60, 220);
    ps_.push_back({at, {std::cos(a) * s, std::sin(a) * s}, Rand(1.2f, 2.6f),
                   2.6f, 120.0f, 1.6f, PKind::Pixel, cols[RandInt(0, 6)], {},
                   RandInt(1, 2), false});
  }
}

void Particles::Smoke(Vector2 at, int n, Color c) {
  for (int i = 0; i < n; ++i) {
    ps_.push_back({{at.x + Rand(-8, 8), at.y + Rand(-4, 4)},
                   {Rand(-20, 20), Rand(-40, -10)}, Rand(0.4f, 0.9f), 0.9f,
                   -10.0f, 2.0f, PKind::Pixel, c, {}, RandInt(2, 3), false});
  }
}

void Popups::Add(std::string text, Vector2 at, Color c, bool huge, float life,
                 float delay) {
  list_.push_back({std::move(text), at, c, life, life, huge, delay});
}

void Popups::Update(float dt) {
  for (auto &p : list_) {
    if (p.delay > 0) {
      p.delay -= dt;
      continue;
    }
    p.life -= dt;
  }
  list_.erase(std::remove_if(list_.begin(), list_.end(),
                             [](const Popup &p) { return p.life <= 0; }),
              list_.end());
}

void Popups::Draw() const {
  for (const auto &p : list_) {
    if (p.delay > 0)
      continue;
    float age = p.maxLife - p.life;
    float t = age / p.maxLife;
    float rise = EaseOutCubic(t) * 14.0f;
    float pop = age < 0.18f ? (1.0f - EaseOutBack(age / 0.18f, 3.0f)) * 8.0f : 0;
    if (p.life < 0.25f && (static_cast<int>(p.life * 30) & 1))
      continue;
    auto f = p.huge ? gfx::Fnt::Huge : gfx::Fnt::Big;
    int w = gfx::TextWidth(p.text, f);
    int x = static_cast<int>(p.pos.x) - w / 2;
    int y = static_cast<int>(p.pos.y - rise + pop);
    gfx::TextOutlined(p.text, x, y, p.color, f);
  }
}

}
