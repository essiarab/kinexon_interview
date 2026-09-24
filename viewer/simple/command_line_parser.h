// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Command-line parser and usage formatter for SimpleViewer.

#ifndef KINEXON_SIMPLE_COMMAND_LINE_PARSER_H_
#define KINEXON_SIMPLE_COMMAND_LINE_PARSER_H_

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {

/// \brief Command-line parser and usage display for the simple pitch visualizer.
class CommandLineParser {
 public:
  /// \brief Formats and outputs the standard CLI options usage guide.
  static void PrintUsage(const char* prog) {
    std::cout
        << "Kinexon Simple 2D Pitch Visualizer\n"
        << "Usage: " << prog << " [OPTIONS]\n\n"
        << "Options:\n"
        << "  -e, --endpoint <url>     ZeroMQ subscriber endpoint (default: tcp://localhost:5556)\n"
        << "  -l, --length <meters>    Pitch length in meters (default: 100.0)\n"
        << "  -w, --width <meters>     Pitch width in meters (default: 100.0)\n"
        << "  --fifa                   Configure standard FIFA regulation pitch (105x68m)\n"
        << "  --nba                    Configure standard NBA basketball court (28.65x15.24m)\n"
        << "  --standard               Configure standard square pitch (100x100m)\n"
        << "  --snapshot <path>        Save canvas screenshot to image file and exit\n"
        << "  --frames <count>         Number of frames before saving snapshot (default: 15)\n"
        << "  --duration <seconds>     Seconds to capture before saving snapshot\n"
        << "  -h, --help               Display this help message and exit\n\n"
        << "Examples:\n"
        << "  " << prog << "\n"
        << "  " << prog << " --fifa\n"
        << "  " << prog << " --nba\n"
        << "  " << prog << " --snapshot /tmp/pitch.png --frames 30\n";
  }

  /// \brief Traverses argument vectors and maps flags into SimpleViewConfig parameters.
  static SimpleViewConfig Parse(int argc, char** argv) noexcept {
    SimpleViewConfig config;
    for (int i = 1; i < argc; ++i) {
      std::string norm_arg(argv[i]);
      for (char& c : norm_arg) {
        if (c == '_') {
          c = '-';
        }
      }
      try {
        if (norm_arg == "-h" || norm_arg == "--help") {
          config.SetHelpRequested(true);
          return config;
        }
        if (norm_arg == "--fifa" || norm_arg == "--fifa-regulation") {
          config.SetFifa();
        } else if (norm_arg == "--nba" || norm_arg == "--nba-court" || norm_arg == "--basketball") {
          config.SetNba();
        } else if (norm_arg == "--standard") {
          config.SetStandard();
        } else if (TakesValue(norm_arg)) {
          if (i + 1 >= argc) {
            config.SetError("Option " + norm_arg + " requires a value.");
            return config;
          }
          const std::string value = argv[++i];
          if (norm_arg == "-e" || norm_arg == "--endpoint") {
            config.SetEndpoint(value);
          } else if (norm_arg == "--snapshot") {
            config.SetSnapshotPath(value);
          } else if (norm_arg == "--frames") {
            config.SetSnapshotFrames(ParsePositiveInt(value));
          } else if (norm_arg == "--duration" || norm_arg == "--snapshot-duration") {
            config.SetSnapshotDurationS(ParseNonNegativeFloat(value));
          } else if (norm_arg == "-l" || norm_arg == "--length" || norm_arg == "--field-length") {
            // SetDimensions re-derives the stadium flag/name so custom geometry is never
            // rendered with a mismatched preset. Later options override earlier ones.
            config.SetDimensions(ParsePositive(value), config.FieldWidthM());
          } else {
            config.SetDimensions(config.FieldLengthM(), ParsePositive(value));
          }
        } else {
          config.SetError("Unknown option or unexpected positional argument: " +
                          std::string(argv[i]));
          return config;
        }
      } catch (const std::exception&) {
        config.SetError("Invalid numeric argument for option " + norm_arg);
        return config;
      }
    }
    return config;
  }

 private:
  /// \brief Returns true for options that consume the following argument as their value.
  static bool TakesValue(const std::string& opt) {
    return opt == "-e" || opt == "--endpoint" || opt == "--snapshot" || opt == "--frames" ||
           opt == "--duration" || opt == "--snapshot-duration" || opt == "-l" ||
           opt == "--length" || opt == "--field-length" || opt == "-w" || opt == "--width" ||
           opt == "--field-width";
  }

  /// \brief Parses a whole-string number, throwing std::invalid_argument on trailing garbage.
  template <typename T>
  static T ParseStrict(const std::string& text) {
    size_t consumed = 0;
    T value{};
    if constexpr (std::is_same_v<T, int>) {
      value = std::stoi(text, &consumed);
    } else {
      value = std::stof(text, &consumed);
    }
    if (consumed != text.size()) {
      throw std::invalid_argument("trailing characters in numeric argument");
    }
    return value;
  }

  /// \brief Parses a strictly positive integer, throwing std::invalid_argument otherwise.
  static int ParsePositiveInt(const std::string& text) {
    const auto value = ParseStrict<int>(text);
    if (value <= 0) {
      throw std::invalid_argument("expected a positive integer");
    }
    return value;
  }

  /// \brief Parses a finite, strictly positive float, throwing std::invalid_argument otherwise.
  static float ParsePositive(const std::string& text) {
    const auto value = ParseStrict<float>(text);
    if (!std::isfinite(value) || value <= 0.0f) {
      throw std::invalid_argument("expected a positive value");
    }
    return value;
  }

  /// \brief Parses a finite, non-negative float, throwing std::invalid_argument otherwise.
  static float ParseNonNegativeFloat(const std::string& text) {
    const auto value = ParseStrict<float>(text);
    if (!std::isfinite(value) || value < 0.0f) {
      throw std::invalid_argument("expected a non-negative finite value");
    }
    return value;
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_COMMAND_LINE_PARSER_H_
