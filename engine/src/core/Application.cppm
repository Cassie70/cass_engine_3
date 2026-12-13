#pragma once

#include "event/Event.hpp"
#include "graphics/Renderer2D.hpp"
#include "graphics/vulkan/Swapchain.hpp"
#include "graphics/vulkan/VulkanContext.hpp"
#include "window/Window.hpp"
#include "window/WindowProperties.hpp"

namespace cass::engine {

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
