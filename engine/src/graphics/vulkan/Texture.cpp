module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

module cass.engine.graphics.vulkan.texture;

import cass.engine.graphics.vulkan.gpu_buffer;
import cass.engine.graphics.vulkan.texture_registry;
import cass.engine.graphics.vulkan.vulkan_context;

namespace cass::engine {

namespace {

vk::Filter toVkFilter(TextureFilter filter) {
  return filter == TextureFilter::Nearest ? vk::Filter::eNearest
                                          : vk::Filter::eLinear;
}

vk::SamplerAddressMode toVkWrap(TextureWrap wrap) {
  return wrap == TextureWrap::Repeat ? vk::SamplerAddressMode::eRepeat
                                     : vk::SamplerAddressMode::eClampToEdge;
}

} // namespace

Texture::Texture(
  const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
  uint32_t width, uint32_t height, TextureFilter filter, TextureWrap wrap
)
    : m_ctx(ctx), m_registry(registry), m_width(width), m_height(height) {
  vk::ImageCreateInfo imageInfo{
    .imageType = vk::ImageType::e2D,
    .format = vk::Format::eR8G8B8A8Unorm,
    .extent = {width, height, 1},
    .mipLevels = 1,
    .arrayLayers = 1,
    .samples = vk::SampleCountFlagBits::e1,
    .tiling = vk::ImageTiling::eOptimal,
    .usage = vk::ImageUsageFlagBits::eTransferDst |
             vk::ImageUsageFlagBits::eSampled,
    .sharingMode = vk::SharingMode::eExclusive,
    .initialLayout = vk::ImageLayout::eUndefined,
  };

  m_image = vk::raii::Image(m_ctx.getDevice(), imageInfo);

  auto memReqs = m_image.getMemoryRequirements();
  vk::MemoryAllocateInfo allocInfo{
    .allocationSize = memReqs.size,
    .memoryTypeIndex = ctx.findMemoryType(
      memReqs.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal
    ),
  };
  m_memory = vk::raii::DeviceMemory(m_ctx.getDevice(), allocInfo);
  m_image.bindMemory(*m_memory, 0);

  vk::ImageViewCreateInfo viewInfo{
    .image = *m_image,
    .viewType = vk::ImageViewType::e2D,
    .format = vk::Format::eR8G8B8A8Unorm,
    .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1},
  };
  m_imageView = vk::raii::ImageView(m_ctx.getDevice(), viewInfo);

  vk::Filter vkF = toVkFilter(filter);
  vk::SamplerAddressMode vkW = toVkWrap(wrap);
  vk::SamplerCreateInfo samplerInfo{
    .magFilter = vkF,
    .minFilter = vkF,
    .mipmapMode = vk::SamplerMipmapMode::eLinear,
    .addressModeU = vkW,
    .addressModeV = vkW,
    .addressModeW = vkW,
    .mipLodBias = 0.0f,
    .anisotropyEnable = vk::False,
    .maxAnisotropy = 1.0f,
    .compareEnable = vk::False,
    .minLod = 0.0f,
    .maxLod = 0.0f,
  };
  m_sampler = vk::raii::Sampler(m_ctx.getDevice(), samplerInfo);

  m_bindlessIndex = registry->registerTexture(*m_imageView, *m_sampler);
}

Texture::~Texture() {
  m_ctx.waitIdle();
  if (auto reg = m_registry.lock()) {
    reg->unregisterTexture(m_bindlessIndex);
  }
}

std::shared_ptr<Texture> Texture::LoadFromFile(
  const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
  const std::filesystem::path &path, TextureFilter filter, TextureWrap wrap
) {
  int w = 0;
  int h = 0;
  int channels = 0;
  std::string pathStr = path.string();
  stbi_uc *pixels =
    stbi_load(pathStr.c_str(), &w, &h, &channels, STBI_rgb_alpha);
  if (pixels == nullptr) {
    throw std::runtime_error(
      "Failed to load texture image: " + pathStr + " (" +
      (stbi_failure_reason() ? stbi_failure_reason() : "unknown error") + ")"
    );
  }

  try {
    auto tex = CreateFromRGBA(
      ctx, registry, static_cast<uint32_t>(w), static_cast<uint32_t>(h), pixels,
      filter, wrap
    );
    stbi_image_free(pixels);
    return tex;
  } catch (...) {
    stbi_image_free(pixels);
    throw;
  }
}

std::shared_ptr<Texture> Texture::CreateFromRGBA(
  const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
  uint32_t width, uint32_t height, const void *rgbaPixels,
  TextureFilter filter, TextureWrap wrap
) {
  auto tex = std::shared_ptr<Texture>(
    new Texture(ctx, registry, width, height, filter, wrap)
  );

  vk::DeviceSize byteSize = static_cast<vk::DeviceSize>(width) * height * 4;
  GpuBuffer staging(
    ctx, byteSize, vk::BufferUsageFlagBits::eTransferSrc,
    vk::MemoryPropertyFlagBits::eHostVisible |
      vk::MemoryPropertyFlagBits::eHostCoherent
  );
  staging.write(rgbaPixels, byteSize);

  ctx.immediateSubmit([&](vk::raii::CommandBuffer &cmd) {
    tex->transitionLayout(
      cmd, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal
    );

    vk::BufferImageCopy region{
      .bufferOffset = 0,
      .bufferRowLength = 0,
      .bufferImageHeight = 0,
      .imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1},
      .imageOffset = {0, 0, 0},
      .imageExtent = {width, height, 1},
    };
    cmd.copyBufferToImage(
      staging.getBuffer(), *tex->m_image, vk::ImageLayout::eTransferDstOptimal,
      region
    );

    tex->transitionLayout(
      cmd, vk::ImageLayout::eTransferDstOptimal,
      vk::ImageLayout::eShaderReadOnlyOptimal
    );
  });

  return tex;
}

std::shared_ptr<Texture> Texture::CreateEmpty(
  const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
  uint32_t width, uint32_t height, TextureFilter filter, TextureWrap wrap
) {
  auto tex = std::shared_ptr<Texture>(
    new Texture(ctx, registry, width, height, filter, wrap)
  );

  std::vector<uint8_t> zeros(static_cast<size_t>(width) * height * 4, 0);
  vk::DeviceSize byteSize = zeros.size();
  GpuBuffer staging(
    ctx, byteSize, vk::BufferUsageFlagBits::eTransferSrc,
    vk::MemoryPropertyFlagBits::eHostVisible |
      vk::MemoryPropertyFlagBits::eHostCoherent
  );
  staging.write(zeros.data(), byteSize);

  ctx.immediateSubmit([&](vk::raii::CommandBuffer &cmd) {
    tex->transitionLayout(
      cmd, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal
    );
    vk::BufferImageCopy region{
      .imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1},
      .imageOffset = {0, 0, 0},
      .imageExtent = {width, height, 1},
    };
    cmd.copyBufferToImage(
      staging.getBuffer(), *tex->m_image, vk::ImageLayout::eTransferDstOptimal,
      region
    );
    tex->transitionLayout(
      cmd, vk::ImageLayout::eTransferDstOptimal,
      vk::ImageLayout::eShaderReadOnlyOptimal
    );
  });

  return tex;
}

void Texture::updateRegion(
  uint32_t x, uint32_t y, uint32_t width, uint32_t height,
  const void *rgbaPixels
) {
  if (width == 0 || height == 0 || rgbaPixels == nullptr) {
    return;
  }
  if (x + width > m_width || y + height > m_height) {
    throw std::out_of_range("Texture::updateRegion out of bounds.");
  }

  vk::DeviceSize byteSize = static_cast<vk::DeviceSize>(width) * height * 4;
  GpuBuffer staging(
    m_ctx, byteSize, vk::BufferUsageFlagBits::eTransferSrc,
    vk::MemoryPropertyFlagBits::eHostVisible |
      vk::MemoryPropertyFlagBits::eHostCoherent
  );
  staging.write(rgbaPixels, byteSize);

  m_ctx.immediateSubmit([&](vk::raii::CommandBuffer &cmd) {
    transitionLayout(
      cmd, vk::ImageLayout::eShaderReadOnlyOptimal,
      vk::ImageLayout::eTransferDstOptimal
    );

    vk::BufferImageCopy region{
      .bufferOffset = 0,
      .bufferRowLength = 0,
      .bufferImageHeight = 0,
      .imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1},
      .imageOffset = {static_cast<int32_t>(x), static_cast<int32_t>(y), 0},
      .imageExtent = {width, height, 1},
    };
    cmd.copyBufferToImage(
      staging.getBuffer(), *m_image, vk::ImageLayout::eTransferDstOptimal,
      region
    );

    transitionLayout(
      cmd, vk::ImageLayout::eTransferDstOptimal,
      vk::ImageLayout::eShaderReadOnlyOptimal
    );
  });
}

void Texture::transitionLayout(
  vk::raii::CommandBuffer &cmd, vk::ImageLayout oldLayout,
  vk::ImageLayout newLayout
) {
  vk::PipelineStageFlags2 srcStage = vk::PipelineStageFlagBits2::eTopOfPipe;
  vk::AccessFlags2 srcAccess{};
  vk::PipelineStageFlags2 dstStage = vk::PipelineStageFlagBits2::eTransfer;
  vk::AccessFlags2 dstAccess = vk::AccessFlagBits2::eTransferWrite;

  if (
    oldLayout == vk::ImageLayout::eShaderReadOnlyOptimal &&
    newLayout == vk::ImageLayout::eTransferDstOptimal
  ) {
    srcStage = vk::PipelineStageFlagBits2::eFragmentShader;
    srcAccess = vk::AccessFlagBits2::eShaderSampledRead;
    dstStage = vk::PipelineStageFlagBits2::eTransfer;
    dstAccess = vk::AccessFlagBits2::eTransferWrite;
  } else if (
    oldLayout == vk::ImageLayout::eTransferDstOptimal &&
    newLayout == vk::ImageLayout::eShaderReadOnlyOptimal
  ) {
    srcStage = vk::PipelineStageFlagBits2::eTransfer;
    srcAccess = vk::AccessFlagBits2::eTransferWrite;
    dstStage = vk::PipelineStageFlagBits2::eFragmentShader;
    dstAccess = vk::AccessFlagBits2::eShaderSampledRead;
  }

  vk::ImageMemoryBarrier2 barrier{
    .srcStageMask = srcStage,
    .srcAccessMask = srcAccess,
    .dstStageMask = dstStage,
    .dstAccessMask = dstAccess,
    .oldLayout = oldLayout,
    .newLayout = newLayout,
    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .image = *m_image,
    .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1},
  };

  vk::DependencyInfo depInfo{
    .imageMemoryBarrierCount = 1,
    .pImageMemoryBarriers = &barrier,
  };
  cmd.pipelineBarrier2(depInfo);
}

} // namespace cass::engine
