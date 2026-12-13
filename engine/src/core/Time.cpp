module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>

module cass.engine.core.time;

namespace cass::engine {

float Time::s_LastFrameTime = 0.0f;

float Time::GetTime() { return (float)glfwGetTime(); }

float Time::GetDeltaTime() {
  float time = GetTime();
  float delta = time - s_LastFrameTime;
  s_LastFrameTime = time;
  return delta;
}
} // namespace cass::engine
