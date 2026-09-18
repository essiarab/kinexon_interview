// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Minimalist 2D pitch visualizer orchestration engine and lifecycle management.

#ifndef KINEXON_SIMPLE_VIEWER_ENGINE_H_
#define KINEXON_SIMPLE_VIEWER_ENGINE_H_

#include <atomic>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

#include "position.pb.h"
#include "simple_pitch_renderer.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {
namespace simple_viewer {

/// \brief Validates if a snapshot file path is safe against path traversal attacks.
/// \param path_str File path to validate.
/// \return True if the path resolves within allowed directories (current working directory or temp
/// directory).
inline bool IsSnapshotPathSafe(const std::string& path_str) {
  if (path_str.empty()) {
    return false;
  }
  try {
    std::filesystem::path user_path(path_str);
    std::filesystem::path abs_path = std::filesystem::absolute(user_path);
    std::filesystem::path canonical_path = std::filesystem::weakly_canonical(abs_path);

    std::filesystem::path cwd = std::filesystem::weakly_canonical(std::filesystem::current_path());
    std::filesystem::path tmp =
        std::filesystem::weakly_canonical(std::filesystem::temp_directory_path());

    auto is_subpath = [](const std::filesystem::path& child, const std::filesystem::path& base) {
      auto [a, b] = std::mismatch(base.begin(), base.end(), child.begin(), child.end());
      return a == base.end();
    };

    if (is_subpath(canonical_path, cwd) || is_subpath(canonical_path, tmp)) {
      return true;
    }
  } catch (const std::exception&) {
    return false;
  }
  return false;
}

/// \brief Encapsulates ZeroMQ stream consumption, track state, and frame rendering.
class SimpleViewerEngine {
 public:
  explicit SimpleViewerEngine(SimpleViewConfig config = SimpleViewConfig())
      : config_(std::move(config)), sub_(config_.endpoint) {}

  /// \brief Drains all queued telemetry packets from ZeroMQ non-blocking.
  /// \return Number of packets processed during this step.
  size_t Step() {
    size_t count = 0;
    while (sub_.Recv(msg_, zmq::recv_flags::dontwait)) {
      tracks_[msg_.sensorid()].Update(msg_);
      ++count;
    }
    return count;
  }

  /// \brief Renders all visual layers (pitch, trails, athletes, HUD) to canvas.
  void Render(cv::Mat& canvas) const { SimplePitchRenderer::Render(canvas, config_, tracks_); }

  /// \brief Allocates an uninitialized canvas sized according to configured pitch geometry.
  cv::Mat CreateCanvas() const {
    return cv::Mat(config_.canvas_height_px, config_.canvas_width_px, CV_8UC3);
  }

  /// \brief Generates a fully rendered off-screen canvas with all visual layers.
  cv::Mat RenderFrame() const {
    cv::Mat canvas = CreateCanvas();
    Render(canvas);
    return canvas;
  }

  /// \brief Returns the number of currently tracked athletes.
  size_t TrackCount() const { return tracks_.size(); }

  /// \brief Clears all historical sensor tracking state.
  void ClearTracks() { tracks_.clear(); }

  /// \brief Automatically dispatches to snapshot or interactive GUI mode with signal handling.
  int Run() {
    ScopedEngineRun guard(this);
    return (!config_.snapshot_path.empty()) ? RunSnapshot() : RunInteractive();
  }

  /// \brief Processes user keyboard input in interactive GUI mode.
  /// \return True if an exit key was pressed and the loop was signaled to stop.
  bool ProcessKey(int key) {
    if (key == 27 || key == 'q' || key == 'Q') {
      running_ = false;
      return true;
    }
    return false;
  }

  /// \brief Runs interactive ~60 FPS OpenCV GUI window until 'Q', 'Esc', or Stop().
  int RunInteractive() {
    cv::namedWindow(config_.window_title, cv::WINDOW_AUTOSIZE);
    cv::Mat frame = CreateCanvas();

    std::cout << "[SimpleViewer] Listening on " << config_.endpoint << "\n"
              << "[SimpleViewer] Pitch: " << config_.field_length_m << "x" << config_.field_width_m
              << "m | Resolution: " << config_.canvas_width_px << "x" << config_.canvas_height_px
              << std::endl;

    while (running_) {
      Step();
      Render(frame);
      cv::imshow(config_.window_title, frame);

      ProcessKey(cv::waitKey(16));
    }

    std::cout << "\n[SimpleViewer] Exited cleanly.\n";
    cv::destroyAllWindows();
    return 0;
  }

  /// \brief Runs headless off-screen rendering until target frames/duration, saving image.
  int RunSnapshot() {
    if (!IsSnapshotPathSafe(config_.snapshot_path)) {
      std::cerr << "[SimpleViewer] Error: Snapshot path '" << config_.snapshot_path
                << "' is outside allowed directories or contains path traversal." << std::endl;
      return 1;
    }

    if (config_.snapshot_duration_s > 0.0f) {
      std::cout << "[SimpleViewer] Capturing snapshot after " << config_.snapshot_duration_s
                << "s to " << config_.snapshot_path << "..." << std::endl;
    } else {
      std::cout << "[SimpleViewer] Capturing " << config_.snapshot_frames << " frames to "
                << config_.snapshot_path << "..." << std::endl;
    }

    int frames_captured = 0;
    const auto start_time = std::chrono::steady_clock::now();

    while (running_) {
      if (Step() > 0 && !tracks_.empty()) {
        ++frames_captured;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(20));

      const double elapsed =
          std::chrono::duration<double>(std::chrono::steady_clock::now() - start_time).count();
      if (ShouldStopSnapshot(frames_captured, elapsed)) {
        break;
      }
    }

    cv::Mat frame = RenderFrame();
    cv::imwrite(config_.snapshot_path, frame);
    std::cout << "[SimpleViewer] Saved snapshot to " << config_.snapshot_path << " ("
              << tracks_.size() << " sensors rendered)" << std::endl;
    return 0;
  }

  bool ShouldStopSnapshot(int frames_captured, double elapsed) const {
    if (config_.snapshot_duration_s > 0.0f) {
      if (tracks_.empty() && elapsed > 10.0)
        return true;
      return elapsed >= config_.snapshot_duration_s;
    }
    if (frames_captured >= config_.snapshot_frames)
      return true;
    return tracks_.empty() && elapsed > 5.0;
  }

  /// \brief Asynchronously signals the viewer loop to stop cleanly.
  void Stop() { running_ = false; }

  /// \brief Checks if the engine loop is running.
  bool IsRunning() const { return running_.load(); }

  const SimpleViewConfig& Config() const { return config_; }
  const std::unordered_map<uint64_t, SimpleSensorTrack>& Tracks() const { return tracks_; }
  ZmqSubscriber& RawSubscriber() { return sub_; }

 private:
  SimpleViewConfig config_;
  ZmqSubscriber sub_;
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks_;
  Position msg_;
  std::atomic<bool> running_{false};
  friend class kinexon::ScopedEngineRun<SimpleViewerEngine>;
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_VIEWER_ENGINE_H_
