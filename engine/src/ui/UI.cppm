module;
#include <cstdint>
#include <format>
#include <string_view>
#include <type_traits>
#include <utility>

export module cass.engine.ui;

export import cass.engine.graphics.resources;
export import cass.engine.graphics.text.font;
export import cass.engine.graphics.types;

export namespace cass::engine {

struct SizeRule {
  enum class Mode {
    Hug,
    Fill,
    Fixed,
  };

  Mode mode = Mode::Hug;
  float value = 0.0f;

  [[nodiscard]] static constexpr SizeRule Hug() noexcept { return {}; }
  [[nodiscard]] static constexpr SizeRule Fill() noexcept {
    return {.mode = Mode::Fill};
  }
  [[nodiscard]] static constexpr SizeRule Fixed(float pixels) noexcept {
    return {.mode = Mode::Fixed, .value = pixels};
  }
};

enum class CrossAlign {
  Start,
  Center,
  End,
};

struct UITheme {
  FontHandle font{};
  float fontSize = 18.0f;
  uint32_t textColor = 0xE8EDF5FF;
  float defaultPadding = 12.0f;
  float defaultGap = 8.0f;
  float defaultCornerRadius = 8.0f;
};

struct ContainerOptions {
  /// Negative selects the theme padding for Column and zero for Row.
  float padding = -1.0f;
  float gap = 8.0f;
  SizeRule width{};
  SizeRule height{};
  uint32_t background = 0x00000000;
  uint32_t borderColor = 0x00000000;
  float borderWidth = 0.0f;
  float cornerRadius = 8.0f;
  CrossAlign crossAlign = CrossAlign::Start;
};

struct TextOptions {
  float fontSize = 0.0f;
  uint32_t color = 0x00000000;
};

namespace detail {
void BeginUIFrame();
void EndUIFrame();
void ResetUI() noexcept;
void PushColumn(const ContainerOptions &options);
void PushRow(const ContainerOptions &options);
void PopContainer();
} // namespace detail

/// Declarative, per-frame UI. The tree exists only for the current frame;
/// application state is read from the callbacks every frame.
namespace UI {

inline constexpr SizeRule Hug = SizeRule::Hug();
inline constexpr SizeRule Fill = SizeRule::Fill();
[[nodiscard]] inline constexpr SizeRule Fixed(float pixels) noexcept {
  return SizeRule::Fixed(pixels);
}

void SetTheme(const UITheme &theme);

template <typename Body>
void Column(const ContainerOptions &options, Body &&body) {
  detail::PushColumn(options);
  try {
    std::forward<Body>(body)();
  } catch (...) {
    detail::PopContainer();
    throw;
  }
  detail::PopContainer();
}

template <typename Body>
void Row(const ContainerOptions &options, Body &&body) {
  detail::PushRow(options);
  try {
    std::forward<Body>(body)();
  } catch (...) {
    detail::PopContainer();
    throw;
  }
  detail::PopContainer();
}

void Text(std::string_view text, const TextOptions &options = {});

template <typename... Args>
  requires(
    sizeof...(Args) > 0 &&
    (!std::is_same_v<std::remove_cvref_t<Args>, TextOptions> && ...)
  )
void Text(
  std::format_string<Args...> format, Args &&...args
) {
  Text(std::format(format, std::forward<Args>(args)...));
}

void Spacer(const SizeRule &width = Hug, const SizeRule &height = Hug);

} // namespace UI

} // namespace cass::engine
