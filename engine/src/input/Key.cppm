module;
#include <cstddef>

export module cass.engine.input.key;

export namespace cass::engine {

/// Physical keyboard key, independent of the windowing backend.
///
/// The numeric values are owned by the engine: they are assigned in declaration
/// order and never derived from GLFW. Translating between this enum and the
/// backend lives in the private window implementation, so swapping or upgrading
/// the backend cannot silently change a public `Key` value.
enum class Key {
  Unknown,
  // Printable
  Space,
  Apostrophe,
  Comma,
  Minus,
  Period,
  Slash,

  Num0,
  Num1,
  Num2,
  Num3,
  Num4,
  Num5,
  Num6,
  Num7,
  Num8,
  Num9,

  Semicolon,
  Equal,

  A,
  B,
  C,
  D,
  E,
  F,
  G,
  H,
  I,
  J,
  K,
  L,
  M,
  N,
  O,
  P,
  Q,
  R,
  S,
  T,
  U,
  V,
  W,
  X,
  Y,
  Z,

  LeftBracket,
  Backslash,
  RightBracket,
  GraveAccent,
  World1,
  World2,

  // Function / control
  Escape,
  Enter,
  Tab,
  Backspace,
  Insert,
  Delete,

  Right,
  Left,
  Down,
  Up,

  PageUp,
  PageDown,
  Home,
  End,

  CapsLock,
  ScrollLock,
  NumLock,
  PrintScreen,
  Pause,

  F1,
  F2,
  F3,
  F4,
  F5,
  F6,
  F7,
  F8,
  F9,
  F10,
  F11,
  F12,
  F13,
  F14,
  F15,
  F16,
  F17,
  F18,
  F19,
  F20,
  F21,
  F22,
  F23,
  F24,
  F25,

  // Keypad
  KP0,
  KP1,
  KP2,
  KP3,
  KP4,
  KP5,
  KP6,
  KP7,
  KP8,
  KP9,

  KPDecimal,
  KPDivide,
  KPMultiply,
  KPSubtract,
  KPAdd,
  KPEnter,
  KPEqual,

  // Modifiers
  LeftShift,
  LeftControl,
  LeftAlt,
  LeftSuper,
  RightShift,
  RightControl,
  RightAlt,
  RightSuper,

  Menu,
};

/// Number of `Key` enumerators, including `Unknown`. Enumerators are numbered
/// contiguously from zero, so this is also the count of distinct key values.
inline constexpr std::size_t keyCount = static_cast<std::size_t>(Key::Menu) + 1;

} // namespace cass::engine
