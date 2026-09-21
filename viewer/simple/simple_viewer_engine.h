// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Minimalist 2D pitch visualizer orchestration engine and lifecycle management.

#ifndef KINEXON_SIMPLE_VIEWER_ENGINE_H_
#define KINEXON_SIMPLE_VIEWER_ENGINE_H_

#include <atomic>
#include <chrono>
#include <format>
#include <iostream>
#include <memory>
#include <mutex>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

#include "pitch_renderer.h"
#include "position.pb.h"
#include "simple_pitch_renderer.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"
#include "stadium_preset.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Simple Viewer Engine
// ============================================================================

/// \brief Encapsulates ZeroMQ stream consumption, track state, and frame rendering.
class SimpleViewerEngine {
 public:
  explicit SimpleViewerEngine(SimpleViewConfig config = SimpleViewConfig())
      : config_(std::move(config)),
        sub_(config_.endpoint),
        pitch_renderer_(CreatePitchRendererFromFlag(config_.stadium_flag)) {}

  SimpleViewerEngine(SimpleViewConfig config, std::unique_ptr<IPitchRenderer> pitch_renderer)
      : config_(std::move(config)),
        sub_(config_.endpoint),
        pitch_renderer_(std::move(pitch_renderer)) {
    if (!pitch_renderer_) {
      pitch_renderer_ = CreatePitchRendererFromFlag(config_.stadium_flag);
    }
  }

  /// \brief Replaces the active stadium pitch renderer strategy.
  void SetPitchRenderer(std::unique_ptr<IPitchRenderer> pitch_renderer) {
    if (pitch_renderer) {
      std::lock_guard<std::mutex> lock(mutex_);
      pitch_renderer_ = std::move(pitch_renderer);
    }
  }

  /// \brief Const accessor to the active IPitchRenderer strategy.
  [[nodiscard]] const IPitchRenderer& PitchRenderer() const { return *pitch_renderer_; }

  /// \brief Drains all queued telemetry packets from ZeroMQ non-blocking.
  /// \return Number of packets processed during this step.
  size_t Step() {
    size_t count = 0;
    while (sub_.Recv(msg_, zmq::recv_flags::dontwait)) {
      std::lock_guard<std::mutex> lock(mutex_);
      tracks_[msg_.sensorid()].Update(msg_);
      ++count;
    }
    return count;
  }

  /// \brief Returns atomic snapshot of current rendering toggles.
  [[nodiscard]] SimplePitchRenderer::RenderOptions GetRenderOptions() const noexcept {
    return {show_trails_.load(), paused_.load(), show_chevrons_.load()};
  }

  /// \brief Renders all visual layers (pitch, trails, athletes, HUD) to canvas.
  void Render(cv::Mat& canvas) const {
    std::lock_guard<std::mutex> lock(mutex_);
    SimplePitchRenderer::Render(canvas, config_, tracks_, *pitch_renderer_, GetRenderOptions());
  }

  /// \brief Allocates an uninitialized canvas sized according to configured pitch geometry.
  cv::Mat CreateCanvas() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return cv::Mat(config_.canvas_height_px, config_.canvas_width_px, CV_8UC3);
  }

  /// \brief Generates a fully rendered off-screen canvas with all visual layers.
  cv::Mat RenderFrame() const noexcept {
    cv::Mat canvas = CreateCanvas();
    Render(canvas);
    return canvas;
  }

  /// \brief Returns the number of currently tracked athletes.
  size_t TrackCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tracks_.size();
  }

  /// \brief Clears all historical sensor tracking state.
  void ClearTracks() {
    std::lock_guard<std::mutex> lock(mutex_);
    tracks_.clear();
  }

  /// \brief Queries whether simulation playback is paused.
  [[nodiscard]] bool IsPaused() const noexcept { return paused_.load(); }
  void SetPaused(bool paused) noexcept { paused_.store(paused); }
  void TogglePause() noexcept { paused_.store(!paused_.load()); }

  /// \brief Queries whether motion trails are visible.
  [[nodiscard]] bool ShowTrails() const noexcept { return show_trails_.load(); }
  void SetShowTrails(bool show) noexcept { show_trails_.store(show); }
  void ToggleTrails() noexcept { show_trails_.store(!show_trails_.load()); }

  /// \brief Queries whether velocity orientation chevrons are visible.
  [[nodiscard]] bool ShowChevrons() const noexcept { return show_chevrons_.load(); }
  void SetShowChevrons(bool show) noexcept { show_chevrons_.store(show); }
  void ToggleChevrons() noexcept { show_chevrons_.store(!show_chevrons_.load()); }

  /// \brief Queries whether the interactive window loop has completed setup.
  [[nodiscard]] bool IsInteractiveReady() const noexcept { return interactive_ready_.load(); }

  /// \brief Returns the filesystem path of the most recently saved interactive snapshot.
  [[nodiscard]] const std::string& LastSnapshotPath() const noexcept { return last_snapshot_path_; }

  /// \brief Resolves destination filepath for snapshot capture.
  std::string ResolveSnapshotPath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.snapshot_path.empty()) {
      return config_.snapshot_path;
    }
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    return std::format("snapshot_{}.png", ms);
  }

  /// \brief Saves an interactive snapshot to disk immediately.
  std::string SaveInteractiveSnapshot() {
    const std::string path = ResolveSnapshotPath();
    const cv::Mat frame = RenderFrame();
    cv::imwrite(path, frame);
    last_snapshot_path_ = path;
    std::cout << "[SimpleViewer] Interactive snapshot saved to " << path << "\n";
    return path;
  }

  /// \brief Dynamically switches active pitch renderer and adjusts field bounds.
  void SwitchPitch(StadiumType type) {
    std::lock_guard<std::mutex> lock(mutex_);
    switch (type) {
      case StadiumType::kFifa:
        config_.SetFifa();
        break;
      case StadiumType::kNba:
        config_.SetNba();
        break;
      case StadiumType::kStandard:
      case StadiumType::kCustom:
      default:
        config_.SetStandard();
        break;
    }
    pitch_renderer_ = CreatePitchRenderer(type);
  }

  /// \brief String-flag overload for dynamic pitch switching.
  void SwitchPitch(const std::string& flag) {
    if (flag == "--fifa" || flag == "fifa" || flag == "--fifa-regulation") {
      SwitchPitch(StadiumType::kFifa);
    } else if (flag == "--nba" || flag == "nba" || flag == "--nba-court" ||
               flag == "--basketball") {
      SwitchPitch(StadiumType::kNba);
    } else {
      SwitchPitch(StadiumType::kStandard);
    }
  }

  /// \brief Snapshot of active window geometry, title, and streaming endpoint.
  struct WindowState {
    int width{0};
    int height{0};
    std::string title;
    std::string endpoint;
    float length_m{0.0f};
    float width_m{0.0f};
  };

  /// \brief Thread-safe snapshot of display dimensions and window configuration.
  [[nodiscard]] WindowState GetWindowState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {config_.canvas_width_px, config_.canvas_height_px, config_.window_title,
            config_.endpoint,        config_.field_length_m,   config_.field_width_m};
  }

  /// \brief Automatically dispatches to snapshot or interactive GUI mode with signal handling.
  int Run() {
    ScopedEngineRun guard(this);
    return (!config_.snapshot_path.empty()) ? RunSnapshot() : RunInteractive();
  }

  /// \brief Processes user keyboard input in interactive GUI mode.
  /// \return True if an exit key was pressed and the loop was signaled to stop.
  bool ProcessKey(int key) {
    if (key < 0) {
      return false;
    }
    switch (key & 0xFF) {
      case 27:
      case 'q':
      case 'Q':
        running_ = false;
        return true;
      case ' ':
        TogglePause();
        return false;
      case 't':
      case 'T':
        ToggleTrails();
        return false;
      case 'c':
      case 'C':
        ToggleChevrons();
        return false;
      case '1':
        SwitchPitch(StadiumType::kStandard);
        return false;
      case '2':
        SwitchPitch(StadiumType::kFifa);
        return false;
      case '3':
        SwitchPitch(StadiumType::kNba);
        return false;
      case 's':
      case 'S':
        SaveInteractiveSnapshot();
        return false;
      default:
        return false;
    }
  }

  /// \brief Synchronizes canvas buffer size and window title to match current stadium geometry.
  void EnsureWindowDimensions(const WindowState& ws, const std::string& window_name,
                              cv::Mat& frame) const {
    if (frame.rows != ws.height || frame.cols != ws.width) {
      frame = cv::Mat(ws.height, ws.width, CV_8UC3);
      cv::resizeWindow(window_name, ws.width, ws.height);
      cv::setWindowTitle(window_name, ws.title);
    }
  }

  /// \brief Snapshot of target frame count, capture duration, and output file path.
  struct SnapshotTarget {
    int frames{15};
    float duration_s{0.0f};
    std::string path;
  };

  /// \brief Thread-safe snapshot of configured headless capture parameters.
  [[nodiscard]] SnapshotTarget GetSnapshotTarget() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {config_.snapshot_frames, config_.snapshot_duration_s, config_.snapshot_path};
  }

  /// \brief Runs interactive ~60 FPS OpenCV GUI window until 'Q', 'Esc', or Stop().
  int RunInteractive() {
    const WindowState initial = GetWindowState();
    cv::namedWindow(initial.title, cv::WINDOW_AUTOSIZE);
    const std::string window_name = initial.title;
    cv::Mat frame(initial.height, initial.width, CV_8UC3);

    std::cout << "[SimpleViewer] Listening on " << initial.endpoint << "\n"
              << "[SimpleViewer] Pitch: " << initial.length_m << "x" << initial.width_m
              << "m | Resolution: " << initial.width << "x" << initial.height << "\n"
              << "[SimpleViewer] Hotkeys: [Space] Pause | [C] Chevrons | [T] Trails | [1-3] Pitch "
                 "| [S] Snap | [Q] Quit\n";

    interactive_ready_.store(true);

    while (running_) {
      if (!paused_.load()) {
        Step();
      }
      const WindowState curr = GetWindowState();
      EnsureWindowDimensions(curr, window_name, frame);
      Render(frame);
      cv::imshow(window_name, frame);

      ProcessKey(cv::waitKey(16));
    }

    std::cout << "\n[SimpleViewer] Exited cleanly.\n";
    cv::destroyAllWindows();
    interactive_ready_.store(false);
    return 0;
  }

  /// \brief Runs headless off-screen rendering until target frames/duration, saving image.
  int RunSnapshot() {
    const SnapshotTarget target = GetSnapshotTarget();
    if (target.duration_s > 0.0f) {
      std::cout << "[SimpleViewer] Capturing snapshot after " << target.duration_s << "s to "
                << target.path << "...\n";
    } else {
      std::cout << "[SimpleViewer] Capturing " << target.frames << " frames to " << target.path
                << "...\n";
    }

    int frames_captured = 0;
    const auto start_time = std::chrono::steady_clock::now();

    while (running_) {
      if (Step() > 0 && TrackCount() > 0) {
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
    cv::imwrite(target.path, frame);
    std::cout << "[SimpleViewer] Saved snapshot to " << target.path << " (" << TrackCount()
              << " sensors rendered)\n";
    return 0;
  }

  bool ShouldStopSnapshot(int frames_captured, double elapsed) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (config_.snapshot_duration_s > 0.0f) {
      if (tracks_.empty() && elapsed > 10.0) {
        return true;
      }
      return elapsed >= config_.snapshot_duration_s;
    }
    if (frames_captured >= config_.snapshot_frames) {
      return true;
    }
    return tracks_.empty() && elapsed > 5.0;
  }

  /// \brief Asynchronously signals the viewer loop to stop cleanly.
  void Stop() { running_ = false; }

  /// \brief Checks if the engine loop is running.
  bool IsRunning() const { return running_.load(); }

  SimpleViewConfig Config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
  }
  const std::unordered_map<uint64_t, SimpleSensorTrack>& Tracks() const { return tracks_; }
  ZmqSubscriber& RawSubscriber() { return sub_; }

 private:
  mutable std::mutex mutex_;
  SimpleViewConfig config_;
  ZmqSubscriber sub_;
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks_;
  std::unique_ptr<IPitchRenderer> pitch_renderer_;
  Position msg_;
  std::atomic<bool> running_{false};
  std::atomic<bool> interactive_ready_{false};
  std::atomic<bool> paused_{false};
  std::atomic<bool> show_trails_{true};
  std::atomic<bool> show_chevrons_{true};
  std::string last_snapshot_path_;
  friend class kinexon::ScopedEngineRun<SimpleViewerEngine>;
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_VIEWER_ENGINE_H_
