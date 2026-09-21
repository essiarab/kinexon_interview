// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Command-line parser and usage formatter for SimpleViewer.

#ifndef KINEXON_SIMPLE_COMMAND_LINE_PARSER_H_
#define KINEXON_SIMPLE_COMMAND_LINE_PARSER_H_

#include <iostream>
#include <string>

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
        << "  --endpoint <url>         ZeroMQ subscriber endpoint (default: tcp://localhost:5556)\n"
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
  static SimpleViewConfig Parse(int argc, char* argv[]) noexcept {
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
        } else if (norm_arg == "--endpoint" && i + 1 < argc) {
          config.SetEndpoint(argv[++i]);
        } else if ((norm_arg == "--length" || norm_arg == "-l" || norm_arg == "--field-length") &&
                   i + 1 < argc) {
          config.SetFieldLengthM(std::stof(argv[++i]));
        } else if ((norm_arg == "--width" || norm_arg == "-w" || norm_arg == "--field-width") &&
                   i + 1 < argc) {
          config.SetFieldWidthM(std::stof(argv[++i]));
        } else if (norm_arg == "--fifa" || norm_arg == "--fifa-regulation") {
          config.SetFifa();
        } else if (norm_arg == "--nba" || norm_arg == "--nba-court" || norm_arg == "--basketball") {
          config.SetNba();
        } else if (norm_arg == "--standard") {
          config.SetStandard();
        } else if (norm_arg == "--snapshot" && i + 1 < argc) {
          config.SetSnapshotPath(argv[++i]);
        } else if (norm_arg == "--frames" && i + 1 < argc) {
          config.SetSnapshotFrames(std::stoi(argv[++i]));
        } else if ((norm_arg == "--duration" || norm_arg == "--snapshot-duration") &&
                   i + 1 < argc) {
          config.SetSnapshotDurationS(std::stof(argv[++i]));
        }
      } catch (const std::exception& e) {
        config.SetError("Invalid numeric argument for option " + norm_arg);
        return config;
      }
    }
    return config;
  }
};

/// \brief Standalone forwarding wrapper for printing CLI usage.
inline void PrintViewerUsage(const char* prog) {
  CommandLineParser::PrintUsage(prog);
}

/// \brief Standalone forwarding wrapper for parsing CLI arguments.
inline SimpleViewConfig ParseSimpleViewerCommandLine(int argc, char* argv[]) noexcept {
  return CommandLineParser::Parse(argc, argv);
}

inline SimpleViewConfig SimpleViewConfig::FromCommandLine(int argc, char* argv[]) noexcept {
  return CommandLineParser::Parse(argc, argv);
}

inline void SimpleViewConfig::PrintUsage(const char* prog) {
  CommandLineParser::PrintUsage(prog);
}

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_COMMAND_LINE_PARSER_H_
