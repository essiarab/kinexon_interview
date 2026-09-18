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

#include "position.pb.h"
#include "simple_player.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_publisher.h"

namespace kinexon {

// ============================================================================
// Simulation Engine
// ============================================================================

/// \brief Encapsulates the entire 10 Hz baseline kinematic tracking simulation lifecycle.
class SimpleEngine {
 public:
  explicit SimpleEngine(std::string endpoint = "tcp://*:5556")
      : endpoint_(std::move(endpoint)), pub_(endpoint_) {}

  /// \brief Advances all athletes by one delta tick and publishes telemetry.
  void Step() {
    const uint64_t now_ms = NowMs();
    for (auto& p : players_) {
      p.Step(0.1f, rng_);
      p.ToProto(msg_, now_ms, rng_);
      pub_.Send(msg_);
    }
  }

  /// \brief Enters the drift-free 10 Hz broadcast loop until Stop() is invoked.
  int Run() {
    ScopedEngineRun guard(this);

    std::cout << "[Simple] Broadcasting on " << endpoint_ << " at " << kFrequencyHz << " Hz\n";

    const auto interval = std::chrono::milliseconds(1000 / kFrequencyHz);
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

  const std::array<SimplePlayer, kNumSensors>& Players() const { return players_; }

 private:
  std::string endpoint_;
  ZmqPublisher pub_;
  std::array<SimplePlayer, kNumSensors> players_{CreateDefaultPlayers()};
  std::mt19937 rng_{std::random_device{}()};
  Position msg_;
  std::atomic<bool> running_{false};
  friend class ScopedEngineRun<SimpleEngine>;
};

}  // namespace kinexon

#endif  // KINEXON_SIMPLE_ENGINE_H_
