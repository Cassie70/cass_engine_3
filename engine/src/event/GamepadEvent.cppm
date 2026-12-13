export module cass.engine.event.gamepad_event;

export import cass.engine.event.event;
export import cass.engine.input.gamepad;

export namespace cass::engine {
class GamepadConnectedEvent final : public Event {
public:
  explicit GamepadConnectedEvent(GamepadId gamepad) : m_gamepad(gamepad) {}
  EventType getType() const noexcept override {
    return EventType::GamepadConnected;
  }
  GamepadId getGamepad() const noexcept { return m_gamepad; }

private:
  GamepadId m_gamepad;
};

class GamepadDisconnectedEvent final : public Event {
public:
  explicit GamepadDisconnectedEvent(GamepadId gamepad) : m_gamepad(gamepad) {}
  EventType getType() const noexcept override {
    return EventType::GamepadDisconnected;
  }
  GamepadId getGamepad() const noexcept { return m_gamepad; }

private:
  GamepadId m_gamepad;
};

class GamepadButtonPressedEvent final : public Event {
public:
  GamepadButtonPressedEvent(GamepadId gamepad, GamepadButton button)
      : m_gamepad(gamepad), m_button(button) {}
  EventType getType() const noexcept override {
    return EventType::GamepadButtonPressed;
  }
  GamepadId getGamepad() const noexcept { return m_gamepad; }
  GamepadButton getButton() const noexcept { return m_button; }

private:
  GamepadId m_gamepad;
  GamepadButton m_button;
};

class GamepadButtonReleasedEvent final : public Event {
public:
  GamepadButtonReleasedEvent(GamepadId gamepad, GamepadButton button)
      : m_gamepad(gamepad), m_button(button) {}
  EventType getType() const noexcept override {
    return EventType::GamepadButtonReleased;
  }
  GamepadId getGamepad() const noexcept { return m_gamepad; }
  GamepadButton getButton() const noexcept { return m_button; }

private:
  GamepadId m_gamepad;
  GamepadButton m_button;
};

class GamepadAxisMovedEvent final : public Event {
public:
  GamepadAxisMovedEvent(GamepadId gamepad, GamepadAxis axis, float value)
      : m_gamepad(gamepad), m_axis(axis), m_value(value) {}
  EventType getType() const noexcept override {
    return EventType::GamepadAxisMoved;
  }
  GamepadId getGamepad() const noexcept { return m_gamepad; }
  GamepadAxis getAxis() const noexcept { return m_axis; }
  float getValue() const noexcept { return m_value; }

private:
  GamepadId m_gamepad;
  GamepadAxis m_axis;
  float m_value;
};
} // namespace cass::engine
