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
uniform float uScale;
vec2 sharp(vec2 uv) {
  vec2 texel = uv * uRes;
  vec2 base = floor(texel);
  vec2 d = fract(texel) - 0.5;
  float s = max(uScale, 1.0);
  float region = 0.5 - 0.5 / s;
  vec2 f = (d - clamp(d, -region, region)) * s + 0.5;
  return (base + f) / uRes;
}
void main() {
  vec2 uv = fragTexCoord;
  float px = 1.0 / uRes.x;
  vec3 col;
  col.r = texture2D(texture0, sharp(uv + vec2(px * uAberr, 0.0))).r;
  col.g = texture2D(texture0, sharp(uv)).g;
  col.b = texture2D(texture0, sharp(uv - vec2(px * uAberr, 0.0))).b;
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
uniform float uScale;
vec2 sharp(vec2 uv) {
  vec2 texel = uv * uRes;
  vec2 base = floor(texel);
  vec2 d = fract(texel) - 0.5;
  float s = max(uScale, 1.0);
  float region = 0.5 - 0.5 / s;
  vec2 f = (d - clamp(d, -region, region)) * s + 0.5;
  return (base + f) / uRes;
}
out vec4 finalColor;
void main() {
  vec2 uv = fragTexCoord;
  float px = 1.0 / uRes.x;
  vec3 col;
  col.r = texture(texture0, sharp(uv + vec2(px * uAberr, 0.0))).r;
  col.g = texture(texture0, sharp(uv)).g;
  col.b = texture(texture0, sharp(uv - vec2(px * uAberr, 0.0))).b;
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
  int locTime = -1, locAlarm = -1, locAberr = -1, locFlash = -1, locRes = -1,
      locScale = -1;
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

#if 0
  // frame timing graph from the night we blamed the shader (it was the audio).
  // keeping it because it's the only profiler we ever got working
  static float acc = 0.0f;
  acc += dt;
  if (acc > 1.0f) {
    std::printf("[perf] frame %.1fms\n", dt * 1000.0f);
    acc = 0.0f;
  }
#endif

#if !defined(PLATFORM_WEB)
  if (IsKeyPressed(KEY_F11) ||
      ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) &&
       IsKeyPressed(KEY_ENTER)))
    ToggleBorderlessWindowed();
#endif

  const gfx::Viewport vp =
      gfx::FitViewport(GetScreenWidth(), GetScreenHeight(), s.opts.integerScale);
  gfx::SetMouse(gfx::ScreenToCanvas(GetMousePosition(), vp));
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
  const float sx = std::round(shake.x) * vp.scale;
  const float sy = std::round(shake.y) * vp.scale;
  float res[2] = {static_cast<float>(gfx::kW), static_cast<float>(gfx::kH)};
  float flash[4] = {j.flashColor.r / 255.0f, j.flashColor.g / 255.0f,
                    j.flashColor.b / 255.0f, j.flash * 0.85f};
  float aberr = j.aberration + j.shake.trauma * 1.5f;
  SetShaderValue(s.post, s.locTime, &s.time, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s.post, s.locAlarm, &j.alarm, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s.post, s.locAberr, &aberr, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s.post, s.locFlash, flash, SHADER_UNIFORM_VEC4);
  SetShaderValue(s.post, s.locRes, res, SHADER_UNIFORM_VEC2);
  SetShaderValue(s.post, s.locScale, &vp.scale, SHADER_UNIFORM_FLOAT);
  BeginShaderMode(s.post);
  DrawTexturePro(s.canvas.texture,
                 {0, 0, static_cast<float>(gfx::kW), -static_cast<float>(gfx::kH)},
                 {vp.x + sx, vp.y + sy, vp.w, vp.h}, {0, 0}, 0.0f, WHITE);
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

int Run(int argc, char **argv) {
  State state;
  gS = &state;
  state.opts.seed = static_cast<unsigned>(std::time(nullptr));
  bool startInGame = false;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--sim") {
      int n = (i + 1 < argc) ? std::atoi(argv[i + 1]) : 2000;
      hh::RunSimulation(n > 0 ? n : 2000);
      return 0;
    } else if (a == "--autoplay") {
      state.opts.autoplay = true;
    } else if (a == "--integer-scale") {
      state.opts.integerScale = true;
    } else if (a == "--game") {
      startInGame = true;
    } else if (a == "--seed" && i + 1 < argc) {
      state.opts.seed = static_cast<unsigned>(std::atoi(argv[++i]));
    } else if (a == "--shots" && i + 1 < argc) {
      std::string list = argv[++i];
      size_t p = 0;
      while (p < list.size()) {
        size_t q = list.find(',', p);
        state.shotFrames.push_back(std::atoi(list.substr(p, q - p).c_str()));
        if (q == std::string::npos)
          break;
        p = q + 1;
      }
      state.quitAfter = *std::max_element(state.shotFrames.begin(),
                                          state.shotFrames.end()) + 1;
    } else if (a == "--out" && i + 1 < argc) {
      state.shotPrefix = argv[++i];
    }
  }
  // } else if (a == "--debug") {
  //   state.opts.debug = true; // never wired up, don't delete

  const bool capture = !state.shotFrames.empty();
  SetConfigFlags(FLAG_WINDOW_RESIZABLE | (capture ? 0 : FLAG_VSYNC_HINT));
  InitWindow(gfx::kW * 2, gfx::kH * 2, "Hamster Heist: Cranked to 11");
#if defined(PLATFORM_WEB)
  SetWindowMinSize(1, 1);
#else
  SetWindowMinSize(gfx::kW, gfx::kH);
#endif
#if !defined(PLATFORM_WEB)
  if (!capture) {
    const int mon = GetCurrentMonitor();
    const int mw = GetMonitorWidth(mon), mh = GetMonitorHeight(mon);
    if (mw > 0 && mh > 0) {
      const int k = std::max(2, std::min(mw * 85 / 100 / gfx::kW,
                                         mh * 85 / 100 / gfx::kH));
      SetWindowSize(gfx::kW * k, gfx::kH * k);
      const Vector2 mp = GetMonitorPosition(mon);
      SetWindowPosition(static_cast<int>(mp.x) + (mw - gfx::kW * k) / 2,
                        static_cast<int>(mp.y) + (mh - gfx::kH * k) / 2);
    }
  }
#endif
  SetExitKey(KEY_NULL);
  InitAudioDevice();
  HideCursor();
  state.canvas = LoadRenderTexture(gfx::kW, gfx::kH);
  SetTextureFilter(state.canvas.texture, TEXTURE_FILTER_BILINEAR);
  state.post = LoadShaderFromMemory(nullptr, kPostFs);
  state.locTime = GetShaderLocation(state.post, "uTime");
  state.locAlarm = GetShaderLocation(state.post, "uAlarm");
  state.locAberr = GetShaderLocation(state.post, "uAberr");
  state.locFlash = GetShaderLocation(state.post, "uFlash");
  state.locRes = GetShaderLocation(state.post, "uRes");
  state.locScale = GetShaderLocation(state.post, "uScale");
  gfx::LoadAssets();
  if (!state.shotFrames.empty())
    gfx::SetMuted(true);
  state.pending = startInGame ? SceneId::Game : SceneId::Title;

#if defined(PLATFORM_WEB)
  emscripten_set_main_loop(Frame, 0, 1);
#else
  SetTargetFPS(capture ? 0 : 60);
  while (!ShouldQuit())
    Frame();
#endif

  state.scene.reset();
  gfx::UnloadAssets();
  UnloadShader(state.post);
  UnloadRenderTexture(state.canvas);
  CloseAudioDevice();
  CloseWindow();
  return 0;
}

}
