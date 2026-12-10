#pragma once

#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#define GLFW_INCLUDE_VULKAN
#include "GLFW/glfw3.h"
#include "WindowProperties.hpp"
#include <cstdint>
#include <string>

namespace cass::engine {
class Window {
private:
  WindowProperties m_properties;
  bool m_framebufferResized = false;

  static void
  framebufferResizeCallback(GLFWwindow *glfwWin, int width, int height);

public:
  Window(const WindowProperties &properties);
  ~Window();
  GLFWwindow *window = nullptr;
  void update();
  bool shouldClose() const;

  int getWidth() const;
  int getHeight() const;
  void getFramebufferSize(uint32_t &width, uint32_t &height) const;
  const std::string &getTitle() const;

  void setWidth(int width);
  void setHeight(int height);
  void setSize(int width, int height);
  void setTitle(const std::string &title);

  bool wasResized() const { return m_framebufferResized; }
  void resetResizedFlag() { m_framebufferResized = false; }
};
} // namespace cass::engine