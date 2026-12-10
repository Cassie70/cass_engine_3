#include <Application.hpp>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>

using namespace cass::engine;

class App : public Application {
  TextureHandle m_spriteTex;
  FontHandle m_uiFont;
  Camera2D m_camera;
  float m_time = 0.0f;

  void onInit() override {
    Render::SetClearColor(Color::FromHex(0x141722FF));

    // Create a procedural 64x64 sprite texture (checker + gradient)
    constexpr uint32_t kSize = 64;
    std::array<uint8_t, kSize * kSize * 4> pixels{};
    for (uint32_t y = 0; y < kSize; ++y) {
      for (uint32_t x = 0; x < kSize; ++x) {
        bool checker = ((x / 8) + (y / 8)) % 2 == 0;
        size_t idx = (static_cast<size_t>(y) * kSize + x) * 4;
        pixels[idx + 0] = static_cast<uint8_t>(checker ? 240 : 80);
        pixels[idx + 1] = static_cast<uint8_t>((x * 255) / kSize);
        pixels[idx + 2] = static_cast<uint8_t>((y * 255) / kSize);
        pixels[idx + 3] = 255;
      }
    }
    m_spriteTex =
      Render::CreateTexture(kSize, kSize, pixels.data(), TextureFilter::Nearest);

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

  void onUpdate(float deltaTime) override {
    m_time += deltaTime;
    Vec2 vp = Render::GetViewportSize();
    m_camera.offset = {vp.x * 0.5f, vp.y * 0.5f};
    m_camera.position = {std::cos(m_time * 0.6f) * 60.0f, std::sin(m_time * 0.6f) * 30.0f};
    m_camera.zoom = 1.0f + 0.08f * std::sin(m_time * 1.2f);
  }

  void onRender() override {
    // --- World Space (Game) ---
    Render::BeginCamera(m_camera);

    Render::Rect({
      .position = {-220.0f, -140.0f},
      .size = {440.0f, 280.0f},
      .color = Color::FromHex(0x1E2436FF),
      .borderColor = Color::FromHex(0x3B486BFF),
      .borderWidth = 2.0f,
      .cornerRadius = 18.0f,
      .layer = 0.0f,
    });

    Render::Sprite({
      .position = {0.0f, 0.0f},
      .size = {96.0f, 96.0f},
      .uv = {},
      .texture = m_spriteTex,
      .color = Color::White(),
      .rotation = m_time,
      .pivot = {0.5f, 0.5f},
      .cornerRadius = 12.0f,
      .layer = 1.0f,
    });

    Render::Circle({
      .position = {-130.0f, 0.0f},
      .radius = 40.0f,
      .color = Color::FromHex(0xFF6B6BFF),
      .borderColor = Color::White(),
      .borderWidth = 3.0f,
      .layer = 1.0f,
    });

    Render::Line({
      .start = {-130.0f, 0.0f},
      .end = {130.0f, std::sin(m_time * 2.0f) * 60.0f},
      .thickness = 4.0f,
      .color = Color::FromHex(0x4ECDC4FF),
      .layer = 0.5f,
    });

    Render::EndCamera();

    // --- Screen Space (UI) ---
    Render::Rect({
      .position = {20.0f, 20.0f},
      .size = {420.0f, 110.0f},
      .color = {0.07f, 0.09f, 0.13f, 0.88f},
      .borderColor = Color::FromHex(0x5B7CFAFF),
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
        .color = Color::White(),
        .outlineColor = Color::Black(),
        .outlineWidth = 1.5f,
        .layer = 11.0f,
      });

      Render::Text({
        .font = m_uiFont,
        .text = std::format(
          "Batches (DrawCalls): {} | Instances: {}",
          stats.drawCalls, stats.instanceCount
        ),
        .position = {38.0f, 76.0f},
        .fontSize = 18.0f,
        .color = Color::FromHex(0xA6B5D9FF),
        .layer = 11.0f,
      });
    }
  }

public:
  explicit App(const WindowProperties &props) : Application(props) {}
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
