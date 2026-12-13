module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <vector>

export module cass.engine.graphics.vulkan.swapchain;

export import cass.engine.graphics.vulkan.vulkan_context;
export import cass.engine.window.window;

export namespace cass::engine {

class Swapchain {
public:
  Swapchain(const VulkanContext &ctx, Window &window);
  ~Swapchain() = default;

  Swapchain(const Swapchain &) = delete;
  Swapchain &operator=(const Swapchain &) = delete;

  bool recreate(uint32_t width, uint32_t height);

  vk::SwapchainKHR getHandle() const { return *m_swapchain; }
  vk::Format getFormat() const { return m_surfaceFormat.format; }
  vk::Extent2D getExtent() const { return m_extent; }
  const std::vector<vk::Image> &getImages() const { return m_images; }
  const std::vector<vk::raii::ImageView> &getImageViews() const {
    return m_imageViews;
  }
  uint32_t getImageCount() const {
    return static_cast<uint32_t>(m_images.size());
  }

private:
  const VulkanContext &m_ctx;
  Window &m_window;
  vk::raii::SwapchainKHR m_swapchain = nullptr;
  std::vector<vk::Image> m_images;
  vk::SurfaceFormatKHR m_surfaceFormat{};
  vk::Extent2D m_extent{};
  std::vector<vk::raii::ImageView> m_imageViews;

  void create(uint32_t width, uint32_t height, vk::SwapchainKHR oldSwapchain);

  static uint32_t
  chooseMinImageCount(const vk::SurfaceCapabilitiesKHR &capabilities);
  static vk::SurfaceFormatKHR
  chooseSurfaceFormat(const std::vector<vk::SurfaceFormatKHR> &formats);
  static vk::PresentModeKHR
  choosePresentMode(const std::vector<vk::PresentModeKHR> &modes);
  static vk::Extent2D chooseExtent(
    const vk::SurfaceCapabilitiesKHR &capabilities, uint32_t width,
    uint32_t height
  );
};

} // namespace cass::engine
