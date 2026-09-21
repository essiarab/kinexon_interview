// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Encapsulated configuration and CLI options for the LPS telemetry generator.

#ifndef KINEXON_SIMPLE_GENERATOR_CONFIG_H_
#define KINEXON_SIMPLE_GENERATOR_CONFIG_H_

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>

#include "simple_player.h"

namespace kinexon {

constexpr size_t kMaxPlayers = 10'000;  ///< Max athletes accepted from the CLI.
constexpr int kMaxFrequencyHz = 1'000;  ///< Max tick rate (Hz) accepted from the CLI.

/// \brief Encapsulated configuration and CLI options for the LPS telemetry generator.
class SimpleGeneratorConfig {
 public:
  SimpleGeneratorConfig() = default;

  // Domain mutators with invariant enforcement
  SimpleGeneratorConfig& SetEndpoint(std::string endpoint) {
    endpoint_ = std::move(endpoint);
    return *this;
  }

  SimpleGeneratorConfig& SetNumPlayers(size_t count) noexcept {
    num_players_ = std::max(size_t{1}, count);
    return *this;
  }

  SimpleGeneratorConfig& SetFrequencyHz(int hz) noexcept {
    frequency_hz_ = std::max(1, hz);
    return *this;
  }

  SimpleGeneratorConfig& SetFieldDimensions(float length_m, float width_m) noexcept {
    field_length_m_ = (length_m > 0.0f) ? length_m : kFieldMax;
    field_width_m_ = (width_m > 0.0f) ? width_m : kFieldMax;
    return *this;
  }

  SimpleGeneratorConfig& SetFieldLengthM(float length_m) noexcept {
    field_length_m_ = (length_m > 0.0f) ? length_m : kFieldMax;
    return *this;
  }

  SimpleGeneratorConfig& SetFieldWidthM(float width_m) noexcept {
    field_width_m_ = (width_m > 0.0f) ? width_m : kFieldMax;
    return *this;
  }

  SimpleGeneratorConfig& SetHelpRequested(bool requested = true) noexcept {
    help_requested_ = requested;
    return *this;
  }

  SimpleGeneratorConfig& SetError(std::string message) {
    error_ = true;
    error_msg_ = std::move(message);
    return *this;
  }

  void ClearError() noexcept {
    error_ = false;
    error_msg_.clear();
  }

  // Const accessors (PascalCase)
  [[nodiscard]] const std::string& Endpoint() const noexcept { return endpoint_; }
  [[nodiscard]] size_t NumPlayers() const noexcept { return num_players_; }
  [[nodiscard]] int FrequencyHz() const noexcept { return frequency_hz_; }
  [[nodiscard]] float FieldLengthM() const noexcept { return field_length_m_; }
  [[nodiscard]] float FieldWidthM() const noexcept { return field_width_m_; }
  [[nodiscard]] bool HelpRequested() const noexcept { return help_requested_; }
  [[nodiscard]] bool Error() const noexcept { return error_; }
  [[nodiscard]] const std::string& ErrorMsg() const noexcept { return error_msg_; }

  // Static CLI Parser & Usage
  static void PrintUsage(const char* prog) {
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

  static SimpleGeneratorConfig FromCommandLine(int argc, char* argv[]) noexcept {
    SimpleGeneratorConfig config;
    for (int i = 1; i < argc; ++i) {
      const std::string arg = argv[i];
      if (arg == "-h" || arg == "--help") {
        config.SetHelpRequested(true);
        return config;
      } else if (arg == "-e" || arg == "--endpoint") {
        if (i + 1 >= argc) {
          config.SetError(arg + " requires an endpoint URL.");
          return config;
        }
        config.SetEndpoint(argv[++i]);
      } else if (arg == "-n" || arg == "--players") {
        if (i + 1 >= argc) {
          config.SetError(arg + " requires a player count.");
          return config;
        }
        long count = 0;
        if (!ParseInt(argv[++i], 1, static_cast<long>(kMaxPlayers), count)) {
          config.SetError(arg + " expects an integer between 1 and " + std::to_string(kMaxPlayers) +
                          ", got '" + argv[i] + "'.");
          return config;
        }
        config.SetNumPlayers(static_cast<size_t>(count));
      } else if (arg == "-r" || arg == "--rate") {
        if (i + 1 >= argc) {
          config.SetError(arg + " requires a frequency in Hz.");
          return config;
        }
        long hz = 0;
        if (!ParseInt(argv[++i], 1, kMaxFrequencyHz, hz)) {
          config.SetError(arg + " expects an integer between 1 and " +
                          std::to_string(kMaxFrequencyHz) + ", got '" + argv[i] + "'.");
          return config;
        }
        config.SetFrequencyHz(static_cast<int>(hz));
      } else if (arg == "-l" || arg == "--length" || arg == "--field-length" ||
                 arg == "--field_length") {
        if (i + 1 >= argc) {
          config.SetError(arg + " requires length in meters.");
          return config;
        }
        float length_m = 0.0f;
        if (!ParsePositiveFloat(argv[++i], length_m)) {
          config.SetError(arg + " expects a positive number of meters, got '" + argv[i] + "'.");
          return config;
        }
        config.SetFieldLengthM(length_m);
      } else if (arg == "-w" || arg == "--width" || arg == "--field-width" ||
                 arg == "--field_width") {
        if (i + 1 >= argc) {
          config.SetError(arg + " requires width in meters.");
          return config;
        }
        float width_m = 0.0f;
        if (!ParsePositiveFloat(argv[++i], width_m)) {
          config.SetError(arg + " expects a positive number of meters, got '" + argv[i] + "'.");
          return config;
        }
        config.SetFieldWidthM(width_m);
      } else if (arg == "--fifa" || arg == "--fifa-regulation" || arg == "--fifa_regulation" ||
                 arg == "--nba" || arg == "--nba-court" || arg == "--nba_court" ||
                 arg == "--basketball" || arg == "--standard") {
        // Ignored per architecture specification: generator receives dimension metrics only
        continue;
      } else {
        config.SetError("Unknown option or unexpected positional argument: " + arg);
        return config;
      }
    }
    return config;
  }

 private:
  /// \brief Strictly parses a base-10 integer in [min, max]; rejects trailing garbage.
  static bool ParseInt(const char* text, long min, long max, long& out) noexcept {
    errno = 0;
    char* end = nullptr;
    const long value = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE || value < min || value > max) {
      return false;
    }
    out = value;
    return true;
  }

  /// \brief Strictly parses a finite, strictly positive float; rejects trailing garbage.
  static bool ParsePositiveFloat(const char* text, float& out) noexcept {
    errno = 0;
    char* end = nullptr;
    const float value = std::strtof(text, &end);
    if (end == text || *end != '\0' || errno == ERANGE || !std::isfinite(value) || value <= 0.0f) {
      return false;
    }
    out = value;
    return true;
  }

  std::string endpoint_{"tcp://*:5556"};
  size_t num_players_{kNumSensors};  // 10 players
  int frequency_hz_{kFrequencyHz};   // 10 Hz
  float field_length_m_{kFieldMax};  // 100 m
  float field_width_m_{kFieldMax};   // 100 m
  bool help_requested_{false};
  bool error_{false};
  std::string error_msg_;
};

inline void PrintSimpleGeneratorUsage(const char* prog) {
  SimpleGeneratorConfig::PrintUsage(prog);
}

inline SimpleGeneratorConfig ParseSimpleGeneratorCommandLine(int argc, char* argv[]) noexcept {
  return SimpleGeneratorConfig::FromCommandLine(argc, argv);
}

}  // namespace kinexon

#endif  // KINEXON_SIMPLE_GENERATOR_CONFIG_H_
