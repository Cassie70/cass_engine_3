module;
#include <cstddef>

export module cass.engine.input.mouse;

export namespace cass::engine {

/// Mouse button, independent of the windowing backend.
enum class Mouse {
  Left,
  Right,
  Middle,
  Button4,
  Button5,
  Button6,
  Button7,
  Button8,
};

inline constexpr std::size_t mouseButtonCount =
  static_cast<std::size_t>(Mouse::Button8) + 1;

} // namespace cass::engine
