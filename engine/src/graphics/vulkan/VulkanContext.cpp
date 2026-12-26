module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>
#include <vulkan/vulkan_raii.hpp>


module cass.engine.graphics.vulkan.vulkan_context;

import cass.engine.window.window;

namespace cass::engine {

namespace {

const std::vector<const char *> kValidationLayers = {
  "VK_LAYER_KHRONOS_validation"
};

#ifdef NDEBUG
constexpr bool kEnableValidationLayers = false;
#else
constexpr bool kEnableValidationLayers = true;
#endif

VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(
  vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
  vk::DebugUtilsMessageTypeFlagsEXT type,
  const vk::DebugUtilsMessengerCallbackDataEXT *pCallbackData, void *
) {
  if (
    severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError ||
    severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning
  ) {
    std::cerr << "[Vulkan " << to_string(type) << "] "
              << pCallbackData->pMessage << '\n';
  }
  return vk::False;
}

std::vector<const char *> getRequiredInstanceExtensions() {
  uint32_t glfwExtensionCount = 0;
  const char **glfwExtensions =
    glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
  if (glfwExtensions == nullptr) {
    throw std::runtime_error("Failed to get required GLFW Vulkan extensions.");
  }

  std::vector<const char *> extensions(
    glfwExtensions, glfwExtensions + glfwExtensionCount
  );
  if (kEnableValidationLayers) {
    extensions.push_back(vk::EXTDebugUtilsExtensionName);
  }
  return extensions;
}

} // namespace

VulkanContext::VulkanContext(Window &window) {
  createInstance();
  setupDebugMessenger();
  createSurface(window);
  pickPhysicalDevice();
  createLogicalDevice();
  createCommandPool();
}

VulkanContext::~VulkanContext() {
  m_deferredDeletionActive = false;
  waitIdle();
  flushAllDeferredDeletions();
  if (m_stagingMapped != nullptr && *m_stagingMemory) {
    m_stagingMemory.unmapMemory();
    m_stagingMapped = nullptr;
  }
}

void VulkanContext::waitIdle() const {
  if (*m_device) {
    m_device.waitIdle();
  }
}

uint32_t VulkanContext::findMemoryType(
  uint32_t typeFilter, vk::MemoryPropertyFlags properties
) const {
  auto memProperties = m_physicalDevice.getMemoryProperties();
  for (uint32_t i = 0; i < memProperties.memoryTypeCount; ++i) {
    if (
      (typeFilter & (1u << i)) &&
      (memProperties.memoryTypes[i].propertyFlags & properties) == properties
    ) {
      return i;
    }
  }
  throw std::runtime_error("Failed to find suitable Vulkan memory type.");
}

void VulkanContext::immediateSubmit(
  const std::function<void(vk::raii::CommandBuffer &)> &recordFn
) const {
  if (!*m_uploadCmd) {
    vk::CommandBufferAllocateInfo allocInfo{
      .commandPool = *m_commandPool,
      .level = vk::CommandBufferLevel::ePrimary,
      .commandBufferCount = 1,
    };
    m_uploadCmd =
      std::move(vk::raii::CommandBuffers(m_device, allocInfo).front());
  }
  if (!*m_uploadFence) {
    m_uploadFence = vk::raii::Fence(m_device, vk::FenceCreateInfo{});
  }

  m_device.resetFences(*m_uploadFence);
  m_uploadCmd.reset();
  m_uploadCmd.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
  recordFn(m_uploadCmd);
  m_uploadCmd.end();

  vk::SubmitInfo submitInfo{
    .commandBufferCount = 1,
    .pCommandBuffers = &*m_uploadCmd,
  };
  m_graphicsQueue.submit(submitInfo, *m_uploadFence);

  auto res = m_device.waitForFences(*m_uploadFence, vk::True, UINT64_MAX);
  if (res != vk::Result::eSuccess) {
    throw std::runtime_error("Failed while waiting for immediateSubmit fence.");
  }
}

vk::Buffer VulkanContext::uploadToStaging(
  const void *data, vk::DeviceSize byteSize
) const {
  if (byteSize > m_stagingCapacity) {
    if (m_stagingMapped != nullptr && *m_stagingMemory) {
      m_stagingMemory.unmapMemory();
      m_stagingMapped = nullptr;
    }
    const vk::DeviceSize newCap =
      std::max<vk::DeviceSize>(byteSize, std::max<vk::DeviceSize>(256 * 1024, m_stagingCapacity * 2));
    vk::BufferCreateInfo bufferInfo{
      .size = newCap,
      .usage = vk::BufferUsageFlagBits::eTransferSrc,
      .sharingMode = vk::SharingMode::eExclusive,
    };
    m_stagingBuffer = vk::raii::Buffer(m_device, bufferInfo);
    auto memReqs = m_stagingBuffer.getMemoryRequirements();
    vk::MemoryAllocateInfo allocInfo{
      .allocationSize = memReqs.size,
      .memoryTypeIndex = findMemoryType(
        memReqs.memoryTypeBits,
        vk::MemoryPropertyFlagBits::eHostVisible |
          vk::MemoryPropertyFlagBits::eHostCoherent
      ),
    };
    m_stagingMemory = vk::raii::DeviceMemory(m_device, allocInfo);
    m_stagingBuffer.bindMemory(*m_stagingMemory, 0);
    m_stagingMapped = m_stagingMemory.mapMemory(0, newCap);
    m_stagingCapacity = newCap;
  }
  if (data != nullptr && byteSize > 0) {
    std::memcpy(m_stagingMapped, data, static_cast<size_t>(byteSize));
  }
  return *m_stagingBuffer;
}

void VulkanContext::deferDeletion(
  uint32_t frameSlot, std::function<void()> fn
) const {
  m_deletionQueues[frameSlot % kDeletionSlotCount].push_back(std::move(fn));
}

void VulkanContext::deferDeletion(std::function<void()> fn) const {
  deferDeletion(m_currentFrameSlot, std::move(fn));
}

void VulkanContext::flushDeferredDeletions(uint32_t frameSlot) const {
  auto &queue = m_deletionQueues[frameSlot % kDeletionSlotCount];
  if (queue.empty()) {
    return;
  }
  std::vector<std::function<void()>> pending;
  pending.swap(queue);
  for (auto &fn : pending) {
    fn();
  }
}

void VulkanContext::flushAllDeferredDeletions() const {
  for (uint32_t i = 0; i < kDeletionSlotCount; ++i) {
    flushDeferredDeletions(i);
  }
}

void VulkanContext::createInstance() {
  constexpr vk::ApplicationInfo appInfo{
    .pApplicationName = "Cass Engine App",
    .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
    .pEngineName = "Cass Engine",
    .engineVersion = VK_MAKE_VERSION(1, 0, 0),
    .apiVersion = vk::ApiVersion14,
  };

  auto requiredExtensions = getRequiredInstanceExtensions();
  auto extensionProperties = m_context.enumerateInstanceExtensionProperties();
  for (const auto *requiredExtension : requiredExtensions) {
    bool found = std::ranges::any_of(
      extensionProperties, [requiredExtension](const auto &ext) {
        return std::strcmp(ext.extensionName, requiredExtension) == 0;
      }
    );
    if (!found) {
      throw std::runtime_error(
        std::string("Required Vulkan instance extension not supported: ") +
        requiredExtension
      );
    }
  }

  bool useValidation = kEnableValidationLayers;
  if (useValidation) {
    auto availableLayers = m_context.enumerateInstanceLayerProperties();
    for (const auto *requiredLayer : kValidationLayers) {
      bool found = std::ranges::any_of(
        availableLayers, [requiredLayer](const auto &layer) {
          return std::strcmp(layer.layerName, requiredLayer) == 0;
        }
      );
      if (!found) {
        std::cerr
          << "Warning: Vulkan validation layer not available, disabling.\n";
        useValidation = false;
        break;
      }
    }
  }

  vk::InstanceCreateInfo createInfo{
    .pApplicationInfo = &appInfo,
    .enabledLayerCount =
      useValidation ? static_cast<uint32_t>(kValidationLayers.size()) : 0u,
    .ppEnabledLayerNames = useValidation ? kValidationLayers.data() : nullptr,
    .enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size()),
    .ppEnabledExtensionNames = requiredExtensions.data(),
  };

  m_instance = vk::raii::Instance(m_context, createInfo);
}

void VulkanContext::setupDebugMessenger() {
  if (!kEnableValidationLayers) {
    return;
  }

  auto availableLayers = m_context.enumerateInstanceLayerProperties();
  bool hasValidation =
    std::ranges::any_of(availableLayers, [](const auto &layer) {
      return std::strcmp(layer.layerName, kValidationLayers[0]) == 0;
    });
  if (!hasValidation) {
    return;
  }

  vk::DebugUtilsMessengerCreateInfoEXT createInfo{
    .messageSeverity = vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
                       vk::DebugUtilsMessageSeverityFlagBitsEXT::eError,
    .messageType = vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
                   vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance |
                   vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation,
    .pfnUserCallback = &debugCallback,
  };
  m_debugMessenger = m_instance.createDebugUtilsMessengerEXT(createInfo);
}

void VulkanContext::createSurface(Window &window) {
  VkSurfaceKHR rawSurface = VK_NULL_HANDLE;
  if (
    glfwCreateWindowSurface(
      *m_instance, static_cast<GLFWwindow *>(window.nativeHandle()), nullptr,
      &rawSurface
    ) != VK_SUCCESS
  ) {
    throw std::runtime_error("Failed to create window surface.");
  }
  m_surface = vk::raii::SurfaceKHR(m_instance, rawSurface);
}

void VulkanContext::pickPhysicalDevice() {
  auto physicalDevices = m_instance.enumeratePhysicalDevices();
  if (physicalDevices.empty()) {
    throw std::runtime_error("Failed to find GPUs with Vulkan support.");
  }

  std::multimap<uint32_t, vk::raii::PhysicalDevice> candidates;

  for (const auto &pd : physicalDevices) {
    auto props = pd.getProperties();
    auto feats = pd.getFeatures2<
      vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan11Features,
      vk::PhysicalDeviceVulkan12Features, vk::PhysicalDeviceVulkan13Features>();

    const auto &v12 = feats.get<vk::PhysicalDeviceVulkan12Features>();
    const auto &v13 = feats.get<vk::PhysicalDeviceVulkan13Features>();

    if (
      !v13.dynamicRendering || !v13.synchronization2 ||
      !v12.descriptorIndexing || !v12.runtimeDescriptorArray ||
      !v12.descriptorBindingPartiallyBound ||
      !v12.descriptorBindingSampledImageUpdateAfterBind ||
      !v12.shaderSampledImageArrayNonUniformIndexing
    ) {
      continue;
    }

    auto qfProps = pd.getQueueFamilyProperties();
    bool hasGraphicsPresent = false;
    for (uint32_t i = 0; i < qfProps.size(); ++i) {
      if (
        (qfProps[i].queueFlags & vk::QueueFlagBits::eGraphics) &&
        pd.getSurfaceSupportKHR(i, *m_surface)
      ) {
        hasGraphicsPresent = true;
        break;
      }
    }
    if (!hasGraphicsPresent) {
      continue;
    }

    uint32_t score = 1;
    if (props.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
      score += 10000;
    } else if (props.deviceType == vk::PhysicalDeviceType::eIntegratedGpu) {
      score += 1000;
    }
    score += props.limits.maxImageDimension2D / 1024;
    candidates.emplace(score, pd);
  }

  if (candidates.empty()) {
    throw std::runtime_error(
      "Failed to find a GPU supporting Vulkan 1.3 dynamic rendering + bindless "
      "descriptors."
    );
  }

  m_physicalDevice = candidates.rbegin()->second;
  auto props = m_physicalDevice.getProperties();
  uint32_t maxSampled = props.limits.maxPerStageDescriptorSampledImages;
  m_maxBindlessTextures = std::clamp(maxSampled / 2u, 64u, 2048u);
}

void VulkanContext::createLogicalDevice() {
  auto qfProps = m_physicalDevice.getQueueFamilyProperties();
  m_graphicsQueueIndex = ~0u;
  for (uint32_t i = 0; i < qfProps.size(); ++i) {
    if (
      (qfProps[i].queueFlags & vk::QueueFlagBits::eGraphics) &&
      m_physicalDevice.getSurfaceSupportKHR(i, *m_surface)
    ) {
      m_graphicsQueueIndex = i;
      break;
    }
  }
  if (m_graphicsQueueIndex == ~0u) {
    throw std::runtime_error(
      "Could not find a queue family supporting graphics and present."
    );
  }

  vk::StructureChain<
    vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan11Features,
    vk::PhysicalDeviceVulkan12Features, vk::PhysicalDeviceVulkan13Features,
    vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>
    featureChain = {
      {},
      {.shaderDrawParameters = vk::True},
      {
        .descriptorIndexing = vk::True,
        .shaderSampledImageArrayNonUniformIndexing = vk::True,
        .descriptorBindingSampledImageUpdateAfterBind = vk::True,
        .descriptorBindingPartiallyBound = vk::True,
        .descriptorBindingVariableDescriptorCount = vk::True,
        .runtimeDescriptorArray = vk::True,
      },
      {.synchronization2 = vk::True, .dynamicRendering = vk::True},
      {.extendedDynamicState = vk::True},
    };

  const std::vector<const char *> deviceExtensions = {
    vk::KHRSwapchainExtensionName,
  };

  float queuePriority = 1.0f;
  vk::DeviceQueueCreateInfo queueCreateInfo{
    .queueFamilyIndex = m_graphicsQueueIndex,
    .queueCount = 1,
    .pQueuePriorities = &queuePriority,
  };

  vk::DeviceCreateInfo deviceCreateInfo{
    .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
    .queueCreateInfoCount = 1,
    .pQueueCreateInfos = &queueCreateInfo,
    .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
    .ppEnabledExtensionNames = deviceExtensions.data(),
  };

  m_device = vk::raii::Device(m_physicalDevice, deviceCreateInfo);
  m_graphicsQueue = vk::raii::Queue(m_device, m_graphicsQueueIndex, 0);
}

void VulkanContext::createCommandPool() {
  vk::CommandPoolCreateInfo poolInfo{
    .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
    .queueFamilyIndex = m_graphicsQueueIndex,
  };
  m_commandPool = vk::raii::CommandPool(m_device, poolInfo);
}

} // namespace cass::engine
