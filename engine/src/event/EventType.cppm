export module cass.engine.event.event_type;

export namespace cass::engine {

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
}
