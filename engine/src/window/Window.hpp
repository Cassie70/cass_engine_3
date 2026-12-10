#pragma once

#define GLFW_INCLUDE_VULKAN
#include "GLFW/glfw3.h"
#include "WindowProperties.hpp"
#include <string>

namespace cass::engine {
class Window {
private:
  WindowProperties m_properties;

public:
  Window(const WindowProperties &properties);
  ~Window();
  GLFWwindow *window;
  void update();
  bool shouldClose() const;

  int getWidth() const;
  int getHeight() const;
  const std::string &getTitle() const;

  void setWidth(int width);
  void setHeight(int height);
  void setSize(int width, int height);
  void setTitle(const std::string &title);
};
} // namespace cass::engine