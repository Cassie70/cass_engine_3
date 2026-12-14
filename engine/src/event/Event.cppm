module;
#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>

export module cass.engine.event.event;

export import cass.engine.event.gamepad_event;
export import cass.engine.event.key_event;
export import cass.engine.event.mouse_event;

export namespace cass::engine {

struct TextInputEvent {
  std::uint32_t codepoint = 0;
};

/// Every event the engine can deliver.
///
/// The type of the value is the discriminator: there is no `EventType` enum to
/// keep in sync with the event list, and no downcast. Handling is partial by
/// design: you subscribe to the events you care about and the rest are ignored.
using Event = std::variant<
  KeyPressedEvent, KeyReleasedEvent, KeyRepeatedEvent, TextInputEvent,
  MouseButtonPressedEvent, MouseButtonReleasedEvent, MouseMovedEvent,
  MouseScrolledEvent, GamepadConnectedEvent, GamepadDisconnectedEvent,
  GamepadButtonPressedEvent, GamepadButtonReleasedEvent, GamepadAxisMovedEvent>;

/// Builds one visitor out of a lambda per event type, for a full `std::visit`:
///
/// ```cpp
/// std::visit(Overloaded{
///   [&](const KeyPressedEvent &e) { ... },
///   [&](const MouseMovedEvent &e) { ... },
///   [&](const auto &) {},   // resto de eventos
/// }, event);
/// ```
template <typename... Handlers> struct Overloaded : Handlers... {
  using Handlers::operator()...;
};

template <typename... Handlers>
Overloaded(Handlers...) -> Overloaded<Handlers...>;

namespace detail {

/// Calls `handler` when it accepts this alternative and reports whether it did.
template <typename Handler, typename Alternative>
bool tryInvoke(Handler &handler, const Alternative &alternative) {
  if constexpr (std::is_invocable_v<Handler &, const Alternative &>) {
    std::invoke(handler, alternative);
    return true;
  } else {
    return false;
  }
}

template <typename Handler, std::size_t... Index>
constexpr bool handlesAnyAlternative(std::index_sequence<Index...>) {
  return (
    std::is_invocable_v<
      Handler &, const std::variant_alternative_t<Index, Event> &> ||
    ...
  );
}

template <typename Visitor, std::size_t... Index>
constexpr bool coversEveryAlternative(std::index_sequence<Index...>) {
  return (
    std::is_invocable_v<
      Visitor &, const std::variant_alternative_t<Index, Event> &> &&
    ...
  );
}

} // namespace detail

/// Dispatches `event` to the first handler that accepts it. Events with no
/// matching handler are ignored, so adding a peripheral does not force you to
/// write a handler for it.
///
/// ```cpp
/// dispatchEvent(event,
///   [this](const KeyPressedEvent &e) { ... },
///   [this](const GamepadConnectedEvent &e) { ... });
/// ```
///
/// Handlers are still checked at compile time: each one must accept at least
/// one event type, so a handler typed for something that is not an event fails
/// to build. Use `Overloaded` + `std::visit` when you want a full visitor, and
/// `coversEveryAlternative` to assert it covers everything.
template <typename... Handlers>
void dispatchEvent(const Event &event, Handlers... handlers) {
  static_assert(
    sizeof...(Handlers) > 0, "dispatchEvent needs at least one handler."
  );
  static_assert(
    (detail::handlesAnyAlternative<Handlers>(
       std::make_index_sequence<std::variant_size_v<Event>>{}
     ) &&
     ...),
    "Every dispatchEvent handler must accept at least one "
    "cass::engine::Event alternative."
  );

  std::visit(
    [&handlers...](const auto &alternative) {
      // Short-circuits at the first handler that accepts the alternative.
      (void)(detail::tryInvoke(handlers, alternative) || ...);
    },
    event
  );
}

/// True when `Visitor` has a handler for every alternative of `Event`.
/// Opt-in check for an exhaustive `std::visit`.
template <typename Visitor> constexpr bool coversEveryAlternative() {
  return detail::coversEveryAlternative<Visitor>(
    std::make_index_sequence<std::variant_size_v<Event>>{}
  );
}

} // namespace cass::engine
