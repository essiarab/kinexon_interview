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
  float field_length_m{kFieldMax};  // 100 m
  float field_width_m{kFieldMax};   // 100 m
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
            << "  -l, --length <meters>  Field length in meters (default: 100.0)\n"
            << "  -w, --width <meters>   Field width in meters (default: 100.0)\n"
            << "  -h, --help             Display this help message and exit\n\n"
            << "Examples:\n"
            << "  " << prog << "\n"
            << "  " << prog << " -e tcp://*:5556 -n 10 -r 10\n"
            << "  " << prog << " --players 22 --rate 20 --length 105 --width 68\n";
}

inline SimpleGeneratorConfig ParseSimpleGeneratorCommandLine(int argc, char* argv[]) noexcept {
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
    } else if (arg == "-l" || arg == "--length" || arg == "--field-length" ||
               arg == "--field_length") {
      if (i + 1 >= argc) {
        config.error = true;
        config.error_msg = arg + " requires length in meters.";
        return config;
      }
      config.field_length_m = std::stof(argv[++i]);
    } else if (arg == "-w" || arg == "--width" || arg == "--field-width" ||
               arg == "--field_width") {
      if (i + 1 >= argc) {
        config.error = true;
        config.error_msg = arg + " requires width in meters.";
        return config;
      }
      config.field_width_m = std::stof(argv[++i]);
    } else if (arg == "--fifa" || arg == "--fifa-regulation" || arg == "--fifa_regulation" ||
               arg == "--nba" || arg == "--nba-court" || arg == "--nba_court" ||
               arg == "--basketball" || arg == "--standard") {
      // Ignored per architecture specification: generator receives dimension metrics only
      continue;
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
      : SimpleEngine(config.endpoint, config.num_players, config.frequency_hz,
                     config.field_length_m, config.field_width_m) {}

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
