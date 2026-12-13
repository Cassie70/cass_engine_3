module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>

module cass.engine.core.time;

namespace cass::engine {

float Time::s_lastSampleTime = 0.0f;
float Time::s_deltaTime = 0.0f;

void Time::Update() noexcept {
  const float now = GetTime();
  s_deltaTime = now - s_lastSampleTime;
  s_lastSampleTime = now;
}

float Time::GetTime() noexcept { return static_cast<float>(glfwGetTime()); }

float Time::GetDeltaTime() noexcept { return s_deltaTime; }

} // namespace cass::engine
