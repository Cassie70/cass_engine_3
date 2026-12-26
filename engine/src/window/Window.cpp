module;
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>

module cass.engine.window.window;

import cass.engine.event.gamepad_event;
import cass.engine.event.key_event;
import cass.engine.event.mouse_event;
import cass.engine.input.gamepad;
import cass.engine.input.key;
import cass.engine.input.mouse;

namespace cass::engine {
namespace {

// ---------------------------------------------------------------------------
// Backend translation
//
// GLFW is an implementation detail. These tables are the only place in the
// engine where a public enum value is related to a backend constant, so
// replacing the backend cannot silently change what `Key::A` means.
// ---------------------------------------------------------------------------

template <
  typename Enum, std::size_t EnumCount, std::size_t BackendCount,
  std::size_t BindingCount>
class BackendMap {
public:
  constexpr BackendMap(
    const std::array<std::pair<Enum, int>, BindingCount> &bindings,
    Enum fallback
  )
      : m_fallback(fallback) {
    m_toBackend.fill(-1);
    m_fromBackend.fill(fallback);
    m_bound.fill(false);

    for (std::size_t i = 0; i < BindingCount; ++i) {
      const Enum value = bindings[i].first;
      const int backend = bindings[i].second;
      const auto valueIndex = static_cast<std::size_t>(value);
      if (valueIndex >= EnumCount) {
        continue;
      }
      m_toBackend[valueIndex] = backend;
      m_bound[valueIndex] = true;
      if (backend >= 0 && static_cast<std::size_t>(backend) < BackendCount) {
        m_fromBackend[static_cast<std::size_t>(backend)] = value;
      }
    }
  }

  [[nodiscard]] constexpr int toBackend(Enum value) const noexcept {
    const auto index = static_cast<std::size_t>(value);
    return index < EnumCount ? m_toBackend[index] : -1;
  }

  [[nodiscard]] constexpr Enum fromBackend(int backend) const noexcept {
    if (backend < 0) {
      return m_fallback;
    }
    const auto index = static_cast<std::size_t>(backend);
    return index < BackendCount ? m_fromBackend[index] : m_fallback;
  }

  /// True when every enumerator of the engine enum has a backend value.
  [[nodiscard]] constexpr bool isComplete() const noexcept {
    for (const bool bound : m_bound) {
      if (!bound) {
        return false;
      }
    }
    return true;
  }

private:
  std::array<int, EnumCount> m_toBackend{};
  std::array<Enum, BackendCount> m_fromBackend{};
  std::array<bool, EnumCount> m_bound{};
  Enum m_fallback;
};

constexpr std::array<std::pair<Key, int>, keyCount> kKeyBindings{{
  {Key::Unknown, GLFW_KEY_UNKNOWN},
  {Key::Space, GLFW_KEY_SPACE},
  {Key::Apostrophe, GLFW_KEY_APOSTROPHE},
  {Key::Comma, GLFW_KEY_COMMA},
  {Key::Minus, GLFW_KEY_MINUS},
  {Key::Period, GLFW_KEY_PERIOD},
  {Key::Slash, GLFW_KEY_SLASH},
  {Key::Num0, GLFW_KEY_0},
  {Key::Num1, GLFW_KEY_1},
  {Key::Num2, GLFW_KEY_2},
  {Key::Num3, GLFW_KEY_3},
  {Key::Num4, GLFW_KEY_4},
  {Key::Num5, GLFW_KEY_5},
  {Key::Num6, GLFW_KEY_6},
  {Key::Num7, GLFW_KEY_7},
  {Key::Num8, GLFW_KEY_8},
  {Key::Num9, GLFW_KEY_9},
  {Key::Semicolon, GLFW_KEY_SEMICOLON},
  {Key::Equal, GLFW_KEY_EQUAL},
  {Key::A, GLFW_KEY_A},
  {Key::B, GLFW_KEY_B},
  {Key::C, GLFW_KEY_C},
  {Key::D, GLFW_KEY_D},
  {Key::E, GLFW_KEY_E},
  {Key::F, GLFW_KEY_F},
  {Key::G, GLFW_KEY_G},
  {Key::H, GLFW_KEY_H},
  {Key::I, GLFW_KEY_I},
  {Key::J, GLFW_KEY_J},
  {Key::K, GLFW_KEY_K},
  {Key::L, GLFW_KEY_L},
  {Key::M, GLFW_KEY_M},
  {Key::N, GLFW_KEY_N},
  {Key::O, GLFW_KEY_O},
  {Key::P, GLFW_KEY_P},
  {Key::Q, GLFW_KEY_Q},
  {Key::R, GLFW_KEY_R},
  {Key::S, GLFW_KEY_S},
  {Key::T, GLFW_KEY_T},
  {Key::U, GLFW_KEY_U},
  {Key::V, GLFW_KEY_V},
  {Key::W, GLFW_KEY_W},
  {Key::X, GLFW_KEY_X},
  {Key::Y, GLFW_KEY_Y},
  {Key::Z, GLFW_KEY_Z},
  {Key::LeftBracket, GLFW_KEY_LEFT_BRACKET},
  {Key::Backslash, GLFW_KEY_BACKSLASH},
  {Key::RightBracket, GLFW_KEY_RIGHT_BRACKET},
  {Key::GraveAccent, GLFW_KEY_GRAVE_ACCENT},
  {Key::World1, GLFW_KEY_WORLD_1},
  {Key::World2, GLFW_KEY_WORLD_2},
  {Key::Escape, GLFW_KEY_ESCAPE},
  {Key::Enter, GLFW_KEY_ENTER},
  {Key::Tab, GLFW_KEY_TAB},
  {Key::Backspace, GLFW_KEY_BACKSPACE},
  {Key::Insert, GLFW_KEY_INSERT},
  {Key::Delete, GLFW_KEY_DELETE},
  {Key::Right, GLFW_KEY_RIGHT},
  {Key::Left, GLFW_KEY_LEFT},
  {Key::Down, GLFW_KEY_DOWN},
  {Key::Up, GLFW_KEY_UP},
  {Key::PageUp, GLFW_KEY_PAGE_UP},
  {Key::PageDown, GLFW_KEY_PAGE_DOWN},
  {Key::Home, GLFW_KEY_HOME},
  {Key::End, GLFW_KEY_END},
  {Key::CapsLock, GLFW_KEY_CAPS_LOCK},
  {Key::ScrollLock, GLFW_KEY_SCROLL_LOCK},
  {Key::NumLock, GLFW_KEY_NUM_LOCK},
  {Key::PrintScreen, GLFW_KEY_PRINT_SCREEN},
  {Key::Pause, GLFW_KEY_PAUSE},
  {Key::F1, GLFW_KEY_F1},
  {Key::F2, GLFW_KEY_F2},
  {Key::F3, GLFW_KEY_F3},
  {Key::F4, GLFW_KEY_F4},
  {Key::F5, GLFW_KEY_F5},
  {Key::F6, GLFW_KEY_F6},
  {Key::F7, GLFW_KEY_F7},
  {Key::F8, GLFW_KEY_F8},
  {Key::F9, GLFW_KEY_F9},
  {Key::F10, GLFW_KEY_F10},
  {Key::F11, GLFW_KEY_F11},
  {Key::F12, GLFW_KEY_F12},
  {Key::F13, GLFW_KEY_F13},
  {Key::F14, GLFW_KEY_F14},
  {Key::F15, GLFW_KEY_F15},
  {Key::F16, GLFW_KEY_F16},
  {Key::F17, GLFW_KEY_F17},
  {Key::F18, GLFW_KEY_F18},
  {Key::F19, GLFW_KEY_F19},
  {Key::F20, GLFW_KEY_F20},
  {Key::F21, GLFW_KEY_F21},
  {Key::F22, GLFW_KEY_F22},
  {Key::F23, GLFW_KEY_F23},
  {Key::F24, GLFW_KEY_F24},
  {Key::F25, GLFW_KEY_F25},
  {Key::KP0, GLFW_KEY_KP_0},
  {Key::KP1, GLFW_KEY_KP_1},
  {Key::KP2, GLFW_KEY_KP_2},
  {Key::KP3, GLFW_KEY_KP_3},
  {Key::KP4, GLFW_KEY_KP_4},
  {Key::KP5, GLFW_KEY_KP_5},
  {Key::KP6, GLFW_KEY_KP_6},
  {Key::KP7, GLFW_KEY_KP_7},
  {Key::KP8, GLFW_KEY_KP_8},
  {Key::KP9, GLFW_KEY_KP_9},
  {Key::KPDecimal, GLFW_KEY_KP_DECIMAL},
  {Key::KPDivide, GLFW_KEY_KP_DIVIDE},
  {Key::KPMultiply, GLFW_KEY_KP_MULTIPLY},
  {Key::KPSubtract, GLFW_KEY_KP_SUBTRACT},
  {Key::KPAdd, GLFW_KEY_KP_ADD},
  {Key::KPEnter, GLFW_KEY_KP_ENTER},
  {Key::KPEqual, GLFW_KEY_KP_EQUAL},
  {Key::LeftShift, GLFW_KEY_LEFT_SHIFT},
  {Key::LeftControl, GLFW_KEY_LEFT_CONTROL},
  {Key::LeftAlt, GLFW_KEY_LEFT_ALT},
  {Key::LeftSuper, GLFW_KEY_LEFT_SUPER},
  {Key::RightShift, GLFW_KEY_RIGHT_SHIFT},
  {Key::RightControl, GLFW_KEY_RIGHT_CONTROL},
  {Key::RightAlt, GLFW_KEY_RIGHT_ALT},
  {Key::RightSuper, GLFW_KEY_RIGHT_SUPER},
  {Key::Menu, GLFW_KEY_MENU},
}};

constexpr BackendMap<Key, keyCount, GLFW_KEY_LAST + 1, keyCount>
  kKeys(kKeyBindings, Key::Unknown);

constexpr std::array<std::pair<Mouse, int>, mouseButtonCount> kMouseBindings{{
  {Mouse::Left, GLFW_MOUSE_BUTTON_LEFT},
  {Mouse::Right, GLFW_MOUSE_BUTTON_RIGHT},
  {Mouse::Middle, GLFW_MOUSE_BUTTON_MIDDLE},
  {Mouse::Button4, GLFW_MOUSE_BUTTON_4},
  {Mouse::Button5, GLFW_MOUSE_BUTTON_5},
  {Mouse::Button6, GLFW_MOUSE_BUTTON_6},
  {Mouse::Button7, GLFW_MOUSE_BUTTON_7},
  {Mouse::Button8, GLFW_MOUSE_BUTTON_8},
}};

constexpr BackendMap<
  Mouse, mouseButtonCount, GLFW_MOUSE_BUTTON_LAST + 1, mouseButtonCount>
  kMouseButtons(kMouseBindings, Mouse::Left);

constexpr std::array<std::pair<GamepadButton, int>, gamepadButtonCount>
  kGamepadButtonBindings{{
    {GamepadButton::A, GLFW_GAMEPAD_BUTTON_A},
    {GamepadButton::B, GLFW_GAMEPAD_BUTTON_B},
    {GamepadButton::X, GLFW_GAMEPAD_BUTTON_X},
    {GamepadButton::Y, GLFW_GAMEPAD_BUTTON_Y},
    {GamepadButton::LeftBumper, GLFW_GAMEPAD_BUTTON_LEFT_BUMPER},
    {GamepadButton::RightBumper, GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER},
    {GamepadButton::Back, GLFW_GAMEPAD_BUTTON_BACK},
    {GamepadButton::Start, GLFW_GAMEPAD_BUTTON_START},
    {GamepadButton::Guide, GLFW_GAMEPAD_BUTTON_GUIDE},
    {GamepadButton::LeftStick, GLFW_GAMEPAD_BUTTON_LEFT_THUMB},
    {GamepadButton::RightStick, GLFW_GAMEPAD_BUTTON_RIGHT_THUMB},
    {GamepadButton::DpadUp, GLFW_GAMEPAD_BUTTON_DPAD_UP},
    {GamepadButton::DpadRight, GLFW_GAMEPAD_BUTTON_DPAD_RIGHT},
    {GamepadButton::DpadDown, GLFW_GAMEPAD_BUTTON_DPAD_DOWN},
    {GamepadButton::DpadLeft, GLFW_GAMEPAD_BUTTON_DPAD_LEFT},
  }};

constexpr BackendMap<
  GamepadButton, gamepadButtonCount, GLFW_GAMEPAD_BUTTON_LAST + 1,
  gamepadButtonCount>
  kGamepadButtons(kGamepadButtonBindings, GamepadButton::A);

constexpr std::array<std::pair<GamepadAxis, int>, gamepadAxisCount>
  kGamepadAxisBindings{{
    {GamepadAxis::LeftX, GLFW_GAMEPAD_AXIS_LEFT_X},
    {GamepadAxis::LeftY, GLFW_GAMEPAD_AXIS_LEFT_Y},
    {GamepadAxis::RightX, GLFW_GAMEPAD_AXIS_RIGHT_X},
    {GamepadAxis::RightY, GLFW_GAMEPAD_AXIS_RIGHT_Y},
    {GamepadAxis::LeftTrigger, GLFW_GAMEPAD_AXIS_LEFT_TRIGGER},
    {GamepadAxis::RightTrigger, GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER},
  }};

constexpr BackendMap<
  GamepadAxis, gamepadAxisCount, GLFW_GAMEPAD_AXIS_LAST + 1, gamepadAxisCount>
  kGamepadAxes(kGamepadAxisBindings, GamepadAxis::LeftX);

// A partial table would silently map a key to `Unknown`; fail the build
// instead.
static_assert(kKeys.isComplete(), "every Key enumerator needs a GLFW binding");
static_assert(
  kMouseButtons.isComplete(), "every Mouse enumerator needs a GLFW binding"
);
static_assert(
  kGamepadButtons.isComplete(),
  "every GamepadButton enumerator needs a GLFW binding"
);
static_assert(
  kGamepadAxes.isComplete(), "every GamepadAxis enumerator needs a GLFW binding"
);

// A duplicated backend value would make the reverse table order-dependent.
static_assert(
  [] {
    std::array<bool, GLFW_KEY_LAST + 1> seen{};
    for (const auto &binding : kKeyBindings) {
      const int backend = binding.second;
      if (backend < 0) {
        continue;
      }
      if (seen[static_cast<std::size_t>(backend)]) {
        return false;
      }
      seen[static_cast<std::size_t>(backend)] = true;
    }
    return true;
  }(),
  "two Key enumerators must not share a GLFW key"
);

// Gamepad slots are their own joystick indexes.
static_assert(toInt(GamepadId::One) == GLFW_JOYSTICK_1);
static_assert(toInt(GamepadId::Sixteen) == GLFW_JOYSTICK_LAST);

// GLFW is reference counted here: only the first window initializes it and the
// last window terminates it, so a second `Window` cannot tear down the first.
int s_glfwUserCount = 0;

// Track which joystick slots are currently reported as present by GLFW so
// `pollGamepads()` avoids polling empty slots every frame.
std::array<bool, gamepadCount> s_joystickPresent{};

void joystickCallback(int jid, int event) {
  if (jid < GLFW_JOYSTICK_1 || jid > GLFW_JOYSTICK_LAST) {
    return;
  }
  const auto index = static_cast<std::size_t>(jid - GLFW_JOYSTICK_1);
  if (event == GLFW_CONNECTED) {
    s_joystickPresent[index] = true;
  } else if (event == GLFW_DISCONNECTED) {
    s_joystickPresent[index] = false;
  }
}

void releaseGlfw() noexcept {
  if (s_glfwUserCount > 0) {
    --s_glfwUserCount;
    if (s_glfwUserCount == 0) {
      glfwSetJoystickCallback(nullptr);
      s_joystickPresent.fill(false);
      glfwTerminate();
    }
  }
}

} // namespace

Window::Window(const WindowProperties &properties) : m_properties(properties) {
  if (s_glfwUserCount == 0) {
    if (glfwInit() != GLFW_TRUE) {
      throw std::runtime_error("Failed to initialize GLFW.");
    }
    for (std::size_t index = 0; index < gamepadCount; ++index) {
      s_joystickPresent[index] =
        glfwJoystickPresent(toInt(gamepadIdFromIndex(index))) == GLFW_TRUE;
    }
    glfwSetJoystickCallback(joystickCallback);
  }
  ++s_glfwUserCount;

  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(
    GLFW_RESIZABLE, m_properties.resizable ? GLFW_TRUE : GLFW_FALSE
  );

  window = glfwCreateWindow(
    m_properties.width, m_properties.height, m_properties.title.c_str(),
    nullptr, nullptr
  );

  if (window == nullptr) {
    releaseGlfw();
    throw std::runtime_error(
      "Failed to create the GLFW window \"" + m_properties.title + "\"."
    );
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

  const Key pressedKey = kKeys.fromBackend(key);
  if (action == GLFW_PRESS) {
    self->dispatchEvent(KeyPressedEvent{.key = pressedKey});
  } else if (action == GLFW_RELEASE) {
    self->dispatchEvent(KeyReleasedEvent{.key = pressedKey});
  } else if (action == GLFW_REPEAT) {
    self->dispatchEvent(KeyRepeatedEvent{.key = pressedKey});
  }
}

void Window::characterCallback(GLFWwindow *glfwWin, unsigned int codepoint) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self != nullptr) {
    self->dispatchEvent(TextInputEvent{.codepoint = codepoint});
  }
}

void Window::mouseButtonCallback(
  GLFWwindow *glfwWin, int button, int action, int
) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self == nullptr) {
    return;
  }

  const Mouse mouseButton = kMouseButtons.fromBackend(button);
  if (action == GLFW_PRESS) {
    self->dispatchEvent(MouseButtonPressedEvent{.button = mouseButton});
  } else if (action == GLFW_RELEASE) {
    self->dispatchEvent(MouseButtonReleasedEvent{.button = mouseButton});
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

  self->dispatchEvent(
    MouseMovedEvent{.x = x, .y = y, .deltaX = deltaX, .deltaY = deltaY}
  );
}

void Window::scrollCallback(
  GLFWwindow *glfwWin, double offsetX, double offsetY
) {
  auto *self = static_cast<Window *>(glfwGetWindowUserPointer(glfwWin));
  if (self != nullptr) {
    self->dispatchEvent(
      MouseScrolledEvent{.offsetX = offsetX, .offsetY = offsetY}
    );
  }
}

void Window::dispatchEvent(const Event &event) {
  if (m_eventCallback) {
    m_eventCallback(event);
  }
}

Window::~Window() {
  if (window != nullptr) {
    glfwDestroyWindow(window);
    window = nullptr;
  }
  releaseGlfw();
}

void Window::update() {
  glfwPollEvents();
  pollGamepads();
}

void Window::setEventCallback(std::function<void(const Event &)> callback) {
  m_eventCallback = std::move(callback);
}

void Window::pollGamepads() {
  constexpr float axisEventThreshold = 0.01f;

  for (std::size_t index = 0; index < gamepadCount; ++index) {
    auto &previous = m_gamepads[index];
    if (!s_joystickPresent[index] && !previous.connected) {
      continue;
    }
    const GamepadId gamepad = gamepadIdFromIndex(index);
    const bool connected = s_joystickPresent[index] &&
                           glfwJoystickIsGamepad(toInt(gamepad)) == GLFW_TRUE;

    if (connected != previous.connected) {
      previous.connected = connected;
      previous.buttons.fill(0);
      previous.axes.fill(0.0f);
      previous.reportedAxes.fill(0.0f);

      if (connected) {
        dispatchEvent(GamepadConnectedEvent{.gamepad = gamepad});
      } else {
        dispatchEvent(GamepadDisconnectedEvent{.gamepad = gamepad});
      }
    }

    if (!connected) {
      continue;
    }

    GLFWgamepadstate state{};
    if (glfwGetGamepadState(toInt(gamepad), &state) != GLFW_TRUE) {
      continue;
    }

    for (std::size_t buttonIndex = 0; buttonIndex < gamepadButtonCount;
         ++buttonIndex) {
      const auto button = static_cast<GamepadButton>(buttonIndex);
      const int backendButton = kGamepadButtons.toBackend(button);
      if (backendButton < 0) {
        continue;
      }

      const unsigned char buttonState =
        state.buttons[static_cast<std::size_t>(backendButton)];
      if (buttonState != previous.buttons[buttonIndex]) {
        if (buttonState == GLFW_PRESS) {
          dispatchEvent(
            GamepadButtonPressedEvent{.gamepad = gamepad, .button = button}
          );
        } else {
          dispatchEvent(
            GamepadButtonReleasedEvent{.gamepad = gamepad, .button = button}
          );
        }
        previous.buttons[buttonIndex] = buttonState;
      }
    }

    for (std::size_t axisIndex = 0; axisIndex < gamepadAxisCount; ++axisIndex) {
      const auto axis = static_cast<GamepadAxis>(axisIndex);
      const int backendAxis = kGamepadAxes.toBackend(axis);
      if (backendAxis < 0) {
        continue;
      }

      const float value = state.axes[static_cast<std::size_t>(backendAxis)];
      previous.axes[axisIndex] = value;
      if (
        std::abs(value - previous.reportedAxes[axisIndex]) >= axisEventThreshold
      ) {
        dispatchEvent(
          GamepadAxisMovedEvent{
            .gamepad = gamepad, .axis = axis, .value = value
          }
        );
        previous.reportedAxes[axisIndex] = value;
      }
    }
  }
}

bool Window::shouldClose() const {
  return glfwWindowShouldClose(window) == GLFW_TRUE;
}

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
  const int glfwKey = kKeys.toBackend(key);
  if (window == nullptr || glfwKey < 0) {
    return false;
  }
  return glfwGetKey(window, glfwKey) == GLFW_PRESS;
}

bool Window::isMouseButtonPressed(Mouse button) const {
  const int glfwButton = kMouseButtons.toBackend(button);
  if (window == nullptr || glfwButton < 0) {
    return false;
  }
  return glfwGetMouseButton(window, glfwButton) == GLFW_PRESS;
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
  const auto buttonIndex = static_cast<std::size_t>(button);
  if (
    !isGamepadConnected(gamepad) || buttonIndex >= gamepadButtonCount ||
    kGamepadButtons.toBackend(button) < 0
  ) {
    return false;
  }
  return m_gamepads[static_cast<std::size_t>(toInt(gamepad))]
           .buttons[buttonIndex] == GLFW_PRESS;
}

float Window::getGamepadAxis(GamepadId gamepad, GamepadAxis axis) const {
  const auto axisIndex = static_cast<std::size_t>(axis);
  if (
    !isGamepadConnected(gamepad) || axisIndex >= gamepadAxisCount ||
    kGamepadAxes.toBackend(axis) < 0
  ) {
    return 0.0f;
  }
  return m_gamepads[static_cast<std::size_t>(toInt(gamepad))].axes[axisIndex];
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
