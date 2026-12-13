module;
#include <memory>

export module cass.engine.core.application;

export import cass.engine.event.event;
export import cass.engine.graphics.render;
export import cass.engine.window.window;
export import cass.engine.window.window_properties;

export namespace cass::engine {

class Application {
protected:
  virtual void onUpdate(float deltaTime) {}
  virtual void onEvent(const Event &event) {}

public:
  Window window;

  explicit Application(const WindowProperties &properties);
  virtual ~Application();

  Application(const Application &) = delete;
  Application &operator=(const Application &) = delete;

  /// Runs exactly one frame: polls input, advances `Time`, draws and presents.
  /// Drive it from your own loop to control pacing or to step deterministically
  /// from a test.
  void step();

  /// True once the window asked to close.
  bool shouldClose() const;

  /// Runs `step()` until `shouldClose()`.
  void run();

private:
  // Keeps the Vulkan/Swapchain/Renderer2D stack out of the public interface:
  // importers of this module never name or see those types.
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace cass::engine
