export module cass.engine.core.time;

export namespace cass::engine {

/// Monotonic engine clock.
///
/// `Application::step()` samples it once per frame, so a game running through
/// the engine never has to drive it. A custom loop calls `Update()` itself.
class Time {
public:
  /// Samples the clock and publishes the elapsed delta.
  static void Update() noexcept;

  /// Seconds since the process started.
  static float GetTime() noexcept;

  /// Seconds elapsed between the two most recent `Update()` calls.
  /// Pure getter: reading it never advances the clock.
  static float GetDeltaTime() noexcept;

private:
  static float s_lastSampleTime;
  static float s_deltaTime;
};

} // namespace cass::engine
