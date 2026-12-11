#pragma once

#include <array>
#include <random>
#include <string>
#include <vector>

#include "app.hpp"
#include "core/rules.hpp"
#include "fx/fx.hpp"

class GameScene : public app::Scene {
public:
  GameScene();
  void Update(float dt) override;
  void Draw() override;
  float MusicIntensity() const override;
  bool MusicBlowout() const override { return blowoutT_ > 0.0f; }

private:
  struct CardVis {
    Vector2 pos{};
    float size = 1.0f;
    bool faceUp = false;
    float flipT = 1.0f;
    bool flipToUp = false;
    float hold = 0.0f;
    float wobble = 0.0f;
    int zone = 0;
    int order = 0;
    bool moving = false;
    Vector2 target{};
    float targetSize = 1.0f;
    bool targetUp = false;
  };
  struct PlayerVis {
    int expr = 0;
    float exprT = 0.0f;
    float blinkT = 2.0f;
    fx::Spring squash;
    float shake = 0.0f;
    bool frozen = false;
    float glow = 0.0f;
    int shownScore = 0;
  };

  void StartGame();
  void Step();
  void Digest();
  void Wait(float s);
  bool HumanActs() const;
  int Human() const { return 0; }

  Rectangle SeatPanel(int p) const;
  Vector2 SeatCenter(int p) const;
  Vector2 CrewSlot(int p, int i, int n) const;
  void ComputeTargets();
  void UpdateCards(float dt);

  void DrawTable();
  void DrawSeat(int p);
  void DrawCards();
  void DrawCard(int id, const CardVis &v, bool lift);
  void DrawDial();
  void DrawInfo();
  void DrawHumanControls();
  void DrawRoundOverlay();
  void DrawGameOver();
  void DrawBanner();
  void DrawBeams();
  std::string CardHelp(int kind) const;

  hh::Engine eng_;
  std::mt19937 aiRng_;
  std::array<CardVis, 80> cards_{};
  std::array<PlayerVis, hh::kPlayers> pv_{};
  float wait_ = 0.0f;
  float think_ = 0.0f;
  float time_ = 0.0f;
  bool fast_ = false;

  fx::Spring needle_;
  float crank_ = 0.0f;
  float crankTarget_ = 0.0f;
  float blowoutT_ = 0.0f;
  int shownMult_ = 1;
  float multPop_ = 0.0f;

  bool roundOverlay_ = false;
  float overlayT_ = 0.0f;
  int rowsSounded_ = 0;
  bool gameOver_ = false;
  std::string banner_;
  std::string bannerSub_;
  float bannerT_ = 0.0f;
  float bannerLen_ = 1.8f;
  Color bannerColor_{255, 255, 255, 255};
  bool showFinal_ = false;
  int hoverCard_ = -1;
  int lastPlacedFor_ = -1;

  enum class Req { None, Flip, Stash, Keep, Swipe, Target, NextRound, Final, Again, Title };
  Req req_ = Req::None;
  int reqArg_ = -1;
};
