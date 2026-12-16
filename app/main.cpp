#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>
#include <span>
#include <string>
#include <type_traits>
#include <variant>

#include <linear/cass_linear.hpp>

import cass.engine.audio.audio_manager;
import cass.engine.core.application;
import cass.engine.event.event;
import cass.engine.graphics.render;
import cass.engine.graphics.sprite_animation;
import cass.engine.input.gamepad;
import cass.engine.input.key;
import cass.physics.body;
import cass.physics.collision;
import cass.physics.shape;
import cass.physics.solver;
import cass.physics.transform;

enum class GameAudioChannel { Effects, Music };

enum class CoatiAnimation { Idle, Walk };

using namespace cass::engine;
using cass::linear::Vector2;

namespace phys = cass::physics;

struct PhysicsDemoBody {
  phys::RigidBody body;
  phys::Shape shape;
  std::uint32_t fillColor;
  std::uint32_t borderColor;
};

class App : public Application {
private:
  TextureHandle m_spriteTex;
  SpriteAnimator<CoatiAnimation> m_coatiAnimator;
  AudioSoundHandle<GameAudioChannel::Effects> m_machineGun;
  FontHandle m_uiFont;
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

  static constexpr double kGravity = -9.81;
  static constexpr double kFixedPhysicsStep = 1.0 / 120.0;
  static constexpr float kPixelsPerMeter = 80.0f;
  static constexpr float kGroundOffsetY = 200.0f;

  std::array<PhysicsDemoBody, 2> m_physicsBodies{};
  phys::Shape m_groundShape =
    phys::Aabb{.halfExtents = Vector2<double>{5.5, 0.25}};
  phys::RigidBody m_groundBody = phys::RigidBody::staticBody();
  phys::ContactSolver m_contactSolver;
  double m_physicsAccumulator = 0.0;
  int m_physicsContactPoints = 0;
  int m_physicsSleepingBodies = 0;

public:
  App(const WindowProperties &props)
      : Application(props),
        m_spriteTex(
          Render::LoadTexture("assets/coati.png", TextureFilter::Nearest)
        ),
        m_coatiAnimator(
          m_spriteTex,
          {.frameWidth = 16, .frameHeight = 16, .spacingX = 0, .spacingY = 0}
        ) {

    title = props.title;

    m_groundBody = phys::RigidBody::staticBody();
    m_groundBody.friction = 0.6;
    m_groundBody.restitution = 0.0;

    auto circleBody = phys::RigidBody::dynamic(
      1.0, 0.125, phys::Transform2D{.position = Vector2<double>{-2.5, 3.5}}
    );
    circleBody.friction = 0.4;
    circleBody.restitution = 0.6;

    auto boxBody = phys::RigidBody::dynamic(
      1.5, 0.24,
      phys::Transform2D{
        .position = Vector2<double>{2.5, 4.0},
        .rotation = 0.25,
      }
    );
    boxBody.friction = 0.5;
    boxBody.restitution = 0.35;
    boxBody.angularVelocity = 0.8;

    m_physicsBodies = std::array<PhysicsDemoBody, 2>{
      PhysicsDemoBody{
        .body = circleBody,
        .shape = phys::Circle{.radius = 0.5},
        .fillColor = 0x3B82F6FF,
        .borderColor = 0x93C5FDFF,
      },
      PhysicsDemoBody{
        .body = boxBody,
        .shape = phys::Obb{.halfExtents = Vector2<double>{0.6, 0.35}},
        .fillColor = 0xF59E0BFF,
        .borderColor = 0xFDE68AFF,
      },
    };

    AudioManager::CreateChannel<GameAudioChannel::Effects>();

    m_machineGun = AudioManager::LoadSound<GameAudioChannel::Effects>(
      "assets/Ametralladora.mp3"
    );

    Render::SetClearColor(0x141722FF);

    m_coatiAnimator.addAnimation(
      CoatiAnimation::Idle, {.frames = {{.index = 0, .durationMs = 180}}}
    );

    m_coatiAnimator.addAnimation(
      CoatiAnimation::Walk, {.frames = {
                               {.index = 0, .durationMs = 180},
                               {.index = 1, .durationMs = 180},
                               {.index = 2, .durationMs = 180},
                               {.index = 3, .durationMs = 180},
                             }}
    );

    m_coatiAnimator.play(CoatiAnimation::Idle);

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
    auto current = CoatiAnimation::Idle;
    Vec2 movement{0.0f, 0.0f};
    if (window.isKeyPressed(Key::Left)) {
      movement.x -= 1.0f;
      current = CoatiAnimation::Walk;
      flip = true;
    }
    if (window.isKeyPressed(Key::Right)) {
      movement.x += 1.0f;
      current = CoatiAnimation::Walk;
      flip = false;
    }

    m_coatiAnimator.play(current);

    const float movementLength = movement.magnitude();
    if (movementLength > 1.0f) {
      movement = movement / movementLength;
    }
    if (movementLength > 0.0f) {
      m_spritePosition += movement * (300.0f * deltaTime);
    }

    m_coatiAnimator.update(deltaTime);
    window.getCursorPosition(m_mouseX, m_mouseY);

    updatePhysics(deltaTime);

    // --- World Space (Game) ---
    Render::BeginCamera(m_camera);

    Render::AnimatedSprite(m_coatiAnimator.frame({
      .position = m_spritePosition,
      .size = {100, 100},
      .pivot = {0.5, 0.5},
      .flipX = flip,
    }));

    drawPhysicsScene();

    Render::EndCamera();

    // --- Screen Space (UI) ---
    Render::Rectangle({
      .position = {20.0f, 20.0f},
      .size = {420.0f, 160.0f},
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

      Render::Text({
        .font = m_uiFont,
        .text = std::format(
          "Physics: {} bodies | sleeping: {} | contacts: {}",
          m_physicsBodies.size(), m_physicsSleepingBodies,
          m_physicsContactPoints
        ),
        .position = {38.0f, 144.0f},
        .fontSize = 16.0f,
        .color = 0xA6B5D9FF,
        .layer = 11.0f,
      });
    }

    showInfo(deltaTime);
  }

  [[nodiscard]] static Vec2 physicsToRender(const Vector2<double> &position) {
    return Vec2{
      static_cast<float>(position.x) * kPixelsPerMeter,
      -static_cast<float>(position.y) * kPixelsPerMeter + kGroundOffsetY,
    };
  }

  void stepPhysics(double dt) {
    std::array<phys::RigidBody *, 2> bodies{};
    for (std::size_t index = 0; index < m_physicsBodies.size(); ++index) {
      auto &demo = m_physicsBodies[index];
      bodies[index] = &demo.body;

      if (demo.body.isStatic() || demo.body.isSleeping()) {
        continue;
      }

      demo.body.applyForce(Vector2<double>{0.0, kGravity * demo.body.mass});
      demo.body.integrate(dt);
    }

    std::array<phys::ContactConstraint, 2> contacts{};
    std::size_t contactCount = 0;
    for (auto &demo : m_physicsBodies) {
      const auto manifold = phys::collide(
        demo.shape, demo.body.transform(), m_groundShape,
        m_groundBody.transform()
      );
      if (!manifold) {
        continue;
      }

      contacts[contactCount++] = phys::ContactConstraint{
        .bodyA = &demo.body,
        .bodyB = &m_groundBody,
        .manifold = *manifold,
      };
    }

    m_contactSolver.solve(
      std::span<phys::RigidBody *>{bodies},
      std::span<const phys::ContactConstraint>{contacts.data(), contactCount},
      dt
    );
  }

  void updatePhysics(float deltaTime) {
    m_physicsAccumulator += static_cast<double>(deltaTime);

    int steps = 0;
    while (m_physicsAccumulator >= kFixedPhysicsStep && steps < 8) {
      stepPhysics(kFixedPhysicsStep);
      m_physicsAccumulator -= kFixedPhysicsStep;
      ++steps;
    }
    if (steps == 8) {
      m_physicsAccumulator = 0.0;
    }
  }

  void drawPhysicsScene() {
    m_physicsContactPoints = 0;
    m_physicsSleepingBodies = 0;

    const auto &ground = std::get<phys::Aabb>(m_groundShape);
    Render::Rectangle({
      .position = physicsToRender(m_groundBody.position),
      .size =
        {
          2.0f * static_cast<float>(ground.halfExtents.x) * kPixelsPerMeter,
          2.0f * static_cast<float>(ground.halfExtents.y) * kPixelsPerMeter,
        },
      .color = 0x202838FF,
      .borderColor = 0x64748BFF,
      .borderWidth = 2.0f,
      .pivot = {0.5f, 0.5f},
      .layer = -2.0f,
    });

    for (const auto &demo : m_physicsBodies) {
      if (demo.body.isSleeping()) {
        ++m_physicsSleepingBodies;
      }

      const Vec2 renderPosition = physicsToRender(demo.body.position);

      std::visit(
        [&](const auto &shape) {
          using ShapeType = std::decay_t<decltype(shape)>;

          if constexpr (std::is_same_v<ShapeType, phys::Circle>) {
            Render::Circle({
              .position = renderPosition,
              .radius = static_cast<float>(shape.radius) * kPixelsPerMeter,
              .color = demo.fillColor,
              .borderColor = demo.borderColor,
              .borderWidth = 2.0f,
              .layer = 1.0f,
            });
          } else if constexpr (std::is_same_v<ShapeType, phys::Aabb>) {
            Render::Rectangle({
              .position = renderPosition,
              .size =
                {
                  2.0f * static_cast<float>(shape.halfExtents.x) *
                    kPixelsPerMeter,
                  2.0f * static_cast<float>(shape.halfExtents.y) *
                    kPixelsPerMeter,
                },
              .color = demo.fillColor,
              .borderColor = demo.borderColor,
              .borderWidth = 2.0f,
              .pivot = {0.5f, 0.5f},
              .layer = 1.0f,
            });
          } else {
            Render::Rectangle({
              .position = renderPosition,
              .size =
                {
                  2.0f * static_cast<float>(shape.halfExtents.x) *
                    kPixelsPerMeter,
                  2.0f * static_cast<float>(shape.halfExtents.y) *
                    kPixelsPerMeter,
                },
              .color = demo.fillColor,
              .borderColor = demo.borderColor,
              .borderWidth = 2.0f,
              .rotation =
                -static_cast<float>(demo.body.rotation + shape.rotation),
              .pivot = {0.5f, 0.5f},
              .layer = 1.0f,
            });
          }
        },
        demo.shape
      );

      const auto contact = phys::collide(
        demo.shape, demo.body.transform(), m_groundShape,
        m_groundBody.transform()
      );
      if (!contact) {
        continue;
      }

      m_physicsContactPoints += static_cast<int>(contact->pointCount);
      for (const auto &point : contact->contacts()) {
        const Vec2 renderPoint = physicsToRender(point.position);
        Render::Line({
          .start = renderPoint,
          .end =
            Vec2{
              renderPoint.x + static_cast<float>(contact->normal.x) * 24.0f,
              renderPoint.y - static_cast<float>(contact->normal.y) * 24.0f,
            },
          .thickness = 2.0f,
          .color = 0xFDE047FF,
          .layer = 2.0f,
        });
        Render::Circle({
          .position = renderPoint,
          .radius = 4.0f,
          .color = 0xFDE047FF,
          .layer = 3.0f,
        });
      }
    }
  }

  void onEvent(const Event &event) override {
    ++m_eventCount;

    dispatchEvent(
      event,
      [this](const KeyPressedEvent &keyEvent) {
        if (keyEvent.key == Key::Space) {
          AudioManager::Play(m_machineGun);
          m_lastEvent = "Machine gun sound";
          return;
        }
        m_lastEvent = "Key pressed";
      },
      [this](const KeyReleasedEvent &) { m_lastEvent = "Key released"; },
      [this](const KeyRepeatedEvent &keyEvent) {
        if (
          keyEvent.key == Key::Space && !AudioManager::IsPlaying(m_machineGun)
        ) {
          AudioManager::Play(m_machineGun);
          m_lastEvent = "Machine gun sound";
          return;
        }
        m_lastEvent = "Key pressed";
      },
      [this](const GamepadConnectedEvent &gamepadEvent) {
        m_lastEvent =
          std::format("Gamepad {} connected", toInt(gamepadEvent.gamepad) + 1);
      },
      [this](const GamepadDisconnectedEvent &gamepadEvent) {
        m_lastEvent = std::format(
          "Gamepad {} disconnected", toInt(gamepadEvent.gamepad) + 1
        );
      }
    );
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
}
