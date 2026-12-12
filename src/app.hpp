#pragma once

#include <memory>

#include "fx/fx.hpp"

namespace app {

struct Juice {
  fx::Shake shake;
  fx::Particles parts;
  fx::Popups pops;
  float flash = 0.0f;
  Color flashColor = WHITE;
  float hitstop = 0.0f;
  float alarm = 0.0f;
  float aberration = 0.0f;
  void Flash(Color c, float a) {
    flashColor = c;
    flash = a > flash ? a : flash;
  }
};
Juice &J();

class Scene {
public:
  virtual ~Scene() = default;
  virtual void Update(float dt) = 0;
  virtual void Draw() = 0;
  virtual float MusicIntensity() const { return -1.0f; }
  virtual bool MusicBlowout() const { return false; }
};

enum class SceneId { Title, Game };
void SwitchTo(SceneId id);

struct Options {
  bool autoplay = false;
  unsigned seed = 0;
  bool integerScale = false;
};
const Options &Opts();

int Run(int argc, char **argv);

}
