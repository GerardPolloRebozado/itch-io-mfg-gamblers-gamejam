#include <raylib-cpp.hpp>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

namespace {

constexpr int kScreenWidth = 1280;
constexpr int kScreenHeight = 720;

void UpdateDrawFrame(raylib::Window &window) {
  window.BeginDrawing();
  window.ClearBackground(raylib::Color::RayWhite());
  const raylib::Text text("Hello World", 60, raylib::Color::DarkGray());
  const int x = (window.GetWidth() - text.Measure()) / 2;
  const int y = (window.GetHeight() - static_cast<int>(text.GetFontSize())) / 2;
  text.Draw(x, y);

  window.DrawFPS(10, 10);
  window.EndDrawing();
}

} // namespace

int main() {
  raylib::Window window(kScreenWidth, kScreenHeight, "Hamster Heist",
                        FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
  raylib::AudioDevice audio;

#if defined(PLATFORM_WEB)
  emscripten_set_main_loop_arg(
      [](void *arg) { UpdateDrawFrame(*static_cast<raylib::Window *>(arg)); },
      &window, 0, 1);
#else
  window.SetTargetFPS(60);
  while (!window.ShouldClose()) { // ESC or the window close button
    UpdateDrawFrame(window);
  }
#endif

  return 0;
}
