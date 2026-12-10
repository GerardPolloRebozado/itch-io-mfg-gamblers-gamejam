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

void SetMuted(bool m) { gMuted = m; }
bool Muted() { return gMuted; }

Vector2 Mouse() { return gMouse; }
void SetMouse(Vector2 m) { gMouse = m; }
bool Hover(Rectangle r) { return CheckCollisionPointRec(gMouse, r); }
bool Clicked(Rectangle r) {
  return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && Hover(r);
}
bool ClickedAnywhere() { return IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
void SetWantsHand(bool v) { gWantsHand = v; }
bool WantsHand() { return gWantsHand; }

void Sprite(Rectangle src, float x, float y, Color tint, bool flipX) {
  Rectangle s = src;
  if (flipX)
    s.width = -s.width;
  DrawTextureRec(gAtlas, s, {std::round(x), std::round(y)}, tint);
}

void SpriteSquash(Rectangle src, float cx, float bottom, float sx, float sy,
                  Color tint) {
  float w = std::round(src.width * sx);
  float h = std::round(src.height * sy);
  Rectangle dst{std::round(cx - w / 2), std::round(bottom - h), w, h};
  DrawTexturePro(gAtlas, src, dst, {0, 0}, 0.0f, tint);
}

void SpriteScaled(Rectangle src, Rectangle dst, Color tint) {
  dst.x = std::round(dst.x);
  dst.y = std::round(dst.y);
  dst.width = std::round(dst.width);
  dst.height = std::round(dst.height);
  DrawTexturePro(gAtlas, src, dst, {0, 0}, 0.0f, tint);
}

int TextHeight(Fnt f) {
  return f == Fnt::Tiny ? spr::TINY_H : (f == Fnt::Big ? spr::BIG_H : 17);
}

int TextWidth(std::string_view s, Fnt f) {
  int w = 0;
  for (char ch : s) {
    char c = Normalize(ch, f);
    if (c == ' ') {
      w += SpaceWidth(f);
      continue;
    }
    Glyph g = GlyphOf(f, c);
    if (g.w)
      w += g.w + Advance(f);
  }
  return std::max(0, w - Advance(f));
}

void Text(std::string_view s, int x, int y, Color c, Fnt f) {
  int cx = x;
  const int h = TextHeight(f);
  for (char ch : s) {
    char n = Normalize(ch, f);
    if (n == ' ') {
      cx += SpaceWidth(f);
      continue;
    }
    Glyph g = GlyphOf(f, n);
    if (!g.w)
      continue;
    Rectangle src{static_cast<float>(g.x), static_cast<float>(g.y),
                  static_cast<float>(g.w), static_cast<float>(h)};
    DrawTextureRec(gAtlas, src, {static_cast<float>(cx), static_cast<float>(y)}, c);
    cx += g.w + Advance(f);
  }
}

void TextOutlined(std::string_view s, int x, int y, Color c, Fnt f,
                  Color outline) {
  if (f == Fnt::Huge) {
    Text(s, x, y, c, f);
    return;
  }
  for (int oy = -1; oy <= 1; ++oy)
    for (int ox = -1; ox <= 1; ++ox)
      if (ox || oy)
        Text(s, x + ox, y + oy, outline, f);
  Text(s, x, y + 2, outline, f);
  Text(s, x, y, c, f);
}

void TextShadow(std::string_view s, int x, int y, Color c, Fnt f,
                Color shadow) {
  Text(s, x, y + 1, shadow, f);
  Text(s, x, y, c, f);
}

void TextCentered(std::string_view s, int cx, int y, Color c, Fnt f,
                  bool outlined) {
  int x = cx - TextWidth(s, f) / 2;
  if (outlined)
    TextOutlined(s, x, y, c, f);
  else
    Text(s, x, y, c, f);
}

int TextWrapped(std::string_view s, int x, int y, int width, Color c, Fnt f,
                int lineGap) {
  std::string line;
  std::string word;
  int lines = 0;
  const int lh = TextHeight(f) + lineGap;
  auto flush = [&]() {
    Text(line, x, y + lines * lh, c, f);
    ++lines;
    line.clear();
  };
  std::string str(s);
  str.push_back(' ');
  for (char ch : str) {
    if (ch == ' ' || ch == '\n') {
      std::string trial = line.empty() ? word : line + " " + word;
      if (TextWidth(trial, f) > width && !line.empty()) {
        flush();
        line = word;
      } else {
        line = trial;
      }
      word.clear();
      if (ch == '\n')
        flush();
    } else {
      word.push_back(ch);
    }
  }
  if (!line.empty())
    flush();
  return lines;
}
}
