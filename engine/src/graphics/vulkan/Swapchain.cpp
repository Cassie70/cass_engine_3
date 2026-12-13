module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <ranges>
#include <utility>
#include <vector>

module cass.engine.graphics.vulkan.swapchain;

import cass.engine.graphics.vulkan.vulkan_context;
import cass.engine.window.window;

namespace cass::engine {

Swapchain::Swapchain(const VulkanContext &ctx, Window &window)
    : m_ctx(ctx), m_window(window) {
  uint32_t w = 0;
  uint32_t h = 0;
  m_window.getFramebufferSize(w, h);
  create(w, h, nullptr);
}

bool Swapchain::recreate(uint32_t width, uint32_t height) {
  if (width == 0 || height == 0) {
    return false;
  }
  m_ctx.waitIdle();
  m_imageViews.clear();
  vk::raii::SwapchainKHR oldSwapchain = std::move(m_swapchain);
  create(width, height, *oldSwapchain);
  return true;
}

void Swapchain::create(
  uint32_t width, uint32_t height, vk::SwapchainKHR oldSwapchain
) {
  const auto &pd = m_ctx.getPhysicalDevice();
  const auto &surface = m_ctx.getSurface();

  auto capabilities = pd.getSurfaceCapabilitiesKHR(*surface);
  m_extent = chooseExtent(capabilities, width, height);
  uint32_t minImageCount = chooseMinImageCount(capabilities);

  auto availableFormats = pd.getSurfaceFormatsKHR(*surface);
  m_surfaceFormat = chooseSurfaceFormat(availableFormats);

  auto availableModes = pd.getSurfacePresentModesKHR(*surface);
  auto presentMode = choosePresentMode(availableModes);

  vk::SwapchainCreateInfoKHR createInfo{
    .surface = *surface,
    .minImageCount = minImageCount,
    .imageFormat = m_surfaceFormat.format,
    .imageColorSpace = m_surfaceFormat.colorSpace,
    .imageExtent = m_extent,
    .imageArrayLayers = 1,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
    .imageSharingMode = vk::SharingMode::eExclusive,
    .preTransform = capabilities.currentTransform,
    .compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
    .presentMode = presentMode,
    .clipped = vk::True,
    .oldSwapchain = oldSwapchain,
  };

  m_swapchain = vk::raii::SwapchainKHR(m_ctx.getDevice(), createInfo);
  m_images = m_swapchain.getImages();

  m_imageViews.reserve(m_images.size());
  vk::ImageViewCreateInfo viewInfo{
    .viewType = vk::ImageViewType::e2D,
    .format = m_surfaceFormat.format,
    .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1},
  };
  for (vk::Image img : m_images) {
    viewInfo.image = img;
    m_imageViews.emplace_back(m_ctx.getDevice(), viewInfo);
  }
}

uint32_t
Swapchain::chooseMinImageCount(const vk::SurfaceCapabilitiesKHR &capabilities) {
  uint32_t minCount = std::max(3u, capabilities.minImageCount);
  if (
    capabilities.maxImageCount > 0 && minCount > capabilities.maxImageCount
  ) {
    minCount = capabilities.maxImageCount;
  }
  return minCount;
}

vk::SurfaceFormatKHR
Swapchain::chooseSurfaceFormat(const std::vector<vk::SurfaceFormatKHR> &formats) {
  assert(!formats.empty());
  for (const auto &fmt : formats) {
    if (
      (fmt.format == vk::Format::eB8G8R8A8Unorm ||
       fmt.format == vk::Format::eR8G8B8A8Unorm) &&
      fmt.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear
    ) {
      return fmt;
    }
  }
  return formats.front();
}

vk::PresentModeKHR
Swapchain::choosePresentMode(const std::vector<vk::PresentModeKHR> &modes) {
  if (
    std::ranges::any_of(modes, [](vk::PresentModeKHR m) {
      return m == vk::PresentModeKHR::eMailbox;
    })
  ) {
    return vk::PresentModeKHR::eMailbox;
  }
  return vk::PresentModeKHR::eFifo;
}

vk::Extent2D Swapchain::chooseExtent(
  const vk::SurfaceCapabilitiesKHR &capabilities, uint32_t width, uint32_t height
) {
  if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
    return capabilities.currentExtent;
  }
  return {
    std::clamp(
      width, capabilities.minImageExtent.width,
      capabilities.maxImageExtent.width
    ),
    std::clamp(
      height, capabilities.minImageExtent.height,
      capabilities.maxImageExtent.height
    ),
  };
}

} // namespace cass::engine
