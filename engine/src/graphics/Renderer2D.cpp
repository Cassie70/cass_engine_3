module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>
#include <vulkan/vulkan_raii.hpp>

module cass.engine.graphics.renderer2d;

import cass.engine.graphics.vulkan.swapchain;
import cass.engine.graphics.vulkan.texture_registry;
import cass.engine.graphics.vulkan.vulkan_context;
import cass.engine.window.window;

namespace cass::engine {

namespace {

constexpr uint32_t kInitialInstanceCapacity = 16384;

struct DrawPushConstants {
  Matrix4<float> viewProj;
  uint32_t instanceOffset;
};

std::vector<char> readBinaryFile(const std::filesystem::path &path) {
  std::ifstream file(path, std::ios::ate | std::ios::binary);
  if (!file.is_open()) {
    throw std::runtime_error("Failed to open shader file: " + path.string());
  }
  auto size = static_cast<size_t>(file.tellg());
  std::vector<char> buffer(size);
  file.seekg(0, std::ios::beg);
  file.read(buffer.data(), static_cast<std::streamsize>(size));
  return buffer;
}

} // namespace

Renderer2D::Renderer2D(
  const VulkanContext &ctx, Swapchain &swapchain, Window &window
)
    : m_ctx(ctx), m_swapchain(swapchain), m_window(window) {
  m_textureRegistry = std::make_shared<TextureRegistry>(m_ctx);

  const uint8_t whitePixel[4] = {255, 255, 255, 255};
  m_whiteTexture = VulkanTexture::CreateFromRGBA(
    m_ctx, m_textureRegistry, 1, 1, whitePixel, TextureFilter::Nearest,
    TextureWrap::ClampToEdge
  );

  createPipeline();
  createFrameResources();
  createRenderFinishedSemaphores();
  m_ctx.setDeferredDeletionActive(true);
}

Renderer2D::~Renderer2D() {
  m_ctx.setDeferredDeletionActive(false);
  m_ctx.waitIdle();
  m_ctx.flushAllDeferredDeletions();
}

Vector2<float> Renderer2D::getViewportSize() const {
  auto ext = m_swapchain.getExtent();
  return {static_cast<float>(ext.width), static_cast<float>(ext.height)};
}

void Renderer2D::createPipeline() {
  vk::DescriptorSetLayoutBinding ssboBinding{
    .binding = 0,
    .descriptorType = vk::DescriptorType::eStorageBuffer,
    .descriptorCount = 1,
    .stageFlags =
      vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
  };
  vk::DescriptorSetLayoutCreateInfo ssboLayoutInfo{
    .bindingCount = 1,
    .pBindings = &ssboBinding,
  };
  m_instanceSetLayout =
    vk::raii::DescriptorSetLayout(m_ctx.getDevice(), ssboLayoutInfo);

  std::array<vk::DescriptorSetLayout, 2> setLayouts = {
    m_textureRegistry->getDescriptorSetLayout(),
    *m_instanceSetLayout,
  };

  vk::PushConstantRange pushRange{
    .stageFlags = vk::ShaderStageFlagBits::eVertex,
    .offset = 0,
    .size = sizeof(DrawPushConstants),
  };

  vk::PipelineLayoutCreateInfo layoutInfo{
    .setLayoutCount = static_cast<uint32_t>(setLayouts.size()),
    .pSetLayouts = setLayouts.data(),
    .pushConstantRangeCount = 1,
    .pPushConstantRanges = &pushRange,
  };
  m_pipelineLayout = vk::raii::PipelineLayout(m_ctx.getDevice(), layoutInfo);

  auto shaderCode = readBinaryFile(
    std::filesystem::path(CASS_SHADER_DIRECTORY) / "renderer2d.spv"
  );
  vk::ShaderModuleCreateInfo moduleInfo{
    .codeSize = shaderCode.size(),
    .pCode = reinterpret_cast<const uint32_t *>(shaderCode.data()),
  };
  vk::raii::ShaderModule shaderModule(m_ctx.getDevice(), moduleInfo);

  vk::PipelineShaderStageCreateInfo stages[2] = {
    {
      .stage = vk::ShaderStageFlagBits::eVertex,
      .module = *shaderModule,
      .pName = "vertMain",
    },
    {
      .stage = vk::ShaderStageFlagBits::eFragment,
      .module = *shaderModule,
      .pName = "fragMain",
    },
  };

  vk::PipelineVertexInputStateCreateInfo vertexInput{};
  vk::PipelineInputAssemblyStateCreateInfo inputAssembly{
    .topology = vk::PrimitiveTopology::eTriangleList,
  };
  vk::PipelineViewportStateCreateInfo viewportState{
    .viewportCount = 1,
    .scissorCount = 1,
  };
  vk::PipelineRasterizationStateCreateInfo rasterizer{
    .depthClampEnable = vk::False,
    .rasterizerDiscardEnable = vk::False,
    .polygonMode = vk::PolygonMode::eFill,
    .cullMode = vk::CullModeFlagBits::eNone,
    .frontFace = vk::FrontFace::eClockwise,
    .depthBiasEnable = vk::False,
    .lineWidth = 1.0f,
  };
  vk::PipelineMultisampleStateCreateInfo multisampling{
    .rasterizationSamples = vk::SampleCountFlagBits::e1,
  };

  vk::PipelineColorBlendAttachmentState blendAttachment{
    .blendEnable = vk::True,
    .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
    .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
    .colorBlendOp = vk::BlendOp::eAdd,
    .srcAlphaBlendFactor = vk::BlendFactor::eOne,
    .dstAlphaBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
    .alphaBlendOp = vk::BlendOp::eAdd,
    .colorWriteMask =
      vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
      vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA,
  };
  vk::PipelineColorBlendStateCreateInfo colorBlending{
    .logicOpEnable = vk::False,
    .attachmentCount = 1,
    .pAttachments = &blendAttachment,
  };

  std::array<vk::DynamicState, 2> dynamicStates = {
    vk::DynamicState::eViewport,
    vk::DynamicState::eScissor,
  };
  vk::PipelineDynamicStateCreateInfo dynamicState{
    .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
    .pDynamicStates = dynamicStates.data(),
  };

  vk::Format colorFormat = m_swapchain.getFormat();
  vk::StructureChain<
    vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo>
    pipelineChain = {
      {
        .stageCount = 2,
        .pStages = stages,
        .pVertexInputState = &vertexInput,
        .pInputAssemblyState = &inputAssembly,
        .pViewportState = &viewportState,
        .pRasterizationState = &rasterizer,
        .pMultisampleState = &multisampling,
        .pColorBlendState = &colorBlending,
        .pDynamicState = &dynamicState,
        .layout = *m_pipelineLayout,
        .renderPass = nullptr,
      },
      {
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &colorFormat,
      },
    };

  m_pipeline = vk::raii::Pipeline(
    m_ctx.getDevice(), nullptr,
    pipelineChain.get<vk::GraphicsPipelineCreateInfo>()
  );
}

void Renderer2D::createFrameResources() {
  vk::DescriptorPoolSize poolSize{
    .type = vk::DescriptorType::eStorageBuffer,
    .descriptorCount = kMaxFramesInFlight,
  };
  vk::DescriptorPoolCreateInfo poolInfo{
    .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
    .maxSets = kMaxFramesInFlight,
    .poolSizeCount = 1,
    .pPoolSizes = &poolSize,
  };
  m_instancePool = vk::raii::DescriptorPool(m_ctx.getDevice(), poolInfo);

  std::vector<vk::DescriptorSetLayout> layouts(
    kMaxFramesInFlight, *m_instanceSetLayout
  );
  vk::DescriptorSetAllocateInfo setAlloc{
    .descriptorPool = *m_instancePool,
    .descriptorSetCount = kMaxFramesInFlight,
    .pSetLayouts = layouts.data(),
  };
  auto sets = vk::raii::DescriptorSets(m_ctx.getDevice(), setAlloc);

  vk::CommandBufferAllocateInfo cmdAlloc{
    .commandPool = *m_ctx.getCommandPool(),
    .level = vk::CommandBufferLevel::ePrimary,
    .commandBufferCount = kMaxFramesInFlight,
  };
  auto cmdBuffers = vk::raii::CommandBuffers(m_ctx.getDevice(), cmdAlloc);

  m_frames.resize(kMaxFramesInFlight);
  for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
    auto &f = m_frames[i];
    f.commandBuffer = std::move(cmdBuffers[i]);
    f.inFlightFence = vk::raii::Fence(
      m_ctx.getDevice(), {.flags = vk::FenceCreateFlagBits::eSignaled}
    );
    f.imageAvailableSemaphore =
      vk::raii::Semaphore(m_ctx.getDevice(), vk::SemaphoreCreateInfo{});
    f.instanceSet = std::move(sets[i]);
    ensureFrameBufferCapacity(f, kInitialInstanceCapacity);
  }
}

void Renderer2D::createRenderFinishedSemaphores() {
  m_renderFinishedSemaphores.clear();
  uint32_t count = m_swapchain.getImageCount();
  m_renderFinishedSemaphores.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    m_renderFinishedSemaphores.emplace_back(
      m_ctx.getDevice(), vk::SemaphoreCreateInfo{}
    );
  }
}

void Renderer2D::ensureFrameBufferCapacity(
  FrameResources &frame, uint32_t requiredCount
) {
  if (requiredCount <= frame.instanceCapacity) {
    return;
  }

  uint32_t newCap = std::max(requiredCount, frame.instanceCapacity * 2u);
  newCap = std::max(newCap, kInitialInstanceCapacity);

  frame.instanceBuffer = GpuBuffer(
    m_ctx, static_cast<vk::DeviceSize>(newCap) * sizeof(DrawInstanceData),
    vk::BufferUsageFlagBits::eStorageBuffer,
    vk::MemoryPropertyFlagBits::eHostVisible |
      vk::MemoryPropertyFlagBits::eHostCoherent
  );
  frame.instanceBuffer.map();
  frame.instanceCapacity = newCap;

  vk::DescriptorBufferInfo bufInfo{
    .buffer = frame.instanceBuffer.getBuffer(),
    .offset = 0,
    .range = frame.instanceBuffer.getSize(),
  };
  vk::WriteDescriptorSet write{
    .dstSet = *frame.instanceSet,
    .dstBinding = 0,
    .dstArrayElement = 0,
    .descriptorCount = 1,
    .descriptorType = vk::DescriptorType::eStorageBuffer,
    .pBufferInfo = &bufInfo,
  };
  m_ctx.getDevice().updateDescriptorSets(write, nullptr);
}

vk::Rect2D Renderer2D::currentScissor() const {
  if (!m_clipStack.empty()) {
    return m_clipStack.back();
  }
  return vk::Rect2D{{0, 0}, m_swapchain.getExtent()};
}

void Renderer2D::beginFrame() {
  m_submitted.clear();
  m_sortKeys.clear();
  m_batches.clear();
  m_clipStack.clear();

  auto ext = m_swapchain.getExtent();
  m_currentViewProj = Camera2D::MakeScreenOrtho(
    static_cast<float>(ext.width), static_cast<float>(ext.height)
  );

  m_batches.push_back(
    DrawBatch{
      .viewProj = m_currentViewProj,
      .scissor = currentScissor(),
      .startIndex = 0,
      .count = 0,
    }
  );
}

void Renderer2D::startNewBatchIfNeeded() {
  auto scissor = currentScissor();
  if (!m_batches.empty()) {
    auto &back = m_batches.back();
    bool sameView =
      std::memcmp(&back.viewProj, &m_currentViewProj, sizeof(Matrix4<float>)) == 0;
    bool sameScissor = (back.scissor == scissor);
    if (sameView && sameScissor) {
      return;
    }
    if (back.count == 0) {
      back.viewProj = m_currentViewProj;
      back.scissor = scissor;
      return;
    }
  }

  m_batches.push_back(
    DrawBatch{
      .viewProj = m_currentViewProj,
      .scissor = scissor,
      .startIndex = static_cast<uint32_t>(m_submitted.size()),
      .count = 0,
    }
  );
}

void Renderer2D::setCamera(const Camera2D &camera) {
  auto ext = m_swapchain.getExtent();
  m_currentViewProj = camera.getViewProjection(
    static_cast<float>(ext.width), static_cast<float>(ext.height)
  );
  startNewBatchIfNeeded();
}

void Renderer2D::resetCamera() {
  auto ext = m_swapchain.getExtent();
  m_currentViewProj = Camera2D::MakeScreenOrtho(
    static_cast<float>(ext.width), static_cast<float>(ext.height)
  );
  startNewBatchIfNeeded();
}

void Renderer2D::beginOverlayPass() {
  if (m_batches.empty() || m_batches.back().count == 0) {
    return;
  }
  m_batches.push_back(
    DrawBatch{
      .viewProj = m_currentViewProj,
      .scissor = currentScissor(),
      .startIndex = static_cast<uint32_t>(m_submitted.size()),
      .count = 0,
    }
  );
}

void Renderer2D::pushClipRect(const RectF &rect) {
  auto ext = m_swapchain.getExtent();
  int32_t x0 = std::max(0, static_cast<int32_t>(std::floor(rect.x)));
  int32_t y0 = std::max(0, static_cast<int32_t>(std::floor(rect.y)));
  int32_t x1 = std::min(
    static_cast<int32_t>(ext.width),
    static_cast<int32_t>(std::ceil(rect.x + rect.width))
  );
  int32_t y1 = std::min(
    static_cast<int32_t>(ext.height),
    static_cast<int32_t>(std::ceil(rect.y + rect.height))
  );

  if (!m_clipStack.empty()) {
    const auto &prev = m_clipStack.back();
    x0 = std::max(x0, prev.offset.x);
    y0 = std::max(y0, prev.offset.y);
    x1 = std::min(x1, prev.offset.x + static_cast<int32_t>(prev.extent.width));
    y1 = std::min(y1, prev.offset.y + static_cast<int32_t>(prev.extent.height));
  }

  vk::Rect2D scissor{
    .offset = {x0, y0},
    .extent = {
      static_cast<uint32_t>(std::max(0, x1 - x0)),
      static_cast<uint32_t>(std::max(0, y1 - y0)),
    },
  };
  m_clipStack.push_back(scissor);
  startNewBatchIfNeeded();
}

void Renderer2D::popClipRect() {
  if (!m_clipStack.empty()) {
    m_clipStack.pop_back();
    startNewBatchIfNeeded();
  }
}

void Renderer2D::submitInstance(const DrawInstanceData &data, float layer) {
  if (m_batches.empty()) {
    startNewBatchIfNeeded();
  }
  auto &batch = m_batches.back();
  if (batch.count > 0 && layer < batch.lastLayer) {
    batch.needsSort = true;
  }
  batch.lastLayer = layer;
  batch.count += 1;

  const uint32_t idx = static_cast<uint32_t>(m_submitted.size());
  m_submitted.push_back(data);
  m_sortKeys.push_back(
    InstanceSortKey{.layer = layer, .order = idx, .dataIndex = idx}
  );
}

void Renderer2D::handleSwapchainResize() {
  uint32_t w = 0;
  uint32_t h = 0;
  m_window.getFramebufferSize(w, h);
  if (w == 0 || h == 0) {
    return;
  }
  if (m_swapchain.recreate(w, h)) {
    createRenderFinishedSemaphores();
    m_window.resetResizedFlag();
  }
}

void Renderer2D::endFrameAndPresent() {
  uint32_t fbW = 0;
  uint32_t fbH = 0;
  m_window.getFramebufferSize(fbW, fbH);
  if (fbW == 0 || fbH == 0) {
    return;
  }

  if (m_window.wasResized()) {
    handleSwapchainResize();
    return;
  }

  auto &frame = m_frames[m_currentFrame];
  auto fenceRes =
    m_ctx.getDevice().waitForFences(*frame.inFlightFence, vk::True, UINT64_MAX);
  if (fenceRes != vk::Result::eSuccess) {
    throw std::runtime_error("Failed waiting for frame fence.");
  }
  m_ctx.setCurrentFrameSlot(m_currentFrame);
  m_ctx.flushDeferredDeletions(m_currentFrame);

  if (!m_swapchain.getHandle()) {
    handleSwapchainResize();
    return;
  }

  vk::Result acquireRes = vk::Result::eSuccess;
  uint32_t imageIndex = 0;
  try {
    auto [res, idx] = m_ctx.getDevice().acquireNextImage2KHR(
      vk::AcquireNextImageInfoKHR{
        .swapchain = m_swapchain.getHandle(),
        .timeout = UINT64_MAX,
        .semaphore = *frame.imageAvailableSemaphore,
        .deviceMask = 1,
      }
    );
    acquireRes = res;
    imageIndex = idx;
  } catch (const vk::OutOfDateKHRError &) {
    handleSwapchainResize();
    return;
  }

  if (acquireRes == vk::Result::eErrorOutOfDateKHR) {
    handleSwapchainResize();
    return;
  }

  // Sort compact 12-byte keys where needed and write directly into the mapped
  // frame SSBO to avoid intermediate packing copies.
  const uint32_t totalInstances = static_cast<uint32_t>(m_submitted.size());
  if (totalInstances > 0) {
    ensureFrameBufferCapacity(frame, totalInstances);
    auto *dst = static_cast<DrawInstanceData *>(frame.instanceBuffer.map());
    for (const auto &batch : m_batches) {
      if (batch.count == 0) {
        continue;
      }
      if (!batch.needsSort) {
        std::memcpy(
          dst + batch.startIndex, m_submitted.data() + batch.startIndex,
          static_cast<size_t>(batch.count) * sizeof(DrawInstanceData)
        );
        continue;
      }
      auto beginIt = m_sortKeys.begin() + batch.startIndex;
      auto endIt = beginIt + batch.count;
      std::sort(
        beginIt, endIt,
        [](const InstanceSortKey &a, const InstanceSortKey &b) {
          if (a.layer != b.layer) {
            return a.layer < b.layer;
          }
          return a.order < b.order;
        }
      );
      for (uint32_t i = 0; i < batch.count; ++i) {
        dst[batch.startIndex + i] = m_submitted[beginIt[i].dataIndex];
      }
    }
  }

  m_ctx.getDevice().resetFences(*frame.inFlightFence);
  recordCommandBuffer(frame, imageIndex, totalInstances);

  vk::PipelineStageFlags waitStage =
    vk::PipelineStageFlagBits::eColorAttachmentOutput;
  vk::Semaphore renderFinished = *m_renderFinishedSemaphores[imageIndex];

  vk::SubmitInfo submitInfo{
    .waitSemaphoreCount = 1,
    .pWaitSemaphores = &*frame.imageAvailableSemaphore,
    .pWaitDstStageMask = &waitStage,
    .commandBufferCount = 1,
    .pCommandBuffers = &*frame.commandBuffer,
    .signalSemaphoreCount = 1,
    .pSignalSemaphores = &renderFinished,
  };
  m_ctx.getGraphicsQueue().submit(submitInfo, *frame.inFlightFence);

  vk::SwapchainKHR scHandle = m_swapchain.getHandle();
  vk::PresentInfoKHR presentInfo{
    .waitSemaphoreCount = 1,
    .pWaitSemaphores = &renderFinished,
    .swapchainCount = 1,
    .pSwapchains = &scHandle,
    .pImageIndices = &imageIndex,
  };

  vk::Result presentRes = vk::Result::eSuccess;
  try {
    presentRes = m_ctx.getGraphicsQueue().presentKHR(presentInfo);
  } catch (const vk::OutOfDateKHRError &) {
    presentRes = vk::Result::eErrorOutOfDateKHR;
  }

  if (
    presentRes == vk::Result::eErrorOutOfDateKHR ||
    presentRes == vk::Result::eSuboptimalKHR || m_window.wasResized()
  ) {
    handleSwapchainResize();
  }

  m_currentFrame = (m_currentFrame + 1) % kMaxFramesInFlight;
}

void Renderer2D::recordCommandBuffer(
  FrameResources &frame, uint32_t imageIndex, uint32_t instanceCount
) {
  auto &cmd = frame.commandBuffer;
  cmd.reset();
  cmd.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});

  vk::Image swapImage = m_swapchain.getImages()[imageIndex];
  auto extent = m_swapchain.getExtent();

  transitionSwapchainImage(
    cmd, swapImage, vk::ImageLayout::eUndefined,
    vk::ImageLayout::eColorAttachmentOptimal, {},
    vk::AccessFlagBits2::eColorAttachmentWrite,
    vk::PipelineStageFlagBits2::eColorAttachmentOutput,
    vk::PipelineStageFlagBits2::eColorAttachmentOutput
  );

  vk::ClearValue clearValue = vk::ClearColorValue(
    m_clearColor.r, m_clearColor.g, m_clearColor.b, m_clearColor.a
  );

  vk::RenderingAttachmentInfo colorAttachment{
    .imageView = *m_swapchain.getImageViews()[imageIndex],
    .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
    .loadOp = vk::AttachmentLoadOp::eClear,
    .storeOp = vk::AttachmentStoreOp::eStore,
    .clearValue = clearValue,
  };

  vk::RenderingInfo renderingInfo{
    .renderArea = {{0, 0}, extent},
    .layerCount = 1,
    .colorAttachmentCount = 1,
    .pColorAttachments = &colorAttachment,
  };

  cmd.beginRendering(renderingInfo);
  cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_pipeline);

  cmd.setViewport(
    0, vk::Viewport{
         0.0f,
         0.0f,
         static_cast<float>(extent.width),
         static_cast<float>(extent.height),
         0.0f,
         1.0f,
       }
  );

  std::array<vk::DescriptorSet, 2> descSets = {
    m_textureRegistry->getDescriptorSet(),
    *frame.instanceSet,
  };
  cmd.bindDescriptorSets(
    vk::PipelineBindPoint::eGraphics, *m_pipelineLayout, 0, descSets, nullptr
  );

  uint32_t drawCalls = 0;
  for (const auto &batch : m_batches) {
    if (
      batch.count == 0 || batch.scissor.extent.width == 0 ||
      batch.scissor.extent.height == 0
    ) {
      continue;
    }
    cmd.setScissor(0, batch.scissor);
    DrawPushConstants pushConstants{
      .viewProj = batch.viewProj,
      .instanceOffset = batch.startIndex,
    };
    cmd.pushConstants<DrawPushConstants>(
      *m_pipelineLayout, vk::ShaderStageFlagBits::eVertex, 0, pushConstants
    );
    cmd.draw(6, batch.count, 0, 0);
    ++drawCalls;
  }

  cmd.endRendering();

  transitionSwapchainImage(
    cmd, swapImage, vk::ImageLayout::eColorAttachmentOptimal,
    vk::ImageLayout::ePresentSrcKHR, vk::AccessFlagBits2::eColorAttachmentWrite,
    {}, vk::PipelineStageFlagBits2::eColorAttachmentOutput,
    vk::PipelineStageFlagBits2::eBottomOfPipe
  );

  cmd.end();

  m_lastFrameStats = RenderStats{
    .drawCalls = drawCalls,
    .instanceCount = instanceCount,
    .activeTextures = m_textureRegistry->getActiveCount(),
  };
}

void Renderer2D::transitionSwapchainImage(
  vk::raii::CommandBuffer &cmd, vk::Image image, vk::ImageLayout oldLayout,
  vk::ImageLayout newLayout, vk::AccessFlags2 srcAccess,
  vk::AccessFlags2 dstAccess, vk::PipelineStageFlags2 srcStage,
  vk::PipelineStageFlags2 dstStage
) {
  vk::ImageMemoryBarrier2 barrier{
    .srcStageMask = srcStage,
    .srcAccessMask = srcAccess,
    .dstStageMask = dstStage,
    .dstAccessMask = dstAccess,
    .oldLayout = oldLayout,
    .newLayout = newLayout,
    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .image = image,
    .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1},
  };
  vk::DependencyInfo depInfo{
    .imageMemoryBarrierCount = 1,
    .pImageMemoryBarriers = &barrier,
  };
  cmd.pipelineBarrier2(depInfo);
}

VulkanTextureHandle Renderer2D::loadTexture(
  const std::filesystem::path &path, TextureFilter filter, TextureWrap wrap
) {
  return VulkanTexture::LoadFromFile(
    m_ctx, m_textureRegistry, path, filter, wrap
  );
}

VulkanTextureHandle Renderer2D::createTexture(
  uint32_t width, uint32_t height, const void *rgbaPixels, TextureFilter filter,
  TextureWrap wrap
) {
  return VulkanTexture::CreateFromRGBA(
    m_ctx, m_textureRegistry, width, height, rgbaPixels, filter, wrap
  );
}

VulkanTextureHandle Renderer2D::createEmptyTexture(
  uint32_t width, uint32_t height, TextureFilter filter, TextureWrap wrap,
  TextureFormat format
) {
  return VulkanTexture::CreateEmpty(
    m_ctx, m_textureRegistry, width, height, filter, wrap, format
  );
}

} // namespace cass::engine
