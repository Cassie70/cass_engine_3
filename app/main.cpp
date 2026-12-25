#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <span>
#include <string>
#include <variant>

import cass.engine.audio.audio_manager;
import cass.engine.core.application;
import cass.engine.core.geometry;
import cass.engine.event.event;
import cass.engine.graphics.animated_sprite;
import cass.engine.graphics.camera2d;
import cass.engine.graphics.render;
import cass.engine.graphics.resources;
import cass.engine.graphics.text.font;
import cass.engine.graphics.tilemap2d;
import cass.engine.graphics.types;
import cass.engine.graphics.vulkan.texture;
import cass.engine.input.key;
import cass.engine.physics;
import cass.engine.physics.types;
import cass.engine.ui;
import cass.engine.window.window;
import cass.engine.window.window_properties;

using namespace cass::engine;
using namespace std::chrono_literals;

namespace {

enum class GameAudioChannel { Effects, Music };
enum class CoatiAnimation { Idle, Walk };

enum class WorldTile : std::uint16_t {
  Ground = 1,
  RedFlower,
  YellowFlower,
  Cactus,
  Foliage,
};

enum class WorldLayer : std::uint8_t {
  Ground = 1,
  Props,
  Foliage,
};

constexpr float kPixelsPerMeter = 80.0f;
constexpr float kCoatiSize = 80.0f;
constexpr float kCoatiMoveSpeed = 230.0f;
constexpr float kCoatiJumpSpeed = 720.0f;
constexpr float kCoatiGravity = 1800.0f;
constexpr float kCoatiMinX = -232.0f;
constexpr float kCoatiMaxX = 356.0f;
constexpr float kCoatiResetY = 380.0f;

constexpr std::array<PixelBox, 3> kPlatforms{{
  {.x = -240.0f, .y = 168.0f, .width = 480.0f, .height = 96.0f},
  {.x = 144.0f, .y = 40.0f, .width = 256.0f, .height = 96.0f},
  {.x = -240.0f, .y = 40.0f, .width = 32.0f, .height = 32.0f},
}};

struct DemoBody {
  BodyHandle handle;
  bool circle = true;
  float radius = 0.5f;
  Vec2 halfExtents{0.6f, 0.35f};
  Vec2 spawn{};
  uint32_t fill = 0xFFFFFFFF;
  uint32_t border = 0xFFFFFFFF;
};

class App final : public Application {
public:
  explicit App(const WindowProperties &properties)
      : Application(properties), m_map(
                                   "assets/spritesheet.png", 32.0f,
                                   TileMap2DOptions{
                                     .sourceCell = 16,
                                     .texture =
                                       TextureOptions{
                                         .filter = TextureFilter::Nearest,
                                       },
                                   }
                                 ),
        m_coati(
          "assets/coati.png",
          AnimatedSpriteOptions{
            .frame = {16.0f, 16.0f},
            .texture =
              TextureOptions{
                .filter = TextureFilter::Nearest,
              },
          }
        ),
        m_uiFont(Font2D::systemDefault()) {
    title = properties.title;
    configureMap();

    AudioManager::CreateChannel<GameAudioChannel::Effects>();
    m_machineGun = AudioManager::LoadSound<GameAudioChannel::Effects>(
      "assets/Ametralladora.mp3"
    );

    m_coati.addAnimation(
      CoatiAnimation::Idle, AnimationDesc{.frames = {0}, .frameDuration = 180ms}
    );
    m_coati.addAnimation(
      CoatiAnimation::Walk,
      AnimationDesc{.frames = {0, 1, 2, 3}, .frameDuration = 180ms}
    );
    m_coati.play(CoatiAnimation::Idle);

    m_coatiFeetY = kPlatforms.front().y;
    m_platforms = m_map.colliders(WorldTile::Ground);
    m_ground = m_physics.addStaticBoxes(m_platforms);

    addBody(
      DemoBody{
        .handle = {},
        .circle = true,
        .radius = 0.5f,
        .spawn = m_physics.toMeters({176.0f, 16.0f}),
        .fill = 0x3B82F6FF,
        .border = 0x93C5FDFF,
      }
    );
    addBody(
      DemoBody{
        .handle = {},
        .circle = false,
        .halfExtents = {0.6f, 0.35f},
        .spawn = m_physics.toMeters({272.0f, 12.0f}),
        .fill = 0xF59E0BFF,
        .border = 0xFDE68AFF,
      }
    );

    UI::SetTheme(
      UITheme{
        .font = m_uiFont.handle(),
        .fontSize = 18.0f,
        .textColor = 0xE8EDF5FF,
      }
    );
  }

private:
  TileMap2D m_map;
  AnimatedSprite m_coati;
  Font2D m_uiFont;
  PhysicsWorld2D m_physics{PhysicsWorld2DOptions{
    .pixelsPerMeter = kPixelsPerMeter,
    .gravityY = -9.81f,
  }};
  std::span<const PixelBox> m_platforms;
  StaticColliderGroup m_ground;
  std::array<DemoBody, 2> m_bodies{};
  std::size_t m_bodyCount = 0;
  AudioSoundHandle<GameAudioChannel::Effects> m_machineGun;
  Camera2D m_camera{};
  std::string title;

  float m_coatiX = 0.0f;
  float m_coatiFeetY = 0.0f;
  float m_coatiVelocityY = 0.0f;
  bool m_coatiOnGround = true;
  bool m_jumpHeld = false;
  bool m_flip = false;
  // Diagnostics are opt-in: the debug outlines sit above the scene and are not
  // part of the normal presentation.
  bool m_debugDraw = false;
  double m_mouseX = 0.0;
  double m_mouseY = 0.0;

  float m_fpsTime = 0.0f;
  int m_fpsFrames = 0;

  void configureMap() {
    m_map.defineNineSlice(
      WorldTile::Ground, {16, 17, 18, 32, 33, 34, 48, 49, 50}
    );
    m_map.defineTile(WorldTile::RedFlower, 2);
    m_map.defineTile(WorldTile::YellowFlower, 4);
    m_map.defineTile(WorldTile::Cactus, 5);
    m_map.defineAnimation(
      WorldTile::Foliage,
      AnimationDesc{.frames = {1, 3}, .frameDuration = 140ms}
    );

    m_map.addLayer(WorldLayer::Ground, {.z = -20.0f});
    m_map.addLayer(WorldLayer::Props, {.z = -16.0f});
    m_map.addLayer(WorldLayer::Foliage, {.z = -12.0f});

    m_map.useLayer(WorldLayer::Ground);
    for (const PixelBox &platform : kPlatforms) {
      m_map.addNineSliceRect(WorldTile::Ground, platform, 16.0f);
    }

    m_map.useLayer(WorldLayer::Props);
    m_map.add(WorldTile::RedFlower, {-120.0f, 136.0f});
    m_map.add(WorldTile::YellowFlower, {136.0f, 136.0f});
    m_map.add(WorldTile::Cactus, {-84.0f, 136.0f});

    m_map.useLayer(WorldLayer::Foliage);
    m_map.add(WorldTile::Foliage, {336.0f, 8.0f});
  }

  void addBody(DemoBody body) {
    if (body.circle) {
      body.handle = m_physics.addCircle(
        CircleBodyDesc{
          .position = body.spawn,
          .radius = body.radius,
          .density = 1.0f,
          .friction = 0.4f,
          .restitution = 0.6f,
        }
      );
    } else {
      body.handle = m_physics.addBox(
        BoxBodyDesc{
          .position = body.spawn,
          .halfExtents = body.halfExtents,
          .rotation = 0.25f,
          .angularVelocity = 0.8f,
          .density = 1.0f,
          .friction = 0.5f,
          .restitution = 0.35f,
        }
      );
    }
    m_bodies[m_bodyCount++] = body;
  }

  void resetFallenBodies() {
    for (DemoBody &body : m_bodies) {
      if (m_physics.toPixels(m_physics.position(body.handle)).y > 820.0f) {
        m_physics.setPosition(body.handle, body.spawn);
        m_physics.setRotation(body.handle, 0.0f);
        m_physics.setLinearVelocity(body.handle, {});
        m_physics.setAngularVelocity(body.handle, 0.0f);
      }
    }
  }

  void updateCoati(float dt) {
    float direction = 0.0f;
    if (window.isKeyPressed(Key::Left)) {
      direction -= 1.0f;
      m_flip = true;
    }
    if (window.isKeyPressed(Key::Right)) {
      direction += 1.0f;
      m_flip = false;
    }
    m_coatiX = std::clamp(
      m_coatiX + direction * kCoatiMoveSpeed * dt, kCoatiMinX, kCoatiMaxX
    );

    if (m_coatiOnGround) {
      bool supported = false;
      for (const PixelBox &platform : m_platforms) {
        if (
          m_coatiX >= platform.x && m_coatiX <= platform.x + platform.width &&
          std::fabs(m_coatiFeetY - platform.y) < 0.5f
        ) {
          supported = true;
          break;
        }
      }
      m_coatiOnGround = supported;
    }

    const bool jumpPressed = window.isKeyPressed(Key::Up);
    if (jumpPressed && !m_jumpHeld && m_coatiOnGround) {
      m_coatiVelocityY = -kCoatiJumpSpeed;
      m_coatiOnGround = false;
    }
    m_jumpHeld = jumpPressed;

    if (!m_coatiOnGround) {
      const float previousY = m_coatiFeetY;
      m_coatiVelocityY += kCoatiGravity * dt;
      m_coatiFeetY += m_coatiVelocityY * dt;
      if (m_coatiVelocityY >= 0.0f) {
        for (const PixelBox &platform : m_platforms) {
          if (
            m_coatiX >= platform.x && m_coatiX <= platform.x + platform.width &&
            previousY <= platform.y && m_coatiFeetY >= platform.y
          ) {
            m_coatiFeetY = platform.y;
            m_coatiVelocityY = 0.0f;
            m_coatiOnGround = true;
            break;
          }
        }
      }
    }
    if (m_coatiFeetY > kCoatiResetY) {
      m_coatiX = 0.0f;
      m_coatiFeetY = kPlatforms.front().y;
      m_coatiVelocityY = 0.0f;
      m_coatiOnGround = true;
    }

    m_coati.play(
      direction != 0.0f || !m_coatiOnGround ? CoatiAnimation::Walk
                                            : CoatiAnimation::Idle
    );
    m_coati.update(dt);
  }

  void drawBodies() {
    for (const DemoBody &body : m_bodies) {
      const Vec2 center = m_physics.toPixels(m_physics.position(body.handle));
      if (body.circle) {
        Render::Circle(
          CircleProperties{
            .position = center,
            .radius = body.radius * kPixelsPerMeter,
            .color = body.fill,
            .borderColor = body.border,
            .borderWidth = 2.0f,
            .pivot = {0.5f, 0.5f},
            .layer = 1.0f,
          }
        );
      } else {
        Render::Rectangle(
          RectangleProperties{
            .position = center,
            .size =
              {
                body.halfExtents.x * 2.0f * kPixelsPerMeter,
                body.halfExtents.y * 2.0f * kPixelsPerMeter,
              },
            .color = body.fill,
            .borderColor = body.border,
            .borderWidth = 2.0f,
            .rotation = -m_physics.rotation(body.handle),
            .pivot = {0.5f, 0.5f},
            .layer = 1.0f,
          }
        );
      }
    }
  }

  void updateTitle(float dt) {
    m_fpsTime += dt;
    ++m_fpsFrames;
    if (m_fpsTime < 1.0f) {
      return;
    }
    window.setTitle(title + " | FPS: " + std::to_string(m_fpsFrames));
    m_fpsFrames = 0;
    m_fpsTime = 0.0f;
  }

  void onUpdate(float dt) override {
    updateCoati(dt);
    m_map.update(dt);
    m_physics.step(dt);
    resetFallenBodies();
    window.getCursorPosition(m_mouseX, m_mouseY);

    Render::Clear(0x141722FF);
    Render::World(m_camera, [&] {
      m_map.draw();
      drawBodies();
      Render::AnimatedSprite(
        m_coati, {m_coatiX, m_coatiFeetY},
        AnimatedSpriteDrawOptions{
          .size = {kCoatiSize, kCoatiSize},
          .flipX = m_flip,
          .layer = 2.0f,
        }
      );
      if (m_debugDraw) {
        m_physics.drawDebug(
          PhysicsDebugDraw{
            .layer = 1000.0f,
          }
        );
      }
    });

    const RenderStats renderStats = Render::Stats();
    const PhysicsStats physicsStats = m_physics.stats();
    UI::Column(
      ContainerOptions{
        .padding = 20.0f,
        .width = UI::Fill,
        .height = UI::Fill,
      },
      [&] {
        UI::Column(
          ContainerOptions{
            .padding = 16.0f,
            .gap = 5.0f,
            .background = 0x121724E0,
            .borderColor = 0x5B7CFAFF,
            .borderWidth = 2.0f,
            .cornerRadius = 14.0f,
          },
          [&] {
            UI::Text(
              "Cass Engine 2D 🚀",
              TextOptions{.fontSize = 26.0f, .color = 0xFFFFFFFF}
            );
            UI::Text(
              "Batches: {} | Instances: {}", renderStats.drawCalls,
              renderStats.instanceCount
            );
            UI::Text(
              "Physics: {} bodies | sleeping: {} | contacts: {}",
              m_physics.bodyCount(), physicsStats.sleepingCount,
              physicsStats.contactCount
            );
            UI::Text("Mouse: ({:.0f}, {:.0f})", m_mouseX, m_mouseY);
            UI::Text("FPS: {}", m_fpsFrames);
          }
        );
        UI::Spacer();
        UI::Text(
          "Left/Right move  |  Up jump  |  Space shoot  |  F3 debug",
          TextOptions{.fontSize = 15.0f, .color = 0xA6B5D9FF}
        );
      }
    );
    updateTitle(dt);
  }

  void onEvent(const Event &event) override {
    if (const auto *key = std::get_if<KeyPressedEvent>(&event)) {
      if (key->key == Key::Space) {
        AudioManager::Play(m_machineGun);
      } else if (key->key == Key::F3) {
        m_debugDraw = !m_debugDraw;
      }
    }
  }
};

} // namespace

int main() {
  try {
    App app(
      WindowProperties{
        .width = 1280,
        .height = 720,
        .title = "Cass Engine 2D",
      }
    );
    app.run();
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
