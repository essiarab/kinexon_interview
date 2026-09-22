// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Headless snapshot capture controller and stopping condition logic.

#ifndef KINEXON_SIMPLE_SNAPSHOT_RUNNER_H_
#define KINEXON_SIMPLE_SNAPSHOT_RUNNER_H_

#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <iostream>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <string>
#include <thread>

namespace kinexon {
namespace simple_viewer {

/// \brief Target options for headless screenshot capture.
struct SnapshotOptions {
  std::string output_path;
  int target_frames{15};
  float target_duration_s{0.0f};
};

/// \brief Writes an image to disk, reporting failures instead of throwing.
///
/// cv::imwrite throws cv::Exception for unsupported extensions and returns false for other
/// failures (e.g. missing directory), so both paths are handled here.
inline bool WriteSnapshotImage(const std::string& path, const cv::Mat& frame) noexcept {
  try {
    // Security check: Reject path traversal sequences ("..") to prevent unauthorized file writes
    std::filesystem::path fs_path(path);
    for (const auto& part : fs_path) {
      if (part == "..") {
        std::cerr
            << "[SimpleViewer Error] Security violation: path traversal ('..') is not permitted: "
            << path << "\n";
        return false;
      }
    }

    if (cv::imwrite(path, frame)) {
      return true;
    }
    std::cerr << "[SimpleViewer Error] Failed to write snapshot to " << path << "\n";
  } catch (const cv::Exception& e) {
    std::cerr << "[SimpleViewer Error] Failed to write snapshot to " << path << ": " << e.what()
              << "\n";
  } catch (const std::exception& e) {
    std::cerr << "[SimpleViewer Error] Failed to process snapshot path " << path << ": " << e.what()
              << "\n";
  }
  return false;
}

/// \brief Executes headless frame capture and manages stopping criteria.
class SnapshotRunner {
 public:
  /// \brief Evaluates whether headless snapshot capture should terminate.
  [[nodiscard]] static bool ShouldStop(const SnapshotOptions& options, size_t track_count,
                                       int frames_captured, double elapsed_seconds) noexcept {
    if (options.target_duration_s > 0.0f) {
      if (track_count == 0 && elapsed_seconds > 10.0) {
        return true;
      }
      return elapsed_seconds >= options.target_duration_s;
    }
    if (frames_captured >= options.target_frames) {
      return true;
    }
    return track_count == 0 && elapsed_seconds > 5.0;
  }

  /// \brief Runs headless capture until stopping criteria are satisfied, saving image to disk.
  static int Run(const SnapshotOptions& options, std::atomic<bool>& running,
                 const std::function<size_t()>& step_fn, const std::function<cv::Mat()>& render_fn,
                 const std::function<size_t()>& track_count_fn) {
    if (options.target_duration_s > 0.0f) {
      std::cout << "[SimpleViewer] Capturing snapshot after " << options.target_duration_s
                << "s to " << options.output_path << "...\n";
    } else {
      std::cout << "[SimpleViewer] Capturing " << options.target_frames << " frames to "
                << options.output_path << "...\n";
    }

    int frames_captured = 0;
    const auto start_time = std::chrono::steady_clock::now();

    while (running.load()) {
      size_t stepped = step_fn();
      size_t count = track_count_fn();
      if (stepped > 0 && count > 0) {
        ++frames_captured;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(20));

      const double elapsed =
          std::chrono::duration<double>(std::chrono::steady_clock::now() - start_time).count();
      if (ShouldStop(options, count, frames_captured, elapsed)) {
        break;
      }
    }

    cv::Mat frame = render_fn();
    if (!WriteSnapshotImage(options.output_path, frame)) {
      return 1;
    }
    std::cout << "[SimpleViewer] Saved snapshot to " << options.output_path << " ("
              << track_count_fn() << " sensors rendered)\n";
    return 0;
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_SNAPSHOT_RUNNER_H_
