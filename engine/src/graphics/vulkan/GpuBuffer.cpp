module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <utility>

module cass.engine.graphics.vulkan.gpu_buffer;

import cass.engine.graphics.vulkan.vulkan_context;

namespace cass::engine {

GpuBuffer::GpuBuffer(
  const VulkanContext &ctx, vk::DeviceSize size, vk::BufferUsageFlags usage,
  vk::MemoryPropertyFlags memoryProperties
)
    : m_size(size) {
  vk::BufferCreateInfo bufferInfo{
    .size = size,
    .usage = usage,
    .sharingMode = vk::SharingMode::eExclusive,
  };
  m_buffer = vk::raii::Buffer(ctx.getDevice(), bufferInfo);

  auto memReqs = m_buffer.getMemoryRequirements();
  vk::MemoryAllocateInfo allocInfo{
    .allocationSize = memReqs.size,
    .memoryTypeIndex =
      ctx.findMemoryType(memReqs.memoryTypeBits, memoryProperties),
  };
  m_memory = vk::raii::DeviceMemory(ctx.getDevice(), allocInfo);
  m_buffer.bindMemory(*m_memory, 0);
}

GpuBuffer::~GpuBuffer() { unmap(); }

GpuBuffer::GpuBuffer(GpuBuffer &&other) noexcept
    : m_buffer(std::move(other.m_buffer)), m_memory(std::move(other.m_memory)),
      m_size(std::exchange(other.m_size, 0)),
      m_mappedPtr(std::exchange(other.m_mappedPtr, nullptr)) {}

GpuBuffer &GpuBuffer::operator=(GpuBuffer &&other) noexcept {
  if (this != &other) {
    unmap();
    m_buffer = std::move(other.m_buffer);
    m_memory = std::move(other.m_memory);
    m_size = std::exchange(other.m_size, 0);
    m_mappedPtr = std::exchange(other.m_mappedPtr, nullptr);
  }
  return *this;
}

void *GpuBuffer::map() {
  if (m_mappedPtr == nullptr && *m_memory) {
    m_mappedPtr = m_memory.mapMemory(0, m_size);
  }
  return m_mappedPtr;
}

void GpuBuffer::unmap() {
  if (m_mappedPtr != nullptr && *m_memory) {
    m_memory.unmapMemory();
    m_mappedPtr = nullptr;
  }
}

void GpuBuffer::write(
  const void *data, vk::DeviceSize byteSize, vk::DeviceSize offset
) {
  if (offset + byteSize > m_size) {
    throw std::out_of_range("GpuBuffer::write exceeds buffer size.");
  }
  bool wasMapped = (m_mappedPtr != nullptr);
  void *ptr = map();
  std::memcpy(static_cast<char *>(ptr) + offset, data, byteSize);
  if (!wasMapped) {
    unmap();
  }
}

GpuBuffer GpuBuffer::CreateDeviceLocal(
  const VulkanContext &ctx, const void *data, vk::DeviceSize size,
  vk::BufferUsageFlags usage
) {
  GpuBuffer staging(
    ctx, size, vk::BufferUsageFlagBits::eTransferSrc,
    vk::MemoryPropertyFlagBits::eHostVisible |
      vk::MemoryPropertyFlagBits::eHostCoherent
  );
  staging.write(data, size);

  GpuBuffer deviceBuffer(
    ctx, size, usage | vk::BufferUsageFlagBits::eTransferDst,
    vk::MemoryPropertyFlagBits::eDeviceLocal
  );

  ctx.immediateSubmit([&](vk::raii::CommandBuffer &cmd) {
    vk::BufferCopy region{
      .srcOffset = 0,
      .dstOffset = 0,
      .size = size,
    };
    cmd.copyBuffer(staging.getBuffer(), deviceBuffer.getBuffer(), region);
  });

  return deviceBuffer;
}

} // namespace cass::engine
