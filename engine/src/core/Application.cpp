module;
#include <memory>

module cass.engine.core.application;

import cass.engine.audio.audio_manager;
import cass.engine.core.time;
import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.render;
import cass.engine.graphics.renderer2d;
import cass.engine.graphics.vulkan.swapchain;
import cass.engine.graphics.vulkan.vulkan_context;

namespace cass::engine {

struct Application::Impl {
  explicit Impl(Window &window)
      : vulkan(window), swapchain(vulkan, window),
        renderer(vulkan, swapchain, window) {}

  VulkanContext vulkan;
  Swapchain swapchain;
  Renderer2D renderer;
  bool ownsAudioManager = false;
};

Application::Application(const WindowProperties &properties)
    : window(properties), m_impl(std::make_unique<Impl>(window)) {
  if (!AudioManager::IsInitialized()) {
    AudioManager::Initialize();
    m_impl->ownsAudioManager = true;
  }
  window.setEventCallback([this](const Event &event) { onEvent(event); });
  detail::bindRenderer(&m_impl->renderer);
}

Application::~Application() {
  window.setEventCallback({});
  detail::bindRenderer(nullptr);
  if (m_impl->ownsAudioManager) {
    AudioManager::Shutdown();
  }
}

void Application::step() {
  window.update();
  Time::Update();
  m_impl->renderer.beginFrame();
  onUpdate(Time::GetDeltaTime());
  m_impl->renderer.endFrameAndPresent();
}

bool Application::shouldClose() const { return window.shouldClose(); }

void Application::run() {
  while (!shouldClose()) {
    step();
  }
  m_impl->vulkan.waitIdle();
}

} // namespace cass::engine
