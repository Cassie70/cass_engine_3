module;
#include <stdexcept>

module cass.engine.core.application;

import cass.engine.audio.audio_manager;
import cass.engine.core.time;
import cass.engine.graphics.render;

namespace cass::engine {

Application::Application(const WindowProperties &properties)
    : window(properties), m_vulkan(window), m_swapchain(m_vulkan, window),
      m_renderer(m_vulkan, m_swapchain, window) {
  if (window.window == nullptr) {
    throw std::runtime_error("Failed to create GLFW window.");
  }
  if (!AudioManager::IsInitialized()) {
    AudioManager::Initialize();
    m_ownsAudioManager = true;
  }
  window.setEventCallback([this](Event &event) { onEvent(event); });
  Render::BindRenderer(&m_renderer);
}

Application::~Application() {
  window.setEventCallback({});
  Render::BindRenderer(nullptr);
  if (m_ownsAudioManager) {
    AudioManager::Shutdown();
  }
}

void Application::run() {

  while (!window.shouldClose()) {
    window.update();
    m_renderer.beginFrame();
    onUpdate(Time::GetDeltaTime());
    m_renderer.endFrameAndPresent();
  }

  m_vulkan.waitIdle();
}

} // namespace cass::engine
