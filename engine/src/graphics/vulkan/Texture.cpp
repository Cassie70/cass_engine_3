module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#define STB_IMAGE_IMPLEMENTATION
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stb_image.h>
#include <stdexcept>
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

vk::Format toVkFormat(TextureFormat format) {
  return format == TextureFormat::R8 ? vk::Format::eR8Unorm
                                     : vk::Format::eR8G8B8A8Unorm;
}

uint32_t formatBytesPerPixel(TextureFormat format) {
  return format == TextureFormat::R8 ? 1u : 4u;
}

} // namespace

VulkanTexture::VulkanTexture(
  const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
  uint32_t width, uint32_t height, TextureFilter filter, TextureWrap wrap,
  TextureFormat format
)
    : m_ctx(ctx), m_registry(registry), m_width(width), m_height(height),
      m_bytesPerPixel(formatBytesPerPixel(format)) {
  const vk::Format vkFormat = toVkFormat(format);
  vk::ImageCreateInfo imageInfo{
    .imageType = vk::ImageType::e2D,
    .format = vkFormat,
    .extent = {width, height, 1},
    .mipLevels = 1,
    .arrayLayers = 1,
    .samples = vk::SampleCountFlagBits::e1,
    .tiling = vk::ImageTiling::eOptimal,
    .usage =
      vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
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
    .format = vkFormat,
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

VulkanTexture::~VulkanTexture() {
  if (m_ctx.isDeferredDeletionActive()) {
    struct RetiredTexture {
      std::weak_ptr<TextureRegistry> registry;
      uint32_t bindlessIndex = 0;
      vk::raii::Sampler sampler = nullptr;
      vk::raii::ImageView imageView = nullptr;
      vk::raii::Image image = nullptr;
      vk::raii::DeviceMemory memory = nullptr;

      RetiredTexture() = default;
      RetiredTexture(RetiredTexture &&) = default;
      RetiredTexture &operator=(RetiredTexture &&) = default;
      RetiredTexture(const RetiredTexture &) = delete;
      RetiredTexture &operator=(const RetiredTexture &) = delete;

      ~RetiredTexture() {
        if (auto reg = registry.lock()) {
          reg->unregisterTexture(bindlessIndex);
        }
      }
    };
    auto retired = std::make_shared<RetiredTexture>();
    retired->registry = std::move(m_registry);
    retired->bindlessIndex = m_bindlessIndex;
    retired->sampler = std::move(m_sampler);
    retired->imageView = std::move(m_imageView);
    retired->image = std::move(m_image);
    retired->memory = std::move(m_memory);
    m_ctx.deferDeletion([retired = std::move(retired)]() mutable {
      retired.reset();
    });
    return;
  }

  m_ctx.waitIdle();
  if (auto reg = m_registry.lock()) {
    reg->unregisterTexture(m_bindlessIndex);
  }
}

std::shared_ptr<VulkanTexture> VulkanTexture::LoadFromFile(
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

std::shared_ptr<VulkanTexture> VulkanTexture::CreateFromRGBA(
  const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
  uint32_t width, uint32_t height, const void *rgbaPixels, TextureFilter filter,
  TextureWrap wrap
) {
  auto tex = std::shared_ptr<VulkanTexture>(
    new VulkanTexture(ctx, registry, width, height, filter, wrap)
  );

  vk::DeviceSize byteSize = static_cast<vk::DeviceSize>(width) * height * 4;
  vk::Buffer staging = ctx.uploadToStaging(rgbaPixels, byteSize);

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
      staging, *tex->m_image, vk::ImageLayout::eTransferDstOptimal, region
    );

    tex->transitionLayout(
      cmd, vk::ImageLayout::eTransferDstOptimal,
      vk::ImageLayout::eShaderReadOnlyOptimal
    );
  });

  return tex;
}

std::shared_ptr<VulkanTexture> VulkanTexture::CreateEmpty(
  const VulkanContext &ctx, const std::shared_ptr<TextureRegistry> &registry,
  uint32_t width, uint32_t height, TextureFilter filter, TextureWrap wrap,
  TextureFormat format
) {
  auto tex = std::shared_ptr<VulkanTexture>(
    new VulkanTexture(ctx, registry, width, height, filter, wrap, format)
  );

  ctx.immediateSubmit([&](vk::raii::CommandBuffer &cmd) {
    tex->transitionLayout(
      cmd, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal
    );
    vk::ClearColorValue clearZero{std::array<float, 4>{0.0f, 0.0f, 0.0f, 0.0f}};
    vk::ImageSubresourceRange range{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1};
    cmd.clearColorImage(
      *tex->m_image, vk::ImageLayout::eTransferDstOptimal, clearZero, range
    );
    tex->transitionLayout(
      cmd, vk::ImageLayout::eTransferDstOptimal,
      vk::ImageLayout::eShaderReadOnlyOptimal
    );
  });

  return tex;
}

void VulkanTexture::updateRegion(
  uint32_t x, uint32_t y, uint32_t width, uint32_t height, const void *pixels
) {
  if (width == 0 || height == 0 || pixels == nullptr) {
    return;
  }
  if (x + width > m_width || y + height > m_height) {
    throw std::out_of_range("Texture::updateRegion out of bounds.");
  }

  vk::DeviceSize byteSize =
    static_cast<vk::DeviceSize>(width) * height * m_bytesPerPixel;
  vk::Buffer staging = m_ctx.uploadToStaging(pixels, byteSize);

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
      staging, *m_image, vk::ImageLayout::eTransferDstOptimal, region
    );

    transitionLayout(
      cmd, vk::ImageLayout::eTransferDstOptimal,
      vk::ImageLayout::eShaderReadOnlyOptimal
    );
  });
}

void VulkanTexture::transitionLayout(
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
