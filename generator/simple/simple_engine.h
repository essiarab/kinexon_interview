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
#include "simple_player.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_publisher.h"

namespace kinexon {

// ============================================================================
// Generator Configuration & CLI Parsing
// ============================================================================

struct SimpleGeneratorConfig {
  std::string endpoint{"tcp://*:5556"};
  size_t num_players{kNumSensors};  // 10 players
  int frequency_hz{kFrequencyHz};   // 10 Hz
  bool help_requested{false};
  bool error{false};
  std::string error_msg;
};

inline void PrintSimpleGeneratorUsage(const char* prog) {
  std::cout << "Kinexon Simple LPS Telemetry Generator\n"
            << "Usage: " << prog << " [OPTIONS]\n\n"
            << "Options:\n"
            << "  -e, --endpoint <url>   ZeroMQ publisher endpoint (default: tcp://*:5556)\n"
            << "  -n, --players <count>  Number of athletes to simulate (default: 10)\n"
            << "  -r, --rate <hz>        Simulation tick rate in Hz (default: 10)\n"
            << "  -h, --help             Display this help message and exit\n\n"
            << "Examples:\n"
            << "  " << prog << "\n"
            << "  " << prog << " -e tcp://*:5556 -n 10 -r 10\n"
            << "  " << prog << " --players 22 --rate 20\n";
}

inline SimpleGeneratorConfig ParseSimpleGeneratorCommandLine(int argc, char* argv[]) {
  SimpleGeneratorConfig config;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      config.help_requested = true;
      return config;
    } else if (arg == "-e" || arg == "--endpoint") {
      if (i + 1 >= argc) {
        config.error = true;
        config.error_msg = arg + " requires an endpoint URL.";
        return config;
      }
      config.endpoint = argv[++i];
    } else if (arg == "-n" || arg == "--players") {
      if (i + 1 >= argc) {
        config.error = true;
        config.error_msg = arg + " requires a player count.";
        return config;
      }
      config.num_players = static_cast<size_t>(std::max(1, std::atoi(argv[++i])));
    } else if (arg == "-r" || arg == "--rate") {
      if (i + 1 >= argc) {
        config.error = true;
        config.error_msg = arg + " requires a frequency in Hz.";
        return config;
      }
      config.frequency_hz = std::max(1, std::atoi(argv[++i]));
    } else {
      config.error = true;
      config.error_msg = "Unknown option or unexpected positional argument: " + arg;
      return config;
    }
  }
  return config;
}

// ============================================================================
// Simulation Engine
// ============================================================================

/// \brief Encapsulates the baseline kinematic tracking simulation lifecycle.
class SimpleEngine {
 public:
  explicit SimpleEngine(const SimpleGeneratorConfig& config)
      : SimpleEngine(config.endpoint, config.num_players, config.frequency_hz) {}

  explicit SimpleEngine(std::string endpoint = "tcp://*:5556", size_t num_players = kNumSensors,
                        int frequency_hz = kFrequencyHz)
      : endpoint_(std::move(endpoint)),
        frequency_hz_(frequency_hz > 0 ? frequency_hz : kFrequencyHz),
        pub_(endpoint_),
        players_(CreateCustomPlayers(num_players)) {}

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
              << players_.size() << " athletes)\n";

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

 private:
  std::string endpoint_;
  int frequency_hz_{kFrequencyHz};
  ZmqPublisher pub_;
  std::vector<SimplePlayer> players_;
  std::mt19937 rng_{std::random_device{}()};
  Position msg_;
  std::atomic<bool> running_{false};
  friend class ScopedEngineRun<SimpleEngine>;
};

}  // namespace kinexon

#endif  // KINEXON_SIMPLE_ENGINE_H_
