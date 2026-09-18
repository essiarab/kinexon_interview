// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Defines field dimensions, canvas sizing, coordinate projection, and CLI argument parsing.

#ifndef KINEXON_SIMPLE_VIEW_CONFIG_H_
#define KINEXON_SIMPLE_VIEW_CONFIG_H_

#include <cmath>
#include <cstdint>
#include <iostream>
#include <opencv2/core.hpp>
#include <string>

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Fixed Pitch Dimensions & Display Constants
// ============================================================================

constexpr float kFieldLengthM = 100.0f;
constexpr float kFieldWidthM = 100.0f;
constexpr float kScalePxPerM = 8.0f;
constexpr int kMarginPx = 50;
constexpr int kCanvasWidthPx = 900;
constexpr int kCanvasHeightPx = 900;

// ============================================================================
// Simple Pitch Coordinate Mapping & Configuration
// ============================================================================

struct SimpleViewConfig {
  float field_length_m{kFieldLengthM};
  float field_width_m{kFieldWidthM};
  float scale_px_per_m{kScalePxPerM};
  int margin_px{kMarginPx};
  int canvas_width_px{kCanvasWidthPx};
  int canvas_height_px{kCanvasHeightPx};

  std::string endpoint{"tcp://localhost:5556"};
  std::string window_title{"Kinexon Simple LPS Viewer (100x100m)"};
  std::string snapshot_path;
  int snapshot_frames{15};
  float snapshot_duration_s{0.0f};
  bool help_requested{false};

  SimpleViewConfig() { RecalculateDimensions(); }

  void SetDimensions(float length_m, float width_m) {
    field_length_m = length_m;
    field_width_m = width_m;
    RecalculateDimensions();
  }

  void RecalculateDimensions() {
    canvas_width_px = static_cast<int>(std::round(field_length_m * scale_px_per_m)) + 2 * margin_px;
    canvas_height_px = static_cast<int>(std::round(field_width_m * scale_px_per_m)) + 2 * margin_px;
    window_title = "Kinexon Simple LPS Viewer (" +
                   std::to_string(static_cast<int>(field_length_m)) + "x" +
                   std::to_string(static_cast<int>(field_width_m)) + "m)";
  }

  cv::Point2i ToScreen(float x_m, float y_m) const {
    int px = margin_px + static_cast<int>(std::round(x_m * scale_px_per_m));
    int py = margin_px + static_cast<int>(std::round((field_width_m - y_m) * scale_px_per_m));
    return {px, py};
  }

  int ToPixels(float distance_m) const {
    return static_cast<int>(std::round(distance_m * scale_px_per_m));
  }

  cv::Rect PitchRectPx() const {
    int w = ToPixels(field_length_m);
    int h = ToPixels(field_width_m);
    return cv::Rect(margin_px, margin_px, w, h);
  }
};

inline void PrintViewerUsage(const char* prog) {
  std::cout
      << "Kinexon Simple 2D Pitch Visualizer\n"
      << "Usage: " << prog << " [OPTIONS]\n\n"
      << "Options:\n"
      << "  --endpoint <url>         ZeroMQ subscriber endpoint (default: tcp://localhost:5556)\n"
      << "  -l, --length <meters>    Pitch length in meters (default: 100.0)\n"
      << "  -w, --width <meters>     Pitch width in meters (default: 100.0)\n"
      << "  --fifa                   Configure standard FIFA regulation pitch (105x68m)\n"
      << "  --snapshot <path>        Save canvas screenshot to image file and exit\n"
      << "  --frames <count>         Number of frames before saving snapshot (default: 15)\n"
      << "  --duration <seconds>     Seconds to capture before saving snapshot\n"
      << "  -h, --help               Display this help message and exit\n\n"
      << "Examples:\n"
      << "  " << prog << "\n"
      << "  " << prog << " --fifa\n"
      << "  " << prog << " --snapshot /tmp/pitch.png --frames 30\n";
}

inline SimpleViewConfig ParseSimpleViewerCommandLine(int argc, char* argv[]) {
  SimpleViewConfig config;
  for (int i = 1; i < argc; ++i) {
    std::string norm_arg(argv[i]);
    for (char& c : norm_arg) {
      if (c == '_')
        c = '-';
    }
    if (norm_arg == "-h" || norm_arg == "--help") {
      config.help_requested = true;
      return config;
    } else if (norm_arg == "--endpoint" && i + 1 < argc) {
      config.endpoint = argv[++i];
    } else if ((norm_arg == "--length" || norm_arg == "-l" || norm_arg == "--field-length") &&
               i + 1 < argc) {
      try {
        config.field_length_m = std::stof(argv[++i]);
        config.RecalculateDimensions();
      } catch (const std::exception& e) {
        std::cerr << "Invalid numeric argument for " << norm_arg << ": " << argv[i] << "\n";
      }
    } else if ((norm_arg == "--width" || norm_arg == "-w" || norm_arg == "--field-width") &&
               i + 1 < argc) {
      try {
        config.field_width_m = std::stof(argv[++i]);
        config.RecalculateDimensions();
      } catch (const std::exception& e) {
        std::cerr << "Invalid numeric argument for " << norm_arg << ": " << argv[i] << "\n";
      }
    } else if (norm_arg == "--fifa" || norm_arg == "--fifa-regulation") {
      config.SetDimensions(105.0f, 68.0f);
    } else if (norm_arg == "--snapshot" && i + 1 < argc) {
      config.snapshot_path = argv[++i];
    } else if (norm_arg == "--frames" && i + 1 < argc) {
      try {
        config.snapshot_frames = std::stoi(argv[++i]);
      } catch (const std::exception& e) {
        std::cerr << "Invalid numeric argument for " << norm_arg << ": " << argv[i] << "\n";
      }
    } else if ((norm_arg == "--duration" || norm_arg == "--snapshot-duration") && i + 1 < argc) {
      try {
        config.snapshot_duration_s = std::stof(argv[++i]);
      } catch (const std::exception& e) {
        std::cerr << "Invalid numeric argument for " << norm_arg << ": " << argv[i] << "\n";
      }
    }
  }
  return config;
}

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_VIEW_CONFIG_H_
