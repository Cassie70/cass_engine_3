#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

import cass.engine.core.application;
import cass.engine.core.geometry;
import cass.engine.graphics.animated_sprite;
import cass.engine.graphics.render;
import cass.engine.graphics.resources;
import cass.engine.graphics.text.font;
import cass.engine.graphics.tilemap2d;
import cass.engine.physics;
import cass.engine.physics.types;
import cass.engine.ui;
import cass.engine.window.window_properties;
import cass.engine.world.level2d;

using namespace cass::engine;
using namespace std::chrono_literals;

namespace {

enum class TestLayer { Ground = 1 };
enum class TestTile : std::uint16_t { Ground = 1 };
enum class TestAnimation { Idle };

using TestLevel = Level2D<TestTile, TestLayer>;

TestLevel makeLevel() {
  TestLevel level;
  level.addLayer(TestLayer::Ground);
  level.useLayer(TestLayer::Ground);
  level.addSolid(
    TestTile::Ground,
    PixelBox{.x = -96.0f, .y = 40.0f, .width = 192.0f, .height = 64.0f}
  );
  return level;
}

std::filesystem::path asset(const char *name) {
  return std::filesystem::path(CASS_SOURCE_DIR) / "app" / "assets" / name;
}

class IntegrationApp final : public Application {
public:
  IntegrationApp()
      : Application(
          WindowProperties{
            .width = 320,
            .height = 240,
            .title = "Cass Engine integration test",
            .resizable = false,
          }
        ),
        m_map(
          asset("spritesheet.png"), 32.0f, TileMap2DOptions{.sourceCell = 16}
        ),
        m_coati(
          asset("coati.png"), AnimatedSpriteOptions{.frame = {16.0f, 16.0f}}
        ),
        m_level(makeLevel()) {
    m_map.defineNineSlice(
      TestTile::Ground, {16, 17, 18, 32, 33, 34, 48, 49, 50}
    );
    m_map.addLayer(TestLayer::Ground, {.z = -10.0f});
    m_map.useLevel(m_level);
    m_group = m_physics.addStaticBoxes(m_level.solids());
    m_ball = m_physics.addCircle(
      CircleBodyDesc{
        .position = m_physics.toMeters({0.0f, -40.0f}),
        .radius = 0.25f,
      }
    );

    m_coati.addAnimation(
      TestAnimation::Idle,
      AnimationDesc{.frames = {0, 1}, .frameDuration = 100ms}
    );
    m_coati.play(TestAnimation::Idle);
    m_coati.update(0.05f);
  }

  int frames = 0;

private:
  TileMap2D m_map;
  AnimatedSprite m_coati;
  TestLevel m_level;
  PhysicsWorld2D m_physics{PhysicsWorld2DOptions{
    .pixelsPerMeter = 80.0f,
    .gravityY = -9.81f,
  }};
  StaticColliderGroup m_group;
  BodyHandle m_ball;

  void onUpdate(float dt) override {
    m_physics.step(dt);
    m_coati.update(dt);
    m_map.update(dt);
    Render::Clear(0x10141EFF);
    Render::World([&] {
      m_map.draw();
      Render::AnimatedSprite(
        m_coati, {0.0f, 40.0f},
        AnimatedSpriteDrawOptions{.size = {40.0f, 40.0f}}
      );
      Render::PhysicsDebug(m_physics);
    });
    UI::Column(
      ContainerOptions{.padding = 8.0f, .width = UI::Fill, .height = UI::Fill},
      [&] {
        UI::Column(
          ContainerOptions{
            .padding = 8.0f,
            .background = 0x121724E0,
            .cornerRadius = 8.0f,
          },
          [&] {
            UI::Text("Cass Engine 2D 🚀", TextOptions{.fontSize = 16.0f});
            UI::Text(
              "Physics: {} bodies", TextOptions{.fontSize = 16.0f},
              m_physics.bodyCount()
            );
          }
        );
        UI::Spacer();
        UI::Text(
          "UI layout, render and physics integration",
          TextOptions{.fontSize = 16.0f}
        );
      }
    );
    ++frames;
  }
};

} // namespace

int main() {
  try {
    bool uiRejectedOutsideFrame = false;
    try {
      UI::Text("outside a frame");
    } catch (const std::logic_error &) {
      uiRejectedOutsideFrame = true;
    }
    if (!uiRejectedOutsideFrame) {
      std::cerr << "FAIL: UI accepted a call outside the frame\n";
      return 1;
    }
    bool renderRejectedOutsideFrame = false;
    try {
      Render::Clear(0x000000FF);
    } catch (const std::logic_error &) {
      renderRejectedOutsideFrame = true;
    }
    if (!renderRejectedOutsideFrame) {
      std::cerr << "FAIL: Render accepted a call outside the frame\n";
      return 1;
    }

    IntegrationApp app;
    for (int i = 0; i < 3; ++i) {
      app.step();
    }
    if (app.frames != 3) {
      std::cerr << "FAIL: application did not run three frames\n";
      return 1;
    }
    std::cout << "engine_integration_tests: all checks passed\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
}
