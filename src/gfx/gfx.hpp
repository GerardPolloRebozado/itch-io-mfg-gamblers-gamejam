#pragma once

#include <raylib.h>

#include <string>
#include <string_view>

#include "gen/palette.hpp"
#include "gen/sprites.hpp"

namespace gfx {

inline constexpr int kW = 480;
inline constexpr int kH = 270;

struct Viewport {
  float x = 0, y = 0;
  float w = kW, h = kH;
  float scale = 1;
};
Viewport FitViewport(int screenW, int screenH, bool integerScale);
Vector2 ScreenToCanvas(Vector2 screen, const Viewport &v);

enum Sfx {
  SFX_FLIP, SFX_PLACE, SFX_SQUEAK, SFX_BUST, SFX_SWIPE, SFX_COIN, SFX_STASH,
  SFX_FREEZE, SFX_LULLABY, SFX_TRIPLE, SFX_SPARE, SFX_ALARM, SFX_CRANK,
  SFX_CLICK, SFX_HOVER, SFX_MULT, SFX_BLOWOUT, SFX_WIN_ROUND, SFX_LOSE_ROUND,
  SFX_FANFARE, SFX_GAMEOVER, SFX_DEAL, SFX_COUNT
};

void LoadAssets();
void UnloadAssets();
const Texture2D &Atlas();
const Texture2D &TableTex();
void Play(Sfx s, float volume = 1.0f, float pitch = 1.0f);

void MusicUpdate(float dt, float intensity, bool blowout);
void SetMuted(bool m);
bool Muted();

Vector2 Mouse();
void SetMouse(Vector2 m);
bool Hover(Rectangle r);
bool Clicked(Rectangle r);
bool ClickedAnywhere();
void SetWantsHand(bool v);
bool WantsHand();

void Sprite(Rectangle src, float x, float y, Color tint = WHITE,
            bool flipX = false);
void SpriteSquash(Rectangle src, float cx, float bottom, float sx, float sy,
                  Color tint = WHITE);
void SpriteScaled(Rectangle src, Rectangle dst, Color tint = WHITE);

enum class Fnt { Tiny, Big, Huge };
int TextWidth(std::string_view s, Fnt f = Fnt::Big);
int TextHeight(Fnt f);
void Text(std::string_view s, int x, int y, Color c, Fnt f = Fnt::Big);
void TextOutlined(std::string_view s, int x, int y, Color c,
                  Fnt f = Fnt::Big, Color outline = pal::ink);
void TextShadow(std::string_view s, int x, int y, Color c, Fnt f = Fnt::Big,
                Color shadow = pal::ink);
void TextCentered(std::string_view s, int cx, int y, Color c,
                  Fnt f = Fnt::Big, bool outlined = true);
int TextWrapped(std::string_view s, int x, int y, int width, Color c,
                Fnt f = Fnt::Tiny, int lineGap = 2);

void Rect(int x, int y, int w, int h, Color c);
void RectLines(int x, int y, int w, int h, Color c);
void Panel(Rectangle r, Color base, Color light, Color dark,
           Color border = pal::ink);
void PanelInset(Rectangle r, Color base);

struct ButtonStyle {
  Color base, light, dark, text;
};
ButtonStyle GoldButton();
ButtonStyle GreenButton();
ButtonStyle RedButton();
ButtonStyle PlumButton();
bool Button(Rectangle r, std::string_view label, const ButtonStyle &st,
            bool enabled = true, Fnt f = Fnt::Big, float pulse = 0.0f);

Color Lerp(Color a, Color b, float t);
std::string Upper(std::string_view s);

}
