#include <core/Application.hpp>
#include <exception>
#include <iostream>
#include <ostream>
#include <print>

using namespace cass::engine;

class App : public Application {

  void onUpdate(float deltaTime) override {
    std::println("hola {}", Application::window.getHeight());
  }

public:
  App(WindowProperties props) : Application(props) {
    Application::window.setTitle("10000");
  }
};

int main() {

  try {
    App app({.width = 800, .height = 600, .title = "Hola"});
    app.run();
  } catch (const std::exception &e) {
    std::cerr << e.what() << std::endl;
  }
  return 0;
}