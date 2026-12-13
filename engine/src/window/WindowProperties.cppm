module;
#include <string>

export module cass.engine.window.window_properties;

export namespace cass::engine {
struct WindowProperties {
  int width = 1280;
  int height = 720;
  std::string title = "Cass Engine";
  bool resizable = true;
};
} // namespace cass::engine
