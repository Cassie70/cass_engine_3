module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <vector>

export module cass.engine.graphics.vulkan.texture_registry;

export import cass.engine.graphics.vulkan.vulkan_context;

export namespace cass::engine {

class TextureRegistry {
public:
  explicit TextureRegistry(const VulkanContext &ctx);
  ~TextureRegistry() = default;

  TextureRegistry(const TextureRegistry &) = delete;
  TextureRegistry &operator=(const TextureRegistry &) = delete;

  uint32_t registerTexture(vk::ImageView imageView, vk::Sampler sampler);
  void unregisterTexture(uint32_t slot);

  vk::DescriptorSetLayout getDescriptorSetLayout() const { return *m_layout; }
  vk::DescriptorSet getDescriptorSet() const { return *m_set; }
  uint32_t getMaxTextures() const { return m_maxTextures; }
  uint32_t getActiveCount() const {
    return m_nextSlot - static_cast<uint32_t>(m_freeSlots.size());
  }

private:
  const VulkanContext &m_ctx;
  uint32_t m_maxTextures = 1024;
  vk::raii::DescriptorSetLayout m_layout = nullptr;
  vk::raii::DescriptorPool m_pool = nullptr;
  vk::raii::DescriptorSet m_set = nullptr;
  uint32_t m_nextSlot = 0;
  std::vector<uint32_t> m_freeSlots;
};

} // namespace cass::engine
