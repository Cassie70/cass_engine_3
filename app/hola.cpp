#include <cass_linear.hpp>
#include <cstdint>
#include <random>
#include <vector>

import cass.engine.core.application;
import cass.engine.graphics.render;

using cass::linear::Vector2;
using namespace cass::engine;

struct Circle {
  Vector2<float> position;
  Vector2<float> velocity = {0, 0};
  float restitution = 0.9;
  float radius = 10;
  uint32_t color = 0xff0000ff;
};

class Simulation : public Application {
  std::vector<Circle> circles;
  float pixelsPerMeter = 100;
  float gravity = 9.81;
  float m_fpsTime = 0.0f;
  int m_fpsFrames = 0;
  std::string title;

public:
  Simulation(const WindowProperties &properties) : Application(properties) {

    title = properties.title;
    std::mt19937 rng(std::random_device{}());

    std::uniform_real_distribution<float> xDist(100, 1180);
    std::uniform_real_distribution<float> yDist(50, 400);
    std::uniform_real_distribution<float> velDist(-150, 150);

    for (int i = 0; i < 2000; i++) {
      circles.push_back({
        .position = {xDist(rng), yDist(rng)},
        .velocity = {velDist(rng), velDist(rng)},
        .restitution = 0.9f,
        .radius = 2.0f,
      });
    }
  }

private:
  void onUpdate(float dt) override {
    for (auto &c : circles) {
      c.velocity.y += gravity * pixelsPerMeter * dt;
      c.position += c.velocity * dt;

      // Floor collision
      float floor = window.getHeight() - c.radius;

      if (c.position.y > floor) {
        c.position.y = floor;
        c.velocity.y = -c.velocity.y * c.restitution;
      }

      // Right wall
      float right = window.getWidth() - c.radius;

      if (c.position.x > right) {
        c.position.x = right;
        c.velocity.x = -c.velocity.x * c.restitution;
      }

      // Left wall
      float left = c.radius;

      if (c.position.x < left) {
        c.position.x = left;
        c.velocity.x = -c.velocity.x * c.restitution;
      }
    }

    // 2. Ball-to-ball collisions
    for (int i = 0; i < circles.size(); i++) {
      for (int j = i + 1; j < circles.size(); j++) {
        auto &a = circles[i];
        auto &b = circles[j];

        Vector2<float> delta = b.position - a.position;

        float distanceSquared = delta.dot(delta);
        float minDistance = a.radius + b.radius;
        float minDistanceSquared = minDistance * minDistance;

        if (distanceSquared >= minDistanceSquared)
          continue;

        // Avoid division by zero
        if (distanceSquared < 0.0001f) {
          delta = {1.0f, 0.0f};
          distanceSquared = 1.0f;
        }

        // Approximate inverse square root (Newton-Raphson)
        float invDistance = 1.0f / std::sqrt(distanceSquared);

        Vector2<float> normal = delta * invDistance;

        // Mass
        float massA = a.radius * a.radius;
        float massB = b.radius * b.radius;

        float invMassA = 1.0f / massA;
        float invMassB = 1.0f / massB;
        float invMassSum = invMassA + invMassB;

        // Positional correction
        float distance = distanceSquared * invDistance;
        float penetration = minDistance - distance;

        a.position -= normal * (penetration * invMassA / invMassSum);
        b.position += normal * (penetration * invMassB / invMassSum);

        // Relative velocity
        Vector2<float> relativeVelocity = b.velocity - a.velocity;

        float velocityAlongNormal = relativeVelocity.dot(normal);

        if (velocityAlongNormal > 0.0f)
          continue;

        // Restitution
        float restitution = std::min(a.restitution, b.restitution);

        // Impulse
        float impulseMagnitude =
          -(1.0f + restitution) * velocityAlongNormal / invMassSum;

        Vector2<float> impulse = normal * impulseMagnitude;

        a.velocity -= impulse * invMassA;
        b.velocity += impulse * invMassB;
      }
    }
    // 3. Rendering
    for (const Circle &c : circles) {
      Render::Circle({
        .position = c.position,
        .radius = c.radius,
        .color = c.color,
      });
    }

    updateTitle(dt);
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
};

int main() {
  Simulation s({.title = "Bolas"});

  s.run();
  return 0;
}