export module cass.engine.event.gamepad_event;

export import cass.engine.input.gamepad;

export namespace cass::engine {

struct GamepadConnectedEvent {
  GamepadId gamepad = firstGamepad;
};

struct GamepadDisconnectedEvent {
  GamepadId gamepad = firstGamepad;
};

struct GamepadButtonPressedEvent {
  GamepadId gamepad = firstGamepad;
  GamepadButton button = GamepadButton::A;
};

struct GamepadButtonReleasedEvent {
  GamepadId gamepad = firstGamepad;
  GamepadButton button = GamepadButton::A;
};

struct GamepadAxisMovedEvent {
  GamepadId gamepad = firstGamepad;
  GamepadAxis axis = GamepadAxis::LeftX;
  float value = 0.0f;
};

} // namespace cass::engine
