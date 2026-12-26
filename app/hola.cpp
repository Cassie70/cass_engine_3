#include <exception>
#include <iostream>

import cass.engine.core.application;
import cass.engine.window.window_properties;
import cass.engine.event.event;
import cass.engine.graphics.types;

using namespace cass::engine;

struct Circle {
  Vec2 position;
  float radius;
  uint32_t color;
  Vec2 velocity;
  bool isDragging;
  float restitution;
};

class Prueba : public Application {
private:
  Circle c{{640, 50}, 20, 0xff0000ff};
  float pixelPerMeter = 100;
  float gravity = 9.81 * pixelPerMeter;
  double mousePositionX = 0.0;
  double mousePositionY = 0.0;
  Vec2 dragOffset;

public:
  Prueba(const WindowProperties &properties) : Application(properties) {
    c.restitution = 0.9;
    c.isDragging = false;
  }

private:
  void onUpdate(float dt) override {
    window.getCursorPosition(mousePositionX, mousePositionY);
    Vec2 cursor(mousePositionX, mousePositionY);

    if (c.isDragging) {
      c.position = cursor + dragOffset;
      c.velocity = {0, 0};
    }

    float floor = window.getHeight() - c.radius;

    c.velocity.y += gravity * dt;
    c.position += c.velocity * dt;

    if (c.position.y > floor) {
      c.position.y = floor;
      c.velocity.y = -c.velocity.y * c.restitution;
    }

    Render::Circle(
      CircleProperties{
        .position = c.position,
        .radius = c.radius,
        .color = c.color,
      }
    );
  }

  void onEvent(const Event &event) override {
    dispatchEvent(
      event,
      [this](const MouseButtonPressedEvent &mouseEvent) {
        if (mouseEvent.button != Mouse::Left)
          return;

        Vec2 cursor(mousePositionX, mousePositionY);
        Vec2 distance = cursor - c.position;

        if (distance.magnitude() <= c.radius) {
          c.isDragging = true;
          dragOffset = c.position - cursor;
          c.velocity = {0, 0};
        }
      },
      [this](const MouseButtonReleasedEvent &mouseEvent) {
        if (mouseEvent.button == Mouse::Left) {
          c.isDragging = false;
        }
      }
    );
  }
};

int main() {
  try {
    Prueba app(
      WindowProperties{
        .width = 1280,
        .height = 720,
        .title = "Prueba OMG",
      }
    );
    app.run();
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}