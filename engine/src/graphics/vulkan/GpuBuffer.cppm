module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstddef>

export module cass.engine.graphics.vulkan.gpu_buffer;

export import cass.engine.graphics.vulkan.vulkan_context;

export namespace cass::engine {

class GpuBuffer {
public:
  GpuBuffer() = default;
  GpuBuffer(
    const VulkanContext &ctx, vk::DeviceSize size, vk::BufferUsageFlags usage,
    vk::MemoryPropertyFlags memoryProperties
  );
  ~GpuBuffer();

  GpuBuffer(const GpuBuffer &) = delete;
  GpuBuffer &operator=(const GpuBuffer &) = delete;
  GpuBuffer(GpuBuffer &&other) noexcept;
  GpuBuffer &operator=(GpuBuffer &&other) noexcept;

  static GpuBuffer CreateDeviceLocal(
    const VulkanContext &ctx, const void *data, vk::DeviceSize size,
    vk::BufferUsageFlags usage
  );

  void *map();
  void unmap();
  void write(
    const void *data, vk::DeviceSize byteSize, vk::DeviceSize offset = 0
  );

  vk::Buffer getBuffer() const { return *m_buffer; }
  vk::DeviceSize getSize() const { return m_size; }
  void *getMappedPtr() const { return m_mappedPtr; }

private:
  vk::raii::Buffer m_buffer = nullptr;
  vk::raii::DeviceMemory m_memory = nullptr;
  vk::DeviceSize m_size = 0;
  void *m_mappedPtr = nullptr;
};

} // namespace cass::engine
