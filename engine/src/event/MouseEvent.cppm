export module cass.engine.event.mouse_event;

export import cass.engine.event.event;
export import cass.engine.input.mouse;

export namespace cass::engine {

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
} // namespace cass::engine
