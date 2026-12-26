module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <filesystem>
#include <memory>

export module cass.engine.graphics.vulkan.texture;

export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.texture_registry;
export import cass.engine.graphics.vulkan.vulkan_context;

export namespace cass::engine {

enum class TextureFilter { Linear, Nearest };
enum class TextureWrap { ClampToEdge, Repeat };
enum class TextureFormat { RGBA8, R8 };

class Texture {
public:
  ~Texture();

  Texture(const Texture &) = delete;
  Texture &operator=(const Texture &) = delete;
  Texture(Texture &&) = delete;
  Texture &operator=(Texture &&) = delete;

  static std::shared_ptr<Texture> LoadFromFile(
    const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
    const std::filesystem::path &path,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );

  static std::shared_ptr<Texture> CreateFromRGBA(
    const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
    uint32_t width, uint32_t height, const void *rgbaPixels,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );

  static std::shared_ptr<Texture> CreateEmpty(
    const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
    uint32_t width, uint32_t height,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge,
    TextureFormat format = TextureFormat::RGBA8
  );

  void updateRegion(
    uint32_t x, uint32_t y, uint32_t width, uint32_t height, const void *pixels
  );

  uint32_t getBindlessIndex() const { return m_bindlessIndex; }
  uint32_t getWidth() const { return m_width; }
  uint32_t getHeight() const { return m_height; }
  Vec2 getSize() const {
    return {static_cast<float>(m_width), static_cast<float>(m_height)};
  }

private:
  Texture(
    const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
    uint32_t width, uint32_t height, TextureFilter filter, TextureWrap wrap,
    TextureFormat format = TextureFormat::RGBA8
  );

  const VulkanContext &m_ctx;
  std::weak_ptr<TextureRegistry> m_registry;
  uint32_t m_width = 0;
  uint32_t m_height = 0;
  uint32_t m_bindlessIndex = 0;
  uint32_t m_bytesPerPixel = 4;

  vk::raii::Image m_image = nullptr;
  vk::raii::DeviceMemory m_memory = nullptr;
  vk::raii::ImageView m_imageView = nullptr;
  vk::raii::Sampler m_sampler = nullptr;

  void transitionLayout(
    vk::raii::CommandBuffer &cmd, vk::ImageLayout oldLayout,
    vk::ImageLayout newLayout
  );
};

/// Reference-counted GPU texture.
///
/// The handle keeps the texture alive but not the device that owns it: a
/// `TextureHandle` must not outlive the `Application` it came from, because
/// destroying it afterwards would touch Vulkan objects from a dead context.
using TextureHandle = std::shared_ptr<Texture>;

} // namespace cass::engine
