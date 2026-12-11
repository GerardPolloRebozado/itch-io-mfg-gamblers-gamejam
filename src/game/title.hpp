#pragma once

#include <array>

#include "app.hpp"
#include "fx/fx.hpp"

class TitleScene : public app::Scene {
public:
  TitleScene();
  void Update(float dt) override;
  void Draw() override;

private:
  struct Walker {
    float x;
    float hop = 0.0f;
    float y = 0.0f;
    float happyT = 0.0f;
    float blinkT = 1.0f;
    bool hovered = false;
  };
  void DrawHowTo();

  float t_ = 0.0f;
  std::array<Walker, 11> parade_{};
  bool howTo_ = false;
  float howToT_ = 0.0f;
  bool start_ = false;
};
