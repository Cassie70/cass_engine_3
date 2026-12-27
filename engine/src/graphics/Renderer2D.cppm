module;
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

export module cass.engine.graphics.renderer2d;

export import cass.engine.graphics.camera2d;
export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.gpu_buffer;
export import cass.engine.graphics.vulkan.swapchain;
export import cass.engine.graphics.vulkan.texture;
export import cass.engine.graphics.vulkan.texture_registry;
export import cass.engine.graphics.vulkan.vulkan_context;
export import cass.engine.window.window;

export namespace cass::engine {

enum class RenderMode : uint32_t {
  Sprite = 0,
  RectSDF = 1,
  CircleSDF = 2,
  MSDFText = 3,
  BitmapText = 4,
};

struct alignas(16) DrawInstanceData {
  Vector2<float> pos{0.0f, 0.0f};
  Vector2<float> size{0.0f, 0.0f};
  Vector2<float> uvMin{0.0f, 0.0f};
  Vector2<float> uvMax{1.0f, 1.0f};
  Color color{1.0f, 1.0f, 1.0f, 1.0f};
  Color borderColor{0.0f, 0.0f, 0.0f, 0.0f};
  Vector2<float> pivot{0.0f, 0.0f};
  float rotation = 0.0f;
  float cornerRadius = 0.0f;
  float borderWidth = 0.0f;
  float pxRange = 4.0f;
  uint32_t textureIndex = 0;
  uint32_t mode = 0;
};
static_assert(sizeof(DrawInstanceData) == 96);

class Renderer2D {
public:
  static constexpr uint32_t kMaxFramesInFlight = 2;

  Renderer2D(const VulkanContext &ctx, Swapchain &swapchain, Window &window);
  ~Renderer2D();

  Renderer2D(const Renderer2D &) = delete;
  Renderer2D &operator=(const Renderer2D &) = delete;

  void beginFrame();
  void endFrameAndPresent();

  void setClearColor(const Color &color) { m_clearColor = color; }
  void setCamera(const Camera2D &camera);
  void resetCamera();
  /// Forces everything submitted afterwards into later draw batches, even
  /// when camera and scissor are unchanged. Used to keep the UI pass on top.
  void beginOverlayPass();

  void pushClipRect(const RectF &rect);
  void popClipRect();

  void submitInstance(const DrawInstanceData &data, float layer = 0.0f);

  VulkanTextureHandle loadTexture(
    const std::filesystem::path &path,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );
  VulkanTextureHandle createTexture(
    uint32_t width, uint32_t height, const void *rgbaPixels,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );
  VulkanTextureHandle createEmptyTexture(
    uint32_t width, uint32_t height,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge,
    TextureFormat format = TextureFormat::RGBA8
  );

  const VulkanContext &getContext() const { return m_ctx; }
  const std::shared_ptr<TextureRegistry> &getTextureRegistry() const {
    return m_textureRegistry;
  }
  VulkanTextureHandle getWhiteTexture() const { return m_whiteTexture; }
  RenderStats getStats() const { return m_lastFrameStats; }
  Vector2<float> getViewportSize() const;

private:
  struct InstanceSortKey {
    float layer = 0.0f;
    uint32_t order = 0;
    uint32_t dataIndex = 0;
  };

  struct DrawBatch {
    Matrix4<float> viewProj{};
    vk::Rect2D scissor{};
    uint32_t startIndex = 0;
    uint32_t count = 0;
    bool needsSort = false;
    float lastLayer = -1e30f;
  };

  struct FrameResources {
    vk::raii::CommandBuffer commandBuffer = nullptr;
    vk::raii::Fence inFlightFence = nullptr;
    vk::raii::Semaphore imageAvailableSemaphore = nullptr;
    GpuBuffer instanceBuffer;
    uint32_t instanceCapacity = 0;
    vk::raii::DescriptorSet instanceSet = nullptr;
  };

  const VulkanContext &m_ctx;
  Swapchain &m_swapchain;
  Window &m_window;

  std::shared_ptr<TextureRegistry> m_textureRegistry;
  VulkanTextureHandle m_whiteTexture;

  vk::raii::DescriptorSetLayout m_instanceSetLayout = nullptr;
  vk::raii::DescriptorPool m_instancePool = nullptr;
  vk::raii::PipelineLayout m_pipelineLayout = nullptr;
  vk::raii::Pipeline m_pipeline = nullptr;

  std::vector<FrameResources> m_frames;
  std::vector<vk::raii::Semaphore> m_renderFinishedSemaphores;
  uint32_t m_currentFrame = 0;

  Color m_clearColor{0.08f, 0.09f, 0.12f, 1.0f};
  Matrix4<float> m_currentViewProj{};
  std::vector<vk::Rect2D> m_clipStack;
  std::vector<DrawInstanceData> m_submitted;
  std::vector<InstanceSortKey> m_sortKeys;
  std::vector<DrawBatch> m_batches;
  RenderStats m_lastFrameStats{};

  void createPipeline();
  void createFrameResources();
  void createRenderFinishedSemaphores();
  void ensureFrameBufferCapacity(FrameResources &frame, uint32_t requiredCount);
  void startNewBatchIfNeeded();
  vk::Rect2D currentScissor() const;
  void handleSwapchainResize();
  void recordCommandBuffer(
    FrameResources &frame, uint32_t imageIndex, uint32_t instanceCount
  );
  void transitionSwapchainImage(
    vk::raii::CommandBuffer &cmd, vk::Image image, vk::ImageLayout oldLayout,
    vk::ImageLayout newLayout, vk::AccessFlags2 srcAccess,
    vk::AccessFlags2 dstAccess, vk::PipelineStageFlags2 srcStage,
    vk::PipelineStageFlags2 dstStage
  );
};

} // namespace cass::engine
