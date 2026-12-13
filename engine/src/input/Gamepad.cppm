module;
#include <cstddef>

export module cass.engine.input.gamepad;

export namespace cass::engine {

/// Gamepad slot, independent of the windowing backend. The first one is `One`
/// because the index is meaningful: a slot may or may not be connected at any
/// given moment.
enum class GamepadId {
  One,
  Two,
  Three,
  Four,
  Five,
  Six,
  Seven,
  Eight,
  Nine,
  Ten,
  Eleven,
  Twelve,
  Thirteen,
  Fourteen,
  Fifteen,
  Sixteen,
};

/// Gamepad slots the engine tracks.
inline constexpr std::size_t gamepadCount = 16;

/// Slot used by calls that do not name a gamepad.
inline constexpr GamepadId firstGamepad = GamepadId::One;

constexpr int toInt(GamepadId gamepad) noexcept {
  return static_cast<int>(gamepad);
}

/// Converts a 0..gamepadCount-1 index to its slot.
constexpr GamepadId gamepadIdFromIndex(std::size_t index) noexcept {
  return static_cast<GamepadId>(index);
}

/// Canonical gamepad buttons. The numeric values are owned by the engine; the
/// backend translation lives in the private window implementation.
enum class GamepadButton {
  A,
  B,
  X,
  Y,
  LeftBumper,
  RightBumper,
  Back,
  Start,
  Guide,
  LeftStick,
  RightStick,
  DpadUp,
  DpadRight,
  DpadDown,
  DpadLeft,
};

/// Canonical gamepad axes. Values are owned by the engine.
enum class GamepadAxis {
  LeftX,
  LeftY,
  RightX,
  RightY,
  LeftTrigger,
  RightTrigger,
};

inline constexpr std::size_t gamepadButtonCount =
  static_cast<std::size_t>(GamepadButton::DpadLeft) + 1;
inline constexpr std::size_t gamepadAxisCount =
  static_cast<std::size_t>(GamepadAxis::RightTrigger) + 1;

static_assert(gamepadCount == 16);
static_assert(static_cast<int>(GamepadId::Sixteen) == 15);
static_assert(gamepadButtonCount == 15);
static_assert(gamepadAxisCount == 6);

} // namespace cass::engine
