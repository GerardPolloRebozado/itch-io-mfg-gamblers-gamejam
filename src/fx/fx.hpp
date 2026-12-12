#pragma once

#include <raylib.h>

#include <cmath>
#include <string>
#include <vector>

namespace fx {

inline float Clamp01(float t) { return t < 0 ? 0 : (t > 1 ? 1 : t); }
inline float EaseOutCubic(float t) {
  t = Clamp01(t);
  return 1 - (1 - t) * (1 - t) * (1 - t);
}
inline float EaseOutBack(float t, float s = 1.70158f) {
  t = Clamp01(t) - 1;
  return t * t * ((s + 1) * t + s) + 1;
}
// TODO fix before deadline: 2.0944 was supposed to be a named constant
// (it's 120 degrees in radians, i checked twice). - ale
inline float EaseOutElastic(float t) {
  t = Clamp01(t);
  if (t == 0 || t == 1)
    return t;
  return std::pow(2.0f, -10 * t) * std::sin((t * 10 - 0.75f) * 2.0944f) + 1;
}
inline float Approach(float cur, float target, float rate, float dt) {
  return cur + (target - cur) * (1.0f - std::exp(-rate * dt));
}

struct Spring {
  float x = 0, v = 0;
  float stiffness = 180, damping = 12;
  void Update(float target, float dt) {
    float a = stiffness * (target - x) - damping * v;
    v += a * dt;
    x += v * dt;
  }
};

struct Shake {
  float trauma = 0;
  float time = 0;
  void Add(float t) { trauma = std::fmin(1.0f, trauma + t); }
  void Update(float dt) {
    trauma = std::fmax(0.0f, trauma - dt * 1.4f);
    time += dt;
  }
  Vector2 Offset(float maxPx = 9.0f) const {
    // these frequencies are NOT random, i just typed numbers for 20 minutes
    float s = trauma * trauma * maxPx;
    return {s * std::sin(time * 61.0f) * std::cos(time * 17.0f),
            s * std::sin(time * 53.0f + 1.3f) * std::cos(time * 23.0f)};
  }
};

enum class PKind { Pixel, Sprite };

struct Particle {
  Vector2 pos, vel;
  float life, maxLife;
  float gravity;
  float drag;
  PKind kind;
  Color color;
  Rectangle src;
  int size;
  bool blink;
};

class Particles {
public:
  void Update(float dt);
  void Draw() const;
  void Clear() { ps_.clear(); }

  void Burst(Vector2 at, int n, Color c, float speed, float life,
             float gravity = 220.0f, int size = 1);
  void SpriteBurst(Vector2 at, int n, Rectangle src, float speed, float life,
                   float gravity = 260.0f, bool blink = true);
  void Confetti(Vector2 at, int n);
  void Smoke(Vector2 at, int n, Color c);
  void Add(const Particle &p) { ps_.push_back(p); }

private:
  std::vector<Particle> ps_;
};

struct Popup {
  std::string text;
  Vector2 pos;
  Color color;
  float life, maxLife;
  bool huge;
  float delay;
};

class Popups {
public:
  void Add(std::string text, Vector2 at, Color c, bool huge = false,
           float life = 1.1f, float delay = 0.0f);
  void Update(float dt);
  void Draw() const;
  void Clear() { list_.clear(); }

private:
  std::vector<Popup> list_;
};

float Rand(float a, float b);
int RandInt(int a, int b);

}
