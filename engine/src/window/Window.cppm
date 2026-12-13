module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <array>
#include <cstdint>
#include <functional>
#include <string>

export module cass.engine.window.window;

export import cass.engine.event.event;
export import cass.engine.input.gamepad;
export import cass.engine.input.key;
export import cass.engine.input.mouse;
export import cass.engine.window.window_properties;

export namespace cass::engine {
class Window {
private:
  WindowProperties m_properties;
  bool m_framebufferResized = false;
  std::function<void(Event &)> m_eventCallback;
  double m_lastCursorX = 0.0;
  double m_lastCursorY = 0.0;
  bool m_hasCursorPosition = false;
  struct GamepadState {
    bool connected = false;
    std::array<unsigned char, GLFW_GAMEPAD_BUTTON_LAST + 1> buttons{};
    std::array<float, GLFW_GAMEPAD_AXIS_LAST + 1> axes{};
    std::array<float, GLFW_GAMEPAD_AXIS_LAST + 1> reportedAxes{};
  };
  std::array<GamepadState, gamepadCount> m_gamepads{};

  static void
  framebufferResizeCallback(GLFWwindow *glfwWin, int width, int height);
  static void
  keyCallback(GLFWwindow *glfwWin, int key, int scancode, int action, int mods);
  static void characterCallback(GLFWwindow *glfwWin, unsigned int codepoint);
  static void
  mouseButtonCallback(GLFWwindow *glfwWin, int button, int action, int mods);
  static void cursorPositionCallback(GLFWwindow *glfwWin, double x, double y);
  static void
  scrollCallback(GLFWwindow *glfwWin, double offsetX, double offsetY);
  void dispatchEvent(Event &event);
  void pollGamepads();

public:
  Window(const WindowProperties &properties);
  ~Window();
  GLFWwindow *window = nullptr;
  void update();
  void setEventCallback(std::function<void(Event &)> callback);
  bool shouldClose() const;

  int getWidth() const;
  int getHeight() const;
  void getFramebufferSize(uint32_t &width, uint32_t &height) const;
  bool isKeyPressed(Key key) const;
  bool isMouseButtonPressed(Mouse button) const;
  void getCursorPosition(double &x, double &y) const;
  bool isGamepadConnected(GamepadId gamepad = firstGamepad) const;
  bool isGamepadButtonPressed(
    GamepadId gamepad, GamepadButton button
  ) const;
  float getGamepadAxis(GamepadId gamepad, GamepadAxis axis) const;
  const std::string &getTitle() const;

  void setWidth(int width);
  void setHeight(int height);
  void setSize(int width, int height);
  void setTitle(const std::string &title);

  bool wasResized() const { return m_framebufferResized; }
  void resetResizedFlag() { m_framebufferResized = false; }
};
} // namespace cass::engine
