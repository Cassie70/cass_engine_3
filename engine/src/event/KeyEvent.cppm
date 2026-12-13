export module cass.engine.event.key_event;

export import cass.engine.input.key;

export namespace cass::engine {

struct KeyPressedEvent {
  Key key = Key::Unknown;
};

struct KeyReleasedEvent {
  Key key = Key::Unknown;
};

struct KeyRepeatedEvent {
  Key key = Key::Unknown;
};

} // namespace cass::engine
