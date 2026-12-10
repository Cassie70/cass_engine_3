#include "graphics/Render.hpp"
#include <Application.hpp>
#include <exception>
#include <filesystem>
#include <iostream>

using namespace cass::engine;

class App : public Application {
private:
  TextureHandle m_spriteTex;
  FontHandle m_uiFont;
  Camera2D m_camera;
  float m_time = 0.0f;

  float m_TimeAccumulator = 0.0f;
  int m_FrameCount = 0;
  std::string title;

public:
  App(const WindowProperties &props) : Application(props) {

    title = props.title;

    Render::SetClearColor(0x141722FF);

    m_spriteTex = Render::LoadTexture("assets/thumb.jpg");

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

    // --- World Space (Game) ---
    Render::BeginCamera(m_camera);

    Render::Sprite({
      .position = {0, 0},
      .size = {100, 100},
      .texture = m_spriteTex,
      .pivot = {0.5, 0.5},
    });

    Render::EndCamera();

    // --- Screen Space (UI) ---
    Render::Rectangle({
      .position = {20.0f, 20.0f},
      .size = {420.0f, 110.0f},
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
        .text = "Cass Engine 2D - Vulkan 1.4 🚀 ñññ",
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
    }

    showInfo(deltaTime);
  }

  void showInfo(float deltaTime) {
    m_TimeAccumulator += deltaTime;
    m_FrameCount++;

    if (m_TimeAccumulator >= 1.0f) {
      int fps = m_FrameCount;

      std::string newTitle = title + " | FPS: " + std::to_string(fps);

      Application::window.setTitle(newTitle);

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
