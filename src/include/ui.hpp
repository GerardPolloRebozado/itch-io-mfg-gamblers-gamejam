#ifndef UI_HPP_
#define UI_HPP_

#include "constants.hpp"
#include <raylib-cpp.hpp>

inline raylib::Text MakeText(const char *label, float fontSize,
                             const ::Color &color = constants::kTextColor) {
  return raylib::Text(label, fontSize, color, ::GetFontDefault(),
                      constants::kLetterSpacing);
}

inline void DrawCenteredText(const char *label, float fontSize, float y, float windowWidth) {
  const raylib::Text text = MakeText(label, fontSize);
  text.Draw(raylib::Vector2{(windowWidth - text.MeasureEx().x) / 2, y});
}

inline raylib::Rectangle CenteredButton(float y, float windowWidth) {
  return raylib::Rectangle((windowWidth - constants::kButtonWidth) / 2, y,
                           constants::kButtonWidth, constants::kButtonHeight);
}

inline bool DrawButton(const raylib::Rectangle &bounds, const char *label,
                       float fontSize = constants::kLabelFontSize) {
  const bool hovered = bounds.CheckCollision(raylib::Mouse::GetPosition());
  bounds.Draw(hovered ? constants::kButtonHoverColor : constants::kButtonColor);

  const raylib::Text text = MakeText(label, fontSize);
  text.Draw(raylib::Vector2{bounds.x + (bounds.width - text.MeasureEx().x) / 2,
                            bounds.y + (bounds.height - text.GetFontSize()) / 2});

  return hovered && raylib::Mouse::IsButtonPressed(MOUSE_LEFT_BUTTON);
}

#endif
