module;
#include <algorithm>
#include <chrono>
#include <memory>

module cass.engine.core.application;

import cass.engine.audio.audio_manager;
import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.render;
import cass.engine.graphics.renderer2d;
import cass.engine.graphics.vulkan.swapchain;
import cass.engine.graphics.vulkan.vulkan_context;
import cass.engine.ui;

namespace cass::engine {

struct Application::Impl {
  explicit Impl(Window &window, float maxDelta)
      : vulkan(window), swapchain(vulkan, window),
        renderer(vulkan, swapchain, window),
        lastSample(std::chrono::steady_clock::now()),
        maxDeltaTime(maxDelta > 0.0f ? maxDelta : 0.0f) {}

  VulkanContext vulkan;
  Swapchain swapchain;
  Renderer2D renderer;
  bool ownsAudioManager = false;
  std::chrono::steady_clock::time_point lastSample;
  float maxDeltaTime = 0.1f;
  float deltaSeconds = 0.0f;
};

Application::Application(const WindowProperties &properties)
    : window(properties),
      m_impl(std::make_unique<Impl>(window, properties.maxDeltaTime)) {
  if (!AudioManager::IsInitialized()) {
    AudioManager::Initialize();
    m_impl->ownsAudioManager = true;
  }
  window.setEventCallback([this](const Event &event) { onEvent(event); });
  detail::bindRenderer(&m_impl->renderer);
}

Application::~Application() {
  window.setEventCallback({});
  detail::ResetUI();
  detail::bindRenderer(nullptr);
  if (m_impl->ownsAudioManager) {
    AudioManager::Shutdown();
  }
}

void Application::step() {
  window.update();
  const auto now = std::chrono::steady_clock::now();
  float rawDelta = std::chrono::duration<float>(now - m_impl->lastSample).count();
  if (m_impl->maxDeltaTime > 0.0f) {
    rawDelta = std::min(rawDelta, m_impl->maxDeltaTime);
  }
  m_impl->deltaSeconds = rawDelta;
  m_impl->lastSample = now;
  m_impl->renderer.beginFrame();
  detail::BeginRenderFrame();
  detail::BeginUIFrame();
  try {
    onUpdate(m_impl->deltaSeconds);
    detail::EndUIFrame();
  } catch (...) {
    detail::EndRenderFrame();
    throw;
  }
  detail::EndRenderFrame();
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
