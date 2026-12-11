#include "app.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

#include "core/sim.hpp"
#include "game/game.hpp"
#include "game/title.hpp"
#include "gfx/gfx.hpp"

namespace app {

namespace {

#if defined(PLATFORM_WEB)
const char *kPostFs = R"(#version 100
precision mediump float;
varying vec2 fragTexCoord;
varying vec4 fragColor;
uniform sampler2D texture0;
uniform float uTime;
uniform float uAlarm;
uniform float uAberr;
uniform vec4 uFlash;
uniform vec2 uRes;
void main() {
  vec2 uv = fragTexCoord;
  float px = 1.0 / uRes.x;
  vec3 col;
  col.r = texture2D(texture0, uv + vec2(px * uAberr, 0.0)).r;
  col.g = texture2D(texture0, uv).g;
  col.b = texture2D(texture0, uv - vec2(px * uAberr, 0.0)).b;
  float row = fract(uv.y * uRes.y);
  col *= 1.0 - 0.06 * step(0.75, row);
  vec2 d = uv - 0.5;
  float v = dot(d, d);
  col *= 1.0 - v * 0.5;
  float pulse = 0.5 + 0.5 * sin(uTime * (3.0 + uAlarm * 10.0));
  col = mix(col, vec3(0.86, 0.12, 0.16), clamp(v * 2.8, 0.0, 1.0) * uAlarm * pulse * 0.6);
  col = mix(col, uFlash.rgb, uFlash.a);
  gl_FragColor = vec4(col, 1.0);
}
)";
#else
const char *kPostFs = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform float uTime;
uniform float uAlarm;
uniform float uAberr;
uniform vec4 uFlash;
uniform vec2 uRes;
out vec4 finalColor;
void main() {
  vec2 uv = fragTexCoord;
  float px = 1.0 / uRes.x;
  vec3 col;
  col.r = texture(texture0, uv + vec2(px * uAberr, 0.0)).r;
  col.g = texture(texture0, uv).g;
  col.b = texture(texture0, uv - vec2(px * uAberr, 0.0)).b;
  float row = fract(uv.y * uRes.y);
  col *= 1.0 - 0.06 * step(0.75, row);
  vec2 d = uv - 0.5;
  float v = dot(d, d);
  col *= 1.0 - v * 0.5;
  float pulse = 0.5 + 0.5 * sin(uTime * (3.0 + uAlarm * 10.0));
  col = mix(col, vec3(0.86, 0.12, 0.16), clamp(v * 2.8, 0.0, 1.0) * uAlarm * pulse * 0.6);
  col = mix(col, uFlash.rgb, uFlash.a);
  finalColor = vec4(col, 1.0);
}
)";
#endif

struct State {
  RenderTexture2D canvas{};
  Shader post{};
  int locTime = -1, locAlarm = -1, locAberr = -1, locFlash = -1, locRes = -1;
  std::unique_ptr<Scene> scene;
  SceneId pending = SceneId::Title;
  bool hasPending = true;
  Juice juice;
  Options opts;
  float time = 0.0f;
  std::vector<int> shotFrames;
  std::string shotPrefix = "build/shot";
  int frame = 0;
  int quitAfter = -1;
};

State *gS = nullptr;

void ApplySceneSwitch() {
  if (!gS->hasPending)
    return;
  gS->hasPending = false;
  gS->juice.parts.Clear();
  gS->juice.pops.Clear();
  if (gS->pending == SceneId::Title)
    gS->scene = std::make_unique<TitleScene>();
  else
    gS->scene = std::make_unique<GameScene>();
}

void SaveShot(int n) {
  Image img = LoadImageFromTexture(gS->canvas.texture);
  ImageFlipVertical(&img);
  ImageResizeNN(&img, gfx::kW * 2, gfx::kH * 2);
  char path[256];
  std::snprintf(path, sizeof path, "%s_%04d.png", gS->shotPrefix.c_str(), n);
  ExportImage(img, path);
  UnloadImage(img);
}

void Frame() {
  State &s = *gS;
  ApplySceneSwitch();
  float dt = std::min(GetFrameTime(), 1.0f / 20.0f);
  if (!s.shotFrames.empty() || s.quitAfter > 0)
    dt = 1.0f / 60.0f;
  s.time += dt;

  const float sw = static_cast<float>(GetScreenWidth());
  const float sh = static_cast<float>(GetScreenHeight());
  float scale = std::min(sw / gfx::kW, sh / gfx::kH);
  if (scale >= 1.0f)
    scale = std::floor(scale);
  const float dw = gfx::kW * scale, dh = gfx::kH * scale;
  const float ox = std::floor((sw - dw) / 2), oy = std::floor((sh - dh) / 2);
  Vector2 m = GetMousePosition();
  gfx::SetMouse({(m.x - ox) / scale, (m.y - oy) / scale});
  gfx::SetWantsHand(false);

  Juice &j = s.juice;
  float gameDt = dt;
  if (j.hitstop > 0) {
    j.hitstop -= dt;
    gameDt = 0.0f;
  }
  s.scene->Update(gameDt);
  j.shake.Update(dt);
  j.parts.Update(gameDt);
  j.pops.Update(dt);
  j.flash = std::max(0.0f, j.flash - dt * 2.5f);

  gfx::MusicUpdate(dt, s.scene->MusicIntensity(), s.scene->MusicBlowout());

  BeginTextureMode(s.canvas);
  ClearBackground(pal::ink);
  s.scene->Draw();
  j.parts.Draw();
  j.pops.Draw();
  if (s.shotFrames.empty()) {
    Vector2 mm = gfx::Mouse();
    if (gfx::WantsHand())
      gfx::Sprite(spr::CURSOR_PAW, mm.x - 5, mm.y - 2);
    else
      gfx::Sprite(spr::CURSOR, mm.x, mm.y);
  }
  EndTextureMode();

  if (std::find(s.shotFrames.begin(), s.shotFrames.end(), s.frame) !=
      s.shotFrames.end())
    SaveShot(s.frame);

  BeginDrawing();
  ClearBackground(BLACK);
  Vector2 shake = j.shake.Offset();
  const float sx = std::round(shake.x) * scale, sy = std::round(shake.y) * scale;
  float res[2] = {static_cast<float>(gfx::kW), static_cast<float>(gfx::kH)};
  float flash[4] = {j.flashColor.r / 255.0f, j.flashColor.g / 255.0f,
                    j.flashColor.b / 255.0f, j.flash * 0.85f};
  float aberr = j.aberration + j.shake.trauma * 1.5f;
  SetShaderValue(s.post, s.locTime, &s.time, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s.post, s.locAlarm, &j.alarm, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s.post, s.locAberr, &aberr, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s.post, s.locFlash, flash, SHADER_UNIFORM_VEC4);
  SetShaderValue(s.post, s.locRes, res, SHADER_UNIFORM_VEC2);
  BeginShaderMode(s.post);
  DrawTexturePro(s.canvas.texture,
                 {0, 0, static_cast<float>(gfx::kW), -static_cast<float>(gfx::kH)},
                 {ox + sx, oy + sy, dw, dh}, {0, 0}, 0.0f, WHITE);
  EndShaderMode();
  EndDrawing();

  ++s.frame;
}

bool ShouldQuit() {
  if (gS->quitAfter > 0 && gS->frame >= gS->quitAfter)
    return true;
  return WindowShouldClose();
}

}

Juice &J() { return gS->juice; }
const Options &Opts() { return gS->opts; }

void SwitchTo(SceneId id) {
  gS->pending = id;
  gS->hasPending = true;
}
}
