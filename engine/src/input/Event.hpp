#pragma once

#include "Gamepad.hpp"
#include "Key.hpp"
#include "Mouse.hpp"
#include <cstdint>

namespace cass::engine {

enum class EventType {
  KeyPressed,
  KeyReleased,
  KeyRepeated,
  TextInput,
  MouseButtonPressed,
  MouseButtonReleased,
  MouseMoved,
  MouseScrolled,
  GamepadConnected,
  GamepadDisconnected,
  GamepadButtonPressed,
  GamepadButtonReleased,
  GamepadAxisMoved
};

class Event {
public:
  virtual ~Event() = default;
  virtual EventType getType() const noexcept = 0;

  bool handled = false;
};

class KeyPressedEvent final : public Event {
public:
  explicit KeyPressedEvent(Key key) : m_key(key) {}
  EventType getType() const noexcept override { return EventType::KeyPressed; }
  Key getKey() const noexcept { return m_key; }

private:
  Key m_key;
};

class KeyReleasedEvent final : public Event {
public:
  explicit KeyReleasedEvent(Key key) : m_key(key) {}
  EventType getType() const noexcept override { return EventType::KeyReleased; }
  Key getKey() const noexcept { return m_key; }

private:
  Key m_key;
};

class KeyRepeatedEvent final : public Event {
public:
  explicit KeyRepeatedEvent(Key key) : m_key(key) {}
  EventType getType() const noexcept override { return EventType::KeyRepeated; }
  Key getKey() const noexcept { return m_key; }

private:
  Key m_key;
};

class TextInputEvent final : public Event {
public:
  explicit TextInputEvent(std::uint32_t codepoint) : m_codepoint(codepoint) {}
  EventType getType() const noexcept override { return EventType::TextInput; }
  std::uint32_t getCodepoint() const noexcept { return m_codepoint; }

private:
  std::uint32_t m_codepoint;
};

class MouseButtonPressedEvent final : public Event {
public:
  explicit MouseButtonPressedEvent(Mouse button) : m_button(button) {}
  EventType getType() const noexcept override {
    return EventType::MouseButtonPressed;
  }
  Mouse getButton() const noexcept { return m_button; }

private:
  Mouse m_button;
};

class MouseButtonReleasedEvent final : public Event {
public:
  explicit MouseButtonReleasedEvent(Mouse button) : m_button(button) {}
  EventType getType() const noexcept override {
    return EventType::MouseButtonReleased;
  }
  Mouse getButton() const noexcept { return m_button; }

private:
  Mouse m_button;
};

class MouseMovedEvent final : public Event {
public:
  MouseMovedEvent(double x, double y, double deltaX, double deltaY)
      : m_x(x), m_y(y), m_deltaX(deltaX), m_deltaY(deltaY) {}
  EventType getType() const noexcept override { return EventType::MouseMoved; }
  double getX() const noexcept { return m_x; }
  double getY() const noexcept { return m_y; }
  double getDeltaX() const noexcept { return m_deltaX; }
  double getDeltaY() const noexcept { return m_deltaY; }

private:
  double m_x;
  double m_y;
  double m_deltaX;
  double m_deltaY;
};

class MouseScrolledEvent final : public Event {
public:
  MouseScrolledEvent(double offsetX, double offsetY)
      : m_offsetX(offsetX), m_offsetY(offsetY) {}
  EventType getType() const noexcept override {
    return EventType::MouseScrolled;
  }
  double getOffsetX() const noexcept { return m_offsetX; }
  double getOffsetY() const noexcept { return m_offsetY; }

private:
  double m_offsetX;
  double m_offsetY;
};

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
