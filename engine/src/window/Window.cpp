module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <cmath>
#include <iostream>
#include <utility>
#include <vector>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
module cass.engine.window.window;

import cass.engine.event.gamepad_event;
import cass.engine.event.key_event;
import cass.engine.event.mouse_event;

namespace cass::engine {

Window::Window(const WindowProperties &properties) : m_properties(properties) {

  if (!glfwInit()) {
    std::cerr << "Failed to init GLFW\n";
    return;
  }

  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(
    GLFW_RESIZABLE, m_properties.resizable ? GLFW_TRUE : GLFW_FALSE
  );

  window = glfwCreateWindow(
    m_properties.width, m_properties.height, m_properties.title.c_str(), NULL,
    NULL
  );

  if (window == NULL) {
    glfwTerminate();
    return;
  }

  glfwSetWindowUserPointer(window, this);
  glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
  glfwSetKeyCallback(window, keyCallback);
  glfwSetCharCallback(window, characterCallback);
  glfwSetMouseButtonCallback(window, mouseButtonCallback);
  glfwSetCursorPosCallback(window, cursorPositionCallback);
  glfwSetScrollCallback(window, scrollCallback);
}

void Window::framebufferResizeCallback(
  GLFWwindow *glfwWin, int width, int height
) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self != nullptr) {
    self->m_properties.width = width;
    self->m_properties.height = height;
    self->m_framebufferResized = true;
  }
}

void Window::keyCallback(GLFWwindow *glfwWin, int key, int, int action, int) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self == nullptr) {
    return;
  }

  const auto pressedKey = static_cast<Key>(key);
  if (action == GLFW_PRESS) {
    KeyPressedEvent event(pressedKey);
    self->dispatchEvent(event);
  } else if (action == GLFW_RELEASE) {
    KeyReleasedEvent event(pressedKey);
    self->dispatchEvent(event);
  } else if (action == GLFW_REPEAT) {
    KeyRepeatedEvent event(pressedKey);
    self->dispatchEvent(event);
  }
}

void Window::characterCallback(GLFWwindow *glfwWin, unsigned int codepoint) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self != nullptr) {
    TextInputEvent event(codepoint);
    self->dispatchEvent(event);
  }
}

void Window::mouseButtonCallback(
  GLFWwindow *glfwWin, int button, int action, int
) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self == nullptr) {
    return;
  }

  const auto mouseButton = static_cast<Mouse>(button);
  if (action == GLFW_PRESS) {
    MouseButtonPressedEvent event(mouseButton);
    self->dispatchEvent(event);
  } else if (action == GLFW_RELEASE) {
    MouseButtonReleasedEvent event(mouseButton);
    self->dispatchEvent(event);
  }
}

void Window::cursorPositionCallback(GLFWwindow *glfwWin, double x, double y) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self == nullptr) {
    return;
  }

  const double deltaX =
    self->m_hasCursorPosition ? x - self->m_lastCursorX : 0.0;
  const double deltaY =
    self->m_hasCursorPosition ? y - self->m_lastCursorY : 0.0;
  self->m_lastCursorX = x;
  self->m_lastCursorY = y;
  self->m_hasCursorPosition = true;

  MouseMovedEvent event(x, y, deltaX, deltaY);
  self->dispatchEvent(event);
}

void Window::scrollCallback(
  GLFWwindow *glfwWin, double offsetX, double offsetY
) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self != nullptr) {
    MouseScrolledEvent event(offsetX, offsetY);
    self->dispatchEvent(event);
  }
}

void Window::dispatchEvent(Event &event) {
  if (m_eventCallback) {
    m_eventCallback(event);
  }
}

Window::~Window() {
  glfwDestroyWindow(window);
  glfwTerminate();
}

void Window::update() {
  glfwPollEvents();
  pollGamepads();
}

void Window::setEventCallback(std::function<void(Event &)> callback) {
  m_eventCallback = std::move(callback);
}

void Window::pollGamepads() {
  constexpr float axisEventThreshold = 0.01f;

  for (std::size_t index = 0; index < gamepadCount; ++index) {
    const GamepadId gamepad = gamepadIdFromIndex(index);
    auto &previous = m_gamepads[index];
    const bool connected =
      glfwJoystickIsGamepad(toInt(gamepad)) == GLFW_TRUE;

    if (connected != previous.connected) {
      previous.connected = connected;
      previous.buttons.fill(GLFW_RELEASE);
      previous.axes.fill(0.0f);
      previous.reportedAxes.fill(0.0f);

      if (connected) {
        GamepadConnectedEvent event(gamepad);
        dispatchEvent(event);
      } else {
        GamepadDisconnectedEvent event(gamepad);
        dispatchEvent(event);
      }
    }

    if (!connected) {
      continue;
    }

    GLFWgamepadstate state{};
    if (glfwGetGamepadState(toInt(gamepad), &state) != GLFW_TRUE) {
      continue;
    }

    for (int button = GLFW_GAMEPAD_BUTTON_A; button <= GLFW_GAMEPAD_BUTTON_LAST;
         ++button) {
      const auto buttonState = state.buttons[button];
      if (buttonState != previous.buttons[button]) {
        if (buttonState == GLFW_PRESS) {
          GamepadButtonPressedEvent event(
            gamepad, static_cast<GamepadButton>(button)
          );
          dispatchEvent(event);
        } else {
          GamepadButtonReleasedEvent event(
            gamepad, static_cast<GamepadButton>(button)
          );
          dispatchEvent(event);
        }
        previous.buttons[button] = buttonState;
      }
    }

    for (int axis = GLFW_GAMEPAD_AXIS_LEFT_X; axis <= GLFW_GAMEPAD_AXIS_LAST;
         ++axis) {
      const float value = state.axes[axis];
      previous.axes[axis] = value;
      if (std::abs(value - previous.reportedAxes[axis]) >= axisEventThreshold) {
        GamepadAxisMovedEvent event(
          gamepad, static_cast<GamepadAxis>(axis), value
        );
        dispatchEvent(event);
        previous.reportedAxes[axis] = value;
      }
    }
  }
}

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

void Window::getFramebufferSize(uint32_t &width, uint32_t &height) const {
  int w = 0;
  int h = 0;
  glfwGetFramebufferSize(window, &w, &h);
  width = static_cast<uint32_t>(w > 0 ? w : 0);
  height = static_cast<uint32_t>(h > 0 ? h : 0);
}

bool Window::isKeyPressed(Key key) const {
  return glfwGetKey(window, static_cast<int>(key)) == GLFW_PRESS;
}

bool Window::isMouseButtonPressed(Mouse button) const {
  return glfwGetMouseButton(window, static_cast<int>(button)) == GLFW_PRESS;
}

void Window::getCursorPosition(double &x, double &y) const {
  glfwGetCursorPos(window, &x, &y);
}

bool Window::isGamepadConnected(GamepadId gamepad) const {
  const int index = toInt(gamepad);
  if (index < 0 || index >= static_cast<int>(gamepadCount)) {
    return false;
  }
  return m_gamepads[static_cast<std::size_t>(index)].connected;
}

bool Window::isGamepadButtonPressed(
  GamepadId gamepad, GamepadButton button
) const {
  const int buttonIndex = static_cast<int>(button);
  if (
    !isGamepadConnected(gamepad) || buttonIndex < GLFW_GAMEPAD_BUTTON_A ||
    buttonIndex > GLFW_GAMEPAD_BUTTON_LAST
  ) {
    return false;
  }
  return m_gamepads[static_cast<std::size_t>(toInt(gamepad))]
           .buttons[static_cast<std::size_t>(buttonIndex)] == GLFW_PRESS;
}

float Window::getGamepadAxis(GamepadId gamepad, GamepadAxis axis) const {
  const int axisIndex = static_cast<int>(axis);
  if (
    !isGamepadConnected(gamepad) || axisIndex < GLFW_GAMEPAD_AXIS_LEFT_X ||
    axisIndex > GLFW_GAMEPAD_AXIS_LAST
  ) {
    return 0.0f;
  }
  return m_gamepads[static_cast<std::size_t>(toInt(gamepad))]
    .axes[static_cast<std::size_t>(axisIndex)];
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
