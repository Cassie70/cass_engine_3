module;
#include <cstdint>

export module cass.engine.event.event;

export import cass.engine.event.event_type;

export namespace cass::engine {

class Event {
public:
  virtual ~Event() = default;
  virtual EventType getType() const noexcept = 0;

  bool handled = false;
};

class TextInputEvent final : public Event {
public:
  explicit TextInputEvent(std::uint32_t codepoint) : m_codepoint(codepoint) {}
  EventType getType() const noexcept override { return EventType::TextInput; }
  std::uint32_t getCodepoint() const noexcept { return m_codepoint; }

private:
  std::uint32_t m_codepoint;
};
} // namespace cass::engine
