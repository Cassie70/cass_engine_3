#include "Window.hpp"
#include <iostream>

namespace cass::engine {

Window::Window(const WindowProperties &properties) : m_properties(properties) {

  if (!glfwInit()) {
    std::cerr << "Failed to init GLFW\n";
    return;
  }

  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

  window = glfwCreateWindow(
    m_properties.width, m_properties.height, m_properties.title.c_str(), NULL,
    NULL
  );

  if (window == NULL) {
    glfwTerminate();
    return;
  }

  glfwMakeContextCurrent(window);
}
Window::~Window() {
  glfwDestroyWindow(window);
  glfwTerminate();
}

void Window::update() { glfwPollEvents(); }

bool Window::shouldClose() const { return glfwWindowShouldClose(window); }

int Window::getWidth() const {
  int width = 0;
  int height = 0;
  glfwGetWindowSize(window, &width, &height);
  return width;
}

int Window::getHeight() const {
  int width = 0;
  int height = 0;
  glfwGetWindowSize(window, &width, &height);
  return height;
}

const std::string &Window::getTitle() const { return m_properties.title; }

void Window::setWidth(int width) {
  int currentWidth = 0;
  int currentHeight = 0;
  glfwGetWindowSize(window, &currentWidth, &currentHeight);
  glfwSetWindowSize(window, width, currentHeight);
  m_properties.width = width;
}

void Window::setHeight(int height) {
  int currentWidth = 0;
  int currentHeight = 0;
  glfwGetWindowSize(window, &currentWidth, &currentHeight);
  glfwSetWindowSize(window, currentWidth, height);
  m_properties.height = height;
}

void Window::setSize(int width, int height) {
  glfwSetWindowSize(window, width, height);
  m_properties.width = width;
  m_properties.height = height;
}

void Window::setTitle(const std::string &title) {
  m_properties.title = title;
  glfwSetWindowTitle(window, title.c_str());
}

} // namespace cass::engine