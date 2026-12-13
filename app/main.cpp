#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>
#include <string>

import cass.engine.audio.audio_manager;
import cass.engine.core.application;
import cass.engine.event.gamepad_event;
import cass.engine.event.key_event;
import cass.engine.graphics.render;
import cass.engine.graphics.sprite_animation;
import cass.engine.input.gamepad;

enum class Direction { UP, DOWN, LEFT, RIGHT };
enum class GameAudioChannel { Effects, Music };

// Cada valor del enum es una animación del animador, como los canales de audio.
enum class DiablitoAnimation {
  IdleFront,
  IdleRight,
  IdleUp,
  WalkFront,
  WalkRight,
  WalkUp,
};

using namespace cass::engine;

class App : public Application {
private:
  TextureHandle m_spriteTex;
  SpriteAnimator<DiablitoAnimation> m_spriteAnimator;
  AudioSoundHandle<GameAudioChannel::Effects> m_machineGun;
  FontHandle m_uiFont;
  Direction orientation;
  bool flip = false;
  Camera2D m_camera;
  float m_time = 0.0f;
  Vec2 m_spritePosition{0.0f, 0.0f};
  double m_mouseX = 0.0;
  double m_mouseY = 0.0;
  std::uint64_t m_eventCount = 0;
  std::string m_lastEvent = "Waiting for input";

  float m_TimeAccumulator = 0.0f;
  int m_FrameCount = 0;
  std::string title;

public:
  App(const WindowProperties &props)
      : Application(props),
        m_spriteTex(
          Render::LoadTexture("assets/diablito.png", TextureFilter::Nearest)
        ),
        m_spriteAnimator(
          m_spriteTex,
          {.frameWidth = 16, .frameHeight = 16, .spacingX = 1, .spacingY = 1}
        ) {

    title = props.title;

    AudioManager::CreateChannel<GameAudioChannel::Effects>();

    m_machineGun = AudioManager::LoadSound<GameAudioChannel::Effects>(
      "assets/Ametralladora.mp3"
    );

    Render::SetClearColor(0x141722FF);

    m_spriteAnimator.addAnimation(
      DiablitoAnimation::IdleFront, {
                                      .frames = {
                                        {.index = 0, .durationMs = 180},
                                        {.index = 1, .durationMs = 180},
                                      },
                                    }
    );

    m_spriteAnimator.addAnimation(
      DiablitoAnimation::IdleRight, {
                                      .frames = {
                                        {.index = 4, .durationMs = 180},
                                        {.index = 5, .durationMs = 180},
                                      },
                                    }
    );

    m_spriteAnimator.addAnimation(
      DiablitoAnimation::IdleUp, {
                                   .frames = {
                                     {.index = 8, .durationMs = 180},
                                     {.index = 9, .durationMs = 180},
                                   },
                                 }
    );

    m_spriteAnimator.addAnimation(
      DiablitoAnimation::WalkFront, {
                                      .frames = {
                                        {.index = 2, .durationMs = 100},
                                        {.index = 3, .durationMs = 100},
                                      },
                                    }
    );

    m_spriteAnimator.addAnimation(
      DiablitoAnimation::WalkRight, {
                                      .frames = {
                                        {.index = 6, .durationMs = 100},
                                        {.index = 7, .durationMs = 100},
                                      },
                                    }
    );

    m_spriteAnimator.addAnimation(
      DiablitoAnimation::WalkUp, {
                                   .frames = {
                                     {.index = 10, .durationMs = 100},
                                     {.index = 11, .durationMs = 100},
                                   },
                                 }
    );

    m_spriteAnimator.play(DiablitoAnimation::IdleFront);

    // Load system font + color emoji fallback if available
    const std::filesystem::path winUiFont = "C:/Windows/Fonts/segoeui.ttf";
    const std::filesystem::path winEmojiFont = "C:/Windows/Fonts/seguiemj.ttf";
    if (std::filesystem::exists(winUiFont)) {
      m_uiFont = Render::LoadFont(winUiFont, 48.0f, 6.0f);
      if (std::filesystem::exists(winEmojiFont)) {
        m_uiFont->addFallback(Render::LoadFont(winEmojiFont, 48.0f, 6.0f));
      }
    }
  }

private:
  void onUpdate(float deltaTime) override {
    auto current = DiablitoAnimation::IdleFront;
    Vec2 movement{0.0f, 0.0f};
    if (window.isKeyPressed(Key::Left)) {
      movement.x -= 1.0f;
      current = DiablitoAnimation::WalkRight;
      flip = true;
      orientation = Direction::LEFT;
    }
    if (window.isKeyPressed(Key::Right)) {
      movement.x += 1.0f;
      current = DiablitoAnimation::WalkRight;
      flip = false;
      orientation = Direction::RIGHT;
    }
    if (window.isKeyPressed(Key::Up)) {
      movement.y -= 1.0f;
      current = DiablitoAnimation::WalkUp;
      orientation = Direction::UP;
    }
    if (window.isKeyPressed(Key::Down)) {
      movement.y += 1.0f;
      current = DiablitoAnimation::WalkFront;
      orientation = Direction::DOWN;
    }

    if (movement.x == 0 && movement.y == 0) {
      switch (orientation) {
      case Direction::DOWN:
        current = DiablitoAnimation::IdleFront;
        break;
      case Direction::UP:
        current = DiablitoAnimation::IdleUp;
        break;
      case Direction::LEFT:
        current = DiablitoAnimation::IdleRight;
        break;
      case Direction::RIGHT:
        current = DiablitoAnimation::IdleRight;
        break;
      }
    }

    m_spriteAnimator.play(current);

    constexpr GamepadId gamepad = GamepadId::One;
    if (window.isGamepadConnected(gamepad)) {
      float stickX = window.getGamepadAxis(gamepad, GamepadAxis::LeftX);
      float stickY = window.getGamepadAxis(gamepad, GamepadAxis::LeftY);
      if (std::abs(stickX) < 0.15f) {
        stickX = 0.0f;
      }
      if (std::abs(stickY) < 0.15f) {
        stickY = 0.0f;
      }
      movement.x += stickX;
      movement.y += stickY;
    }

    const float movementLength = movement.magnitude();
    if (movementLength > 1.0f) {
      movement = movement / movementLength;
    }
    if (movementLength > 0.0f) {
      m_spritePosition += movement * (300.0f * deltaTime);
    }

    m_spriteAnimator.update(deltaTime);
    window.getCursorPosition(m_mouseX, m_mouseY);

    // --- World Space (Game) ---
    Render::BeginCamera(m_camera);

    m_spriteAnimator.draw({
      .position = m_spritePosition,
      .size = {100, 100},
      .pivot = {0.5, 0.5},
      .flipX = flip,
    });

    Render::EndCamera();

    // --- Screen Space (UI) ---
    Render::Rectangle({
      .position = {20.0f, 20.0f},
      .size = {420.0f, 134.0f},
      .color = 0x121724E0,
      .borderColor = 0x5B7CFAFF,
      .borderWidth = 2.0f,
      .cornerRadius = 14.0f,
      .layer = 10.0f,
    });

    if (m_uiFont) {
      auto stats = Render::GetStats();
      Render::Text({
        .font = m_uiFont,
        .text = "Cass Engine 2D - Vulkan 1.4 🚀",
        .position = {38.0f, 34.0f},
        .fontSize = 26.0f,
        .color = 0xFFFFFFFF,
        .outlineColor = 0x000000FF,
        .outlineWidth = 1.5f,
        .layer = 11.0f,
      });

      Render::Text({
        .font = m_uiFont,
        .text = std::format(
          "Batches (DrawCalls): {} | Instances: {}", stats.drawCalls,
          stats.instanceCount
        ),
        .position = {38.0f, 76.0f},
        .fontSize = 18.0f,
        .color = 0xA6B5D9FF,
        .layer = 11.0f,
      });

      Render::Text({
        .font = m_uiFont,
        .text = std::format("Mouse: ({:.0f}, {:.0f})", m_mouseX, m_mouseY),
        .position = {38.0f, 100.0f},
        .fontSize = 16.0f,
        .color = 0xA6B5D9FF,
        .layer = 11.0f,
      });

      Render::Text({
        .font = m_uiFont,
        .text = std::format("onEvent #{}: {}", m_eventCount, m_lastEvent),
        .position = {38.0f, 122.0f},
        .fontSize = 16.0f,
        .color = 0xA6B5D9FF,
        .layer = 11.0f,
      });
    }

    showInfo(deltaTime);
  }

  void onEvent(Event &event) override {
    ++m_eventCount;
    switch (event.getType()) {
    case EventType::KeyPressed: {
      auto &keyEvent = static_cast<KeyPressedEvent &>(event);
      if (keyEvent.getKey() == Key::Space) {
        AudioManager::Play(m_machineGun);
        m_lastEvent = "Machine gun sound";
        break;
      }
      m_lastEvent = "Key pressed";
      break;
    }
    case EventType::KeyReleased:
      m_lastEvent = "Key released";
      break;
    case EventType::KeyRepeated: {
      m_lastEvent = "Key repeated";

      auto &keyEvent = static_cast<KeyRepeatedEvent &>(event);
      if (
        keyEvent.getKey() == Key::Space &&
        !AudioManager::IsPlaying(m_machineGun)
      ) {
        AudioManager::Play(m_machineGun);
        m_lastEvent = "Machine gun sound";
        break;
      }
      m_lastEvent = "Key pressed";
      break;
    }
    case EventType::TextInput:
      m_lastEvent = "Text input";
      break;
    case EventType::MouseButtonPressed:
      m_lastEvent = "Mouse button pressed";
      break;
    case EventType::MouseButtonReleased:
      m_lastEvent = "Mouse button released";
      break;
    case EventType::MouseMoved:
      m_lastEvent = "Mouse moved";
      break;
    case EventType::MouseScrolled:
      m_lastEvent = "Mouse scrolled";
      break;
    case EventType::GamepadConnected:
      m_lastEvent = std::format(
        "Gamepad {} connected",
        // Se muestra numerado desde 1, como los nombres del enum.
        toInt(static_cast<GamepadConnectedEvent &>(event).getGamepad()) + 1
      );
      break;
    case EventType::GamepadDisconnected:
      m_lastEvent = std::format(
        "Gamepad {} disconnected",
        toInt(static_cast<GamepadDisconnectedEvent &>(event).getGamepad()) + 1
      );
      break;
    case EventType::GamepadButtonPressed:
      m_lastEvent = "Gamepad button pressed";
      break;
    case EventType::GamepadButtonReleased:
      m_lastEvent = "Gamepad button released";
      break;
    case EventType::GamepadAxisMoved:
      m_lastEvent = "Gamepad axis moved";
      break;
    }
  }

  void showInfo(float deltaTime) {
    m_TimeAccumulator += deltaTime;
    m_FrameCount++;

    if (m_TimeAccumulator >= 1.0f) {
      int fps = m_FrameCount;

      std::string newTitle = title + " | FPS: " + std::to_string(fps);

      window.setTitle(newTitle);

      m_FrameCount = 0;
      m_TimeAccumulator = 0.0f;
    }
  }
};

int main() {
  try {
    App app({.width = 1280, .height = 720, .title = "Cass Engine 2D"});
    app.run();
  } catch (const std::exception &e) {
    std::cerr << e.what() << std::endl;
    return 1;
  }
  return 0;
};
