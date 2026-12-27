module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <filesystem>
#include <memory>

export module cass.engine.graphics.vulkan.texture;

export import cass.engine.graphics.texture;
export import cass.engine.graphics.vulkan.texture_registry;
export import cass.engine.graphics.vulkan.vulkan_context;

export namespace cass::engine {

enum class TextureFormat { RGBA8, R8 };

class VulkanTexture final : public TextureResource {
public:
  ~VulkanTexture();

  VulkanTexture(const VulkanTexture &) = delete;
  VulkanTexture &operator=(const VulkanTexture &) = delete;
  VulkanTexture(VulkanTexture &&) = delete;
  VulkanTexture &operator=(VulkanTexture &&) = delete;

  static std::shared_ptr<VulkanTexture> LoadFromFile(
    const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
    const std::filesystem::path &path,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );

  static std::shared_ptr<VulkanTexture> CreateFromRGBA(
    const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
    uint32_t width, uint32_t height, const void *rgbaPixels,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );

  static std::shared_ptr<VulkanTexture> CreateEmpty(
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
  [[nodiscard]] std::uint32_t width() const noexcept override {
    return m_width;
  }
  [[nodiscard]] std::uint32_t height() const noexcept override {
    return m_height;
  }
  Vector2<float> getSize() const {
    return {static_cast<float>(m_width), static_cast<float>(m_height)};
  }

private:
  VulkanTexture(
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

using VulkanTextureHandle = std::shared_ptr<VulkanTexture>;

} // namespace cass::engine
