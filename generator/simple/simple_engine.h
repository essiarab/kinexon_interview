// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// 10 Hz baseline simulation engine runner and lifecycle management.

#ifndef KINEXON_SIMPLE_ENGINE_H_
#define KINEXON_SIMPLE_ENGINE_H_

#include <array>
#include <atomic>
#include <chrono>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "position.pb.h"
#include "simple_generator_config.h"
#include "simple_player.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_publisher.h"

namespace kinexon {

// ============================================================================
// Simulation Engine
// ============================================================================

/// \brief Encapsulates the baseline kinematic tracking simulation lifecycle.
class SimpleEngine {
 public:
  explicit SimpleEngine(const SimpleGeneratorConfig& config)
      : SimpleEngine(config.Endpoint(), config.NumPlayers(), config.FrequencyHz(),
                     config.FieldLengthM(), config.FieldWidthM()) {}

  explicit SimpleEngine(std::string endpoint = "tcp://*:5556", size_t num_players = kNumSensors,
                        int frequency_hz = kFrequencyHz, float field_length_m = kFieldMax,
                        float field_width_m = kFieldMax)
      : endpoint_(std::move(endpoint)),
        frequency_hz_(frequency_hz > 0 ? frequency_hz : kFrequencyHz),
        field_length_m_(field_length_m > 0.0f ? field_length_m : kFieldMax),
        field_width_m_(field_width_m > 0.0f ? field_width_m : kFieldMax),
        pub_(endpoint_),
        players_(CreateCustomPlayers(num_players, field_length_m_, field_width_m_)) {}

  /// \brief Advances all athletes by one delta tick and publishes telemetry.
  void Step() {
    const uint64_t now_ms = NowMs();
    const float dt = 1.0f / static_cast<float>(frequency_hz_);
    for (auto& p : players_) {
      p.Step(dt, rng_);
      p.ToProto(msg_, now_ms, rng_);
      pub_.Send(msg_);
    }
  }

  /// \brief Enters the drift-free broadcast loop until Stop() is invoked.
  int Run() {
    ScopedEngineRun guard(this);

    std::cout << "[Simple] Broadcasting on " << endpoint_ << " at " << frequency_hz_ << " Hz ("
              << players_.size() << " athletes) | Field: " << field_length_m_ << "x"
              << field_width_m_ << "m\n";

    const auto interval = std::chrono::microseconds(1'000'000 / frequency_hz_);
    auto next_tick = std::chrono::steady_clock::now();

    while (running_) {
      Step();
      next_tick += interval;
      std::this_thread::sleep_until(next_tick);
    }

    std::cout << "\n[Simple] Stopped cleanly.\n";
    return 0;
  }

  /// \brief Signals the broadcast loop to terminate cleanly.
  void Stop() { running_ = false; }

  /// \brief Queries whether the engine loop is actively running.
  bool IsRunning() const { return running_.load(); }

  const std::vector<SimplePlayer>& Players() const { return players_; }
  int FrequencyHz() const { return frequency_hz_; }
  [[nodiscard]] float FieldLengthM() const { return field_length_m_; }
  [[nodiscard]] float FieldWidthM() const { return field_width_m_; }

 private:
  std::string endpoint_;
  int frequency_hz_{kFrequencyHz};
  float field_length_m_{kFieldMax};
  float field_width_m_{kFieldMax};
  ZmqPublisher pub_;
  std::vector<SimplePlayer> players_;
  std::mt19937 rng_{std::random_device{}()};
  Position msg_;
  std::atomic<bool> running_{false};
  friend class ScopedEngineRun<SimpleEngine>;
};

}  // namespace kinexon

#endif  // KINEXON_SIMPLE_ENGINE_H_
