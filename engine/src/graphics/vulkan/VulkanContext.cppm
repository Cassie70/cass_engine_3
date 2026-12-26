module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>
#include <vulkan/vulkan_raii.hpp>

export module cass.engine.graphics.vulkan.vulkan_context;

export import cass.engine.window.window;

export namespace cass::engine {

class VulkanContext {
public:
  explicit VulkanContext(Window &window);
  ~VulkanContext();

  VulkanContext(const VulkanContext &) = delete;
  VulkanContext &operator=(const VulkanContext &) = delete;
  VulkanContext(VulkanContext &&) = delete;
  VulkanContext &operator=(VulkanContext &&) = delete;

  const vk::raii::Context &getContext() const { return m_context; }
  const vk::raii::Instance &getInstance() const { return m_instance; }
  const vk::raii::SurfaceKHR &getSurface() const { return m_surface; }
  const vk::raii::PhysicalDevice &getPhysicalDevice() const {
    return m_physicalDevice;
  }
  const vk::raii::Device &getDevice() const { return m_device; }
  const vk::raii::Queue &getGraphicsQueue() const { return m_graphicsQueue; }
  uint32_t getGraphicsQueueFamily() const { return m_graphicsQueueIndex; }
  const vk::raii::CommandPool &getCommandPool() const { return m_commandPool; }
  uint32_t getMaxBindlessTextures() const { return m_maxBindlessTextures; }

  uint32_t
  findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const;

  void immediateSubmit(
    const std::function<void(vk::raii::CommandBuffer &)> &recordFn
  ) const;

  /// Writes `byteSize` bytes into a reusable host-visible staging buffer (growing
  /// if needed) and returns its Vulkan buffer handle. Valid only until the next
  /// `immediateSubmit` / `uploadToStaging` call.
  vk::Buffer uploadToStaging(const void *data, vk::DeviceSize byteSize) const;

  /// Enables/disables frame-paced deferred destruction while a frame loop runs.
  void setDeferredDeletionActive(bool active) const {
    m_deferredDeletionActive = active;
  }
  bool isDeferredDeletionActive() const { return m_deferredDeletionActive; }
  void deferDeletion(uint32_t frameSlot, std::function<void()> fn) const;
  void deferDeletion(std::function<void()> fn) const;
  void setCurrentFrameSlot(uint32_t frameSlot) const {
    m_currentFrameSlot = frameSlot % kDeletionSlotCount;
  }
  void flushDeferredDeletions(uint32_t frameSlot) const;
  void flushAllDeferredDeletions() const;

  void waitIdle() const;

private:
  static constexpr uint32_t kDeletionSlotCount = 2;

  vk::raii::Context m_context;
  vk::raii::Instance m_instance = nullptr;
  vk::raii::DebugUtilsMessengerEXT m_debugMessenger = nullptr;
  vk::raii::SurfaceKHR m_surface = nullptr;
  vk::raii::PhysicalDevice m_physicalDevice = nullptr;
  vk::raii::Device m_device = nullptr;
  uint32_t m_graphicsQueueIndex = ~0u;
  vk::raii::Queue m_graphicsQueue = nullptr;
  vk::raii::CommandPool m_commandPool = nullptr;
  uint32_t m_maxBindlessTextures = 1024;

  // Reusable upload resources to avoid per-glyph command buffer / fence /
  // staging buffer allocations.
  mutable vk::raii::CommandBuffer m_uploadCmd = nullptr;
  mutable vk::raii::Fence m_uploadFence = nullptr;
  mutable vk::raii::Buffer m_stagingBuffer = nullptr;
  mutable vk::raii::DeviceMemory m_stagingMemory = nullptr;
  mutable vk::DeviceSize m_stagingCapacity = 0;
  mutable void *m_stagingMapped = nullptr;

  mutable bool m_deferredDeletionActive = false;
  mutable uint32_t m_currentFrameSlot = 0;
  mutable std::vector<std::function<void()>> m_deletionQueues[kDeletionSlotCount];

  void createInstance();
  void setupDebugMessenger();
  void createSurface(Window &window);
  void pickPhysicalDevice();
  void createLogicalDevice();
  void createCommandPool();
};

} // namespace cass::engine
