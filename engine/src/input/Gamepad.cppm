module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <cstddef>

export module cass.engine.input.gamepad;

export namespace cass::engine {

/// Ranura de gamepad, independiente de GLFW. La primera se llama `One` porque
/// el índice importa: una ranura puede estar conectada o no en cada momento.
enum class GamepadId {
  One = GLFW_JOYSTICK_1,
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
  Sixteen
};

/// Ranuras de gamepad que el motor rastrea.
inline constexpr std::size_t gamepadCount = 16;

/// Ranura por defecto para llamadas que no especifican gamepad.
inline constexpr GamepadId firstGamepad = GamepadId::One;

constexpr int toInt(GamepadId gamepad) noexcept {
  return static_cast<int>(gamepad);
}

/// Convierte un índice 0..gamepadCount-1 a su ranura.
constexpr GamepadId gamepadIdFromIndex(std::size_t index) noexcept {
  return static_cast<GamepadId>(index);
}

enum class GamepadButton {
  A = GLFW_GAMEPAD_BUTTON_A,
  B = GLFW_GAMEPAD_BUTTON_B,
  X = GLFW_GAMEPAD_BUTTON_X,
  Y = GLFW_GAMEPAD_BUTTON_Y,
  LeftBumper = GLFW_GAMEPAD_BUTTON_LEFT_BUMPER,
  RightBumper = GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER,
  Back = GLFW_GAMEPAD_BUTTON_BACK,
  Start = GLFW_GAMEPAD_BUTTON_START,
  Guide = GLFW_GAMEPAD_BUTTON_GUIDE,
  LeftStick = GLFW_GAMEPAD_BUTTON_LEFT_THUMB,
  RightStick = GLFW_GAMEPAD_BUTTON_RIGHT_THUMB,
  DpadUp = GLFW_GAMEPAD_BUTTON_DPAD_UP,
  DpadRight = GLFW_GAMEPAD_BUTTON_DPAD_RIGHT,
  DpadDown = GLFW_GAMEPAD_BUTTON_DPAD_DOWN,
  DpadLeft = GLFW_GAMEPAD_BUTTON_DPAD_LEFT
};

enum class GamepadAxis {
  LeftX = GLFW_GAMEPAD_AXIS_LEFT_X,
  LeftY = GLFW_GAMEPAD_AXIS_LEFT_Y,
  RightX = GLFW_GAMEPAD_AXIS_RIGHT_X,
  RightY = GLFW_GAMEPAD_AXIS_RIGHT_Y,
  LeftTrigger = GLFW_GAMEPAD_AXIS_LEFT_TRIGGER,
  RightTrigger = GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER
};

static_assert(static_cast<int>(GamepadId::One) == GLFW_JOYSTICK_1);
static_assert(static_cast<int>(GamepadId::Sixteen) == GLFW_JOYSTICK_LAST);
static_assert(gamepadCount == GLFW_JOYSTICK_LAST + 1);

} // namespace cass::engine
