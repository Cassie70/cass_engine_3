export module cass.engine.event.mouse_event;

export import cass.engine.input.mouse;

export namespace cass::engine {

struct MouseButtonPressedEvent {
  Mouse button = Mouse::Left;
};

struct MouseButtonReleasedEvent {
  Mouse button = Mouse::Left;
};

/// Cursor motion in window coordinates. `x`/`y` are the new position and
/// `deltaX`/`deltaY` the movement since the previous event.
struct MouseMovedEvent {
  double x = 0.0;
  double y = 0.0;
  double deltaX = 0.0;
  double deltaY = 0.0;
};

struct MouseScrolledEvent {
  double offsetX = 0.0;
  double offsetY = 0.0;
};

} // namespace cass::engine
