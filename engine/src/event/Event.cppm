module;
#include <cstddef>
#include <cstdint>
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
/// keep in sync with the event list, and no downcast. Use `std::visit` (or
/// `dispatchEvent`) to handle one, and let the compiler tell you when a case is
/// missing.
using Event = std::variant<
  KeyPressedEvent, KeyReleasedEvent, KeyRepeatedEvent, TextInputEvent,
  MouseButtonPressedEvent, MouseButtonReleasedEvent, MouseMovedEvent,
  MouseScrolledEvent, GamepadConnectedEvent, GamepadDisconnectedEvent,
  GamepadButtonPressedEvent, GamepadButtonReleasedEvent, GamepadAxisMovedEvent>;

/// Builds one visitor out of a lambda per event type:
///
/// ```cpp
/// std::visit(Overloaded{
///   [&](const KeyPressedEvent &e) { ... },
///   [&](const MouseMovedEvent &e) { ... },
/// }, event);
/// ```
template <typename... Handlers> struct Overloaded : Handlers... {
  using Handlers::operator()...;
};

template <typename... Handlers>
Overloaded(Handlers...) -> Overloaded<Handlers...>;

namespace detail {

template <typename Visitor, typename Variant, std::size_t... Index>
constexpr bool coversEveryAlternative(std::index_sequence<Index...>) {
  return (
    std::is_invocable_v<
      Visitor &, std::variant_alternative_t<Index, Variant> &> &&
    ...
  );
}

} // namespace detail

/// True when `Visitor` has a handler for every alternative of `Variant`.
template <typename Visitor, typename Variant = Event>
constexpr bool coversEveryAlternative() {
  return detail::coversEveryAlternative<Visitor, Variant>(
    std::make_index_sequence<std::variant_size_v<Variant>>{}
  );
}

/// `std::visit` for engine events, with the exhaustiveness requirement spelled
/// out: missing a handler fails with the message below instead of an overload
/// resolution dump.
template <typename Visitor>
void dispatchEvent(const Event &event, Visitor &&visitor) {
  static_assert(
    coversEveryAlternative<std::remove_reference_t<Visitor>>(),
    "The event visitor must handle every alternative of cass::engine::Event."
  );
  std::visit(std::forward<Visitor>(visitor), event);
}

} // namespace cass::engine
