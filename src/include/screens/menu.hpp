#ifndef MENU_SCREEN_HPP_
#define MENU_SCREEN_HPP_

#include "Window.hpp"

enum class MenuAction { kNone, kPlay, kExit };

MenuAction UpdateDrawMenu(raylib::Window &window);

#endif
