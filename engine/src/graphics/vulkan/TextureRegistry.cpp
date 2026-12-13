module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <stdexcept>
#include <vector>

module cass.engine.graphics.vulkan.texture_registry;

import cass.engine.graphics.vulkan.vulkan_context;

namespace cass::engine {

TextureRegistry::TextureRegistry(const VulkanContext &ctx)
    : m_ctx(ctx), m_maxTextures(ctx.getMaxBindlessTextures()) {
  vk::DescriptorSetLayoutBinding binding{
    .binding = 0,
    .descriptorType = vk::DescriptorType::eCombinedImageSampler,
    .descriptorCount = m_maxTextures,
    .stageFlags = vk::ShaderStageFlagBits::eFragment,
  };

  vk::DescriptorBindingFlags bindingFlags =
    vk::DescriptorBindingFlagBits::ePartiallyBound |
    vk::DescriptorBindingFlagBits::eUpdateAfterBind;

  vk::StructureChain<
    vk::DescriptorSetLayoutCreateInfo,
    vk::DescriptorSetLayoutBindingFlagsCreateInfo>
    layoutChain = {
      {
        .flags = vk::DescriptorSetLayoutCreateFlagBits::eUpdateAfterBindPool,
        .bindingCount = 1,
        .pBindings = &binding,
      },
      {
        .bindingCount = 1,
        .pBindingFlags = &bindingFlags,
      },
    };

  m_layout = vk::raii::DescriptorSetLayout(
    m_ctx.getDevice(), layoutChain.get<vk::DescriptorSetLayoutCreateInfo>()
  );

  vk::DescriptorPoolSize poolSize{
    .type = vk::DescriptorType::eCombinedImageSampler,
    .descriptorCount = m_maxTextures,
  };

  vk::DescriptorPoolCreateInfo poolInfo{
    .flags = vk::DescriptorPoolCreateFlagBits::eUpdateAfterBind |
             vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
    .maxSets = 1,
    .poolSizeCount = 1,
    .pPoolSizes = &poolSize,
  };

  m_pool = vk::raii::DescriptorPool(m_ctx.getDevice(), poolInfo);

  vk::DescriptorSetAllocateInfo allocInfo{
    .descriptorPool = *m_pool,
    .descriptorSetCount = 1,
    .pSetLayouts = &*m_layout,
  };

  m_set = std::move(vk::raii::DescriptorSets(m_ctx.getDevice(), allocInfo).front());
}

uint32_t TextureRegistry::registerTexture(
  vk::ImageView imageView, vk::Sampler sampler
) {
  uint32_t slot = 0;
  if (!m_freeSlots.empty()) {
    slot = m_freeSlots.back();
    m_freeSlots.pop_back();
  } else {
    if (m_nextSlot >= m_maxTextures) {
      throw std::runtime_error(
        "Bindless TextureRegistry capacity exceeded."
      );
    }
    slot = m_nextSlot++;
  }

  vk::DescriptorImageInfo imageInfo{
    .sampler = sampler,
    .imageView = imageView,
    .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
  };

  vk::WriteDescriptorSet write{
    .dstSet = *m_set,
    .dstBinding = 0,
    .dstArrayElement = slot,
    .descriptorCount = 1,
    .descriptorType = vk::DescriptorType::eCombinedImageSampler,
    .pImageInfo = &imageInfo,
  };

  m_ctx.getDevice().updateDescriptorSets(write, nullptr);
  return slot;
}

void TextureRegistry::unregisterTexture(uint32_t slot) {
  if (slot < m_nextSlot) {
    m_freeSlots.push_back(slot);
  }
}

} // namespace cass::engine
