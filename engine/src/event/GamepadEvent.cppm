export module cass.engine.event.gamepad_event;

export import cass.engine.event.event;
export import cass.engine.input.gamepad;

export namespace cass::engine {
class GamepadConnectedEvent final : public Event {
public:
  explicit GamepadConnectedEvent(int joystickId) : m_joystickId(joystickId) {}
  EventType getType() const noexcept override {
    return EventType::GamepadConnected;
  }
  int getJoystickId() const noexcept { return m_joystickId; }

private:
  int m_joystickId;
};

class GamepadDisconnectedEvent final : public Event {
public:
  explicit GamepadDisconnectedEvent(int joystickId)
      : m_joystickId(joystickId) {}
  EventType getType() const noexcept override {
    return EventType::GamepadDisconnected;
  }
  int getJoystickId() const noexcept { return m_joystickId; }

private:
  int m_joystickId;
};

class GamepadButtonPressedEvent final : public Event {
public:
  GamepadButtonPressedEvent(int joystickId, GamepadButton button)
      : m_joystickId(joystickId), m_button(button) {}
  EventType getType() const noexcept override {
    return EventType::GamepadButtonPressed;
  }
  int getJoystickId() const noexcept { return m_joystickId; }
  GamepadButton getButton() const noexcept { return m_button; }

private:
  int m_joystickId;
  GamepadButton m_button;
};

class GamepadButtonReleasedEvent final : public Event {
public:
  GamepadButtonReleasedEvent(int joystickId, GamepadButton button)
      : m_joystickId(joystickId), m_button(button) {}
  EventType getType() const noexcept override {
    return EventType::GamepadButtonReleased;
  }
  int getJoystickId() const noexcept { return m_joystickId; }
  GamepadButton getButton() const noexcept { return m_button; }

private:
  int m_joystickId;
  GamepadButton m_button;
};

class GamepadAxisMovedEvent final : public Event {
public:
  GamepadAxisMovedEvent(int joystickId, GamepadAxis axis, float value)
      : m_joystickId(joystickId), m_axis(axis), m_value(value) {}
  EventType getType() const noexcept override {
    return EventType::GamepadAxisMoved;
  }
  int getJoystickId() const noexcept { return m_joystickId; }
  GamepadAxis getAxis() const noexcept { return m_axis; }
  float getValue() const noexcept { return m_value; }

private:
  int m_joystickId;
  GamepadAxis m_axis;
  float m_value;
};
} // namespace cass::engine
