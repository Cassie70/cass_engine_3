module;
#include <cstdint>
#include <filesystem>

export module cass.engine.graphics.resources;

export import cass.engine.graphics.text.font;
export import cass.engine.graphics.texture;
export import cass.engine.graphics.types;

export namespace cass::engine {

/// Declarative owner of a loaded GPU texture. Copies share the same immutable
/// image. The value must not outlive the Application that loaded it.
class Texture2D {
public:
  explicit Texture2D(
    const std::filesystem::path &path, TextureOptions options = {}
  );

  [[nodiscard]] bool valid() const noexcept { return static_cast<bool>(m_handle); }
  [[nodiscard]] Vector2<float> size() const noexcept;

  /// Opaque texture resource used by drawing APIs.
  [[nodiscard]] const TextureHandle &handle() const noexcept { return m_handle; }

private:
  TextureHandle m_handle;
};

} // namespace cass::engine
