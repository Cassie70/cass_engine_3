export module cass.engine.core.application;

export import cass.engine.event.event;
export import cass.engine.graphics.renderer2d;
export import cass.engine.graphics.vulkan.swapchain;
export import cass.engine.graphics.vulkan.vulkan_context;
export import cass.engine.window.window;
export import cass.engine.window.window_properties;

export namespace cass::engine {

class Application {
protected:
  virtual void onUpdate(float deltaTime) {}
  virtual void onEvent(Event &event) {}

public:
  Window window;

  explicit Application(const WindowProperties &properties);
  virtual ~Application();

  Application(const Application &) = delete;
  Application &operator=(const Application &) = delete;

  void run();

  Renderer2D &getRenderer() { return m_renderer; }
  const Renderer2D &getRenderer() const { return m_renderer; }

private:
  VulkanContext m_vulkan;
  Swapchain m_swapchain;
  Renderer2D m_renderer;
  bool m_ownsAudioManager = false;
};

} // namespace cass::engine
