#pragma once
#include "../input/Key.hpp"
#include "Event.hpp"

namespace cass::engine {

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
} // namespace cass::engine