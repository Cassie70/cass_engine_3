module;
#include <cstdint>
#include <memory>

export module cass.engine.graphics.texture;

export import cass.engine.graphics.types;

export namespace cass::engine {

enum class TextureFilter { Linear, Nearest };
enum class TextureWrap { ClampToEdge, Repeat };

/// Opaque GPU resource. A handle must not outlive its owning Application.
class TextureResource {
public:
  virtual ~TextureResource() = default;

  [[nodiscard]] virtual std::uint32_t width() const noexcept = 0;
  [[nodiscard]] virtual std::uint32_t height() const noexcept = 0;
  [[nodiscard]] Vector2<float> size() const noexcept {
    return {static_cast<float>(width()), static_cast<float>(height())};
  }
};

using TextureHandle = std::shared_ptr<TextureResource>;

struct TextureOptions {
  TextureFilter filter = TextureFilter::Linear;
  TextureWrap wrap = TextureWrap::ClampToEdge;
};

} // namespace cass::engine
