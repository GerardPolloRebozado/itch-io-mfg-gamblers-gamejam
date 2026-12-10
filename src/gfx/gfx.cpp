#include "gfx/gfx.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

namespace gfx {

namespace {

Texture2D gAtlas{};
Texture2D gTable{};
std::array<Sound, SFX_COUNT> gSfx{};
std::array<std::array<Sound, 3>, SFX_COUNT> gAlias{};
std::array<int, SFX_COUNT> gAliasNext{};
std::array<Music, 4> gStems{};
std::array<float, 4> gStemVol{};
bool gMusicLoaded = false;
bool gMuted = false;
float gSyncTimer = 0.0f;
float gPitch = 1.0f;

Vector2 gMouse{};
bool gWantsHand = false;

const char *kSfxNames[SFX_COUNT] = {
    "flip", "place", "squeak", "bust", "swipe", "coin", "stash", "freeze",
    "lullaby", "triple", "spare", "alarm", "crank", "click", "hover", "mult",
    "blowout", "win_round", "lose_round", "fanfare", "gameover", "deal"};
const char *kStemNames[4] = {"bass", "drums", "lead", "arp"};

struct Glyph {
  int x, y, w;
};

Glyph GlyphOf(Fnt f, char ch) {
  int i = static_cast<unsigned char>(ch) - 32;
  if (i < 0 || i >= 96)
    return {0, 0, 0};
  const int(*tbl)[3] = f == Fnt::Tiny  ? spr::TINY_GLYPH
                       : f == Fnt::Big ? spr::BIG_GLYPH
                                        : spr::HUGE_GLYPH;
  return {tbl[i][0], tbl[i][1], tbl[i][2]};
}

char Normalize(char c, Fnt f) {
  if (c >= 'a' && c <= 'z' && c != 'x')
    return static_cast<char>(c - 'a' + 'A');
  if (c == 'X' && f != Fnt::Tiny)
    return c;
  return c;
}

int SpaceWidth(Fnt f) {
  return f == Fnt::Tiny ? 2 : (f == Fnt::Big ? 3 : 6);
}

int Advance(Fnt f) { return f == Fnt::Huge ? -1 : 1; }

}

void LoadAssets() {
  gAtlas = LoadTexture("assets/atlas.png");
  gTable = LoadTexture("assets/table.png");
  SetTextureFilter(gAtlas, TEXTURE_FILTER_POINT);
  SetTextureFilter(gTable, TEXTURE_FILTER_POINT);
  for (int i = 0; i < SFX_COUNT; ++i) {
    char path[128];
    std::snprintf(path, sizeof path, "assets/sfx/%s.wav", kSfxNames[i]);
    gSfx[i] = LoadSound(path);
    for (auto &a : gAlias[i])
      a = LoadSoundAlias(gSfx[i]);
  }
  for (int i = 0; i < 4; ++i) {
    char path[128];
    std::snprintf(path, sizeof path, "assets/music/%s.wav", kStemNames[i]);
    gStems[i] = LoadMusicStream(path);
    gStems[i].looping = true;
    SetMusicVolume(gStems[i], 0.0f);
  }
  gMusicLoaded = IsAudioDeviceReady();
  if (gMusicLoaded)
    for (auto &m : gStems)
      PlayMusicStream(m);
}

void UnloadAssets() {
  for (auto &m : gStems)
    UnloadMusicStream(m);
  for (int i = 0; i < SFX_COUNT; ++i) {
    for (auto &a : gAlias[i])
      UnloadSoundAlias(a);
    UnloadSound(gSfx[i]);
  }
  UnloadTexture(gTable);
  UnloadTexture(gAtlas);
}

const Texture2D &Atlas() { return gAtlas; }
const Texture2D &TableTex() { return gTable; }

void Play(Sfx s, float volume, float pitch) {
  if (gMuted)
    return;
  Sound &snd = gAlias[s][gAliasNext[s]];
  gAliasNext[s] = (gAliasNext[s] + 1) % 3;
  SetSoundVolume(snd, volume);
  SetSoundPitch(snd, pitch);
  PlaySound(snd);
}

void MusicUpdate(float dt, float intensity, bool blowout) {
  if (!gMusicLoaded)
    return;
  std::array<float, 4> target{};
  if (intensity < 0) {
    target = {0.55f, 0.0f, 0.45f, 0.0f};
  } else {
    target[0] = 0.8f;
    target[1] = intensity >= 1.5f ? 0.75f : 0.0f;
    target[2] = intensity >= 3.5f ? 0.6f : 0.0f;
    target[3] = intensity >= 6.5f ? 0.55f : 0.0f;
  }
  if (blowout)
    target = {0.3f, 0.3f, 0.0f, 0.6f};
  float k = 1.0f - std::exp(-dt * 3.0f);
  for (int i = 0; i < 4; ++i) {
    gStemVol[i] += (target[i] - gStemVol[i]) * k;
    SetMusicVolume(gStems[i], gMuted ? 0.0f : gStemVol[i]);
  }
  float pitchTarget = intensity >= 9.5f ? 1.12f : (intensity >= 6.5f ? 1.05f : 1.0f);
  if (blowout)
    pitchTarget = 1.25f;
  if (std::fabs(pitchTarget - gPitch) > 0.001f) {
    gPitch = pitchTarget;
    for (auto &m : gStems)
      SetMusicPitch(m, gPitch);
  }
  for (auto &m : gStems)
    UpdateMusicStream(m);
  gSyncTimer += dt;
  if (gSyncTimer > 1.0f) {
    gSyncTimer = 0.0f;
    float t0 = GetMusicTimePlayed(gStems[0]);
    for (int i = 1; i < 4; ++i)
      if (std::fabs(GetMusicTimePlayed(gStems[i]) - t0) > 0.06f)
        SeekMusicStream(gStems[i], t0);
  }
}
}
