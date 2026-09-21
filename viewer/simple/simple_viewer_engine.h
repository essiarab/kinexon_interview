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
      tracks_[msg_.sensorid()].Update(msg_);
      ++count;
    }
    return count;
  }

  /// \brief Renders all visual layers (pitch, trails, athletes, HUD) to canvas.
  void Render(cv::Mat& canvas) const {
    SimplePitchRenderer::Render(canvas, config_, tracks_, *pitch_renderer_, show_trails_, paused_,
                                show_chevrons_);
  }

  /// \brief Allocates an uninitialized canvas sized according to configured pitch geometry.
  cv::Mat CreateCanvas() const {
    return cv::Mat(config_.canvas_height_px, config_.canvas_width_px, CV_8UC3);
  }

  /// \brief Generates a fully rendered off-screen canvas with all visual layers.
  cv::Mat RenderFrame() const noexcept {
    cv::Mat canvas = CreateCanvas();
    Render(canvas);
    return canvas;
  }

  /// \brief Returns the number of currently tracked athletes.
  size_t TrackCount() const { return tracks_.size(); }

  /// \brief Clears all historical sensor tracking state.
  void ClearTracks() { tracks_.clear(); }

  /// \brief Queries whether simulation playback is paused.
  [[nodiscard]] bool IsPaused() const noexcept { return paused_; }
  void SetPaused(bool paused) noexcept { paused_ = paused; }
  void TogglePause() noexcept { paused_ = !paused_; }

  /// \brief Queries whether motion trails are visible.
  [[nodiscard]] bool ShowTrails() const noexcept { return show_trails_; }
  void SetShowTrails(bool show) noexcept { show_trails_ = show; }
  void ToggleTrails() noexcept { show_trails_ = !show_trails_; }

  /// \brief Queries whether velocity orientation chevrons are visible.
  [[nodiscard]] bool ShowChevrons() const noexcept { return show_chevrons_; }
  void SetShowChevrons(bool show) noexcept { show_chevrons_ = show; }
  void ToggleChevrons() noexcept { show_chevrons_ = !show_chevrons_; }

  /// \brief Returns the filesystem path of the most recently saved interactive snapshot.
  [[nodiscard]] const std::string& LastSnapshotPath() const noexcept { return last_snapshot_path_; }

  /// \brief Saves an interactive snapshot to disk immediately.
  std::string SaveInteractiveSnapshot() {
    std::string path = config_.snapshot_path;
    if (path.empty()) {
      auto now = std::chrono::system_clock::now().time_since_epoch();
      auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
      path = std::format("snapshot_{}.png", ms);
    }
    cv::Mat frame = RenderFrame();
    cv::imwrite(path, frame);
    last_snapshot_path_ = path;
    std::cout << "[SimpleViewer] Interactive snapshot saved to " << path << "\n";
    return path;
  }

  /// \brief Dynamically switches active pitch renderer and adjusts field bounds.
  void SwitchPitch(StadiumType type) {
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
    key = key & 0xFF;
    if (key == 27 || key == 'q' || key == 'Q') {
      running_ = false;
      return true;
    }
    if (key == ' ') {
      TogglePause();
      return false;
    }
    if (key == 't' || key == 'T') {
      ToggleTrails();
      return false;
    }
    if (key == 'c' || key == 'C') {
      ToggleChevrons();
      return false;
    }
    if (key == '1') {
      SwitchPitch(StadiumType::kStandard);
      return false;
    }
    if (key == '2') {
      SwitchPitch(StadiumType::kFifa);
      return false;
    }
    if (key == '3') {
      SwitchPitch(StadiumType::kNba);
      return false;
    }
    if (key == 's' || key == 'S') {
      SaveInteractiveSnapshot();
      return false;
    }
    return false;
  }

  /// \brief Runs interactive ~60 FPS OpenCV GUI window until 'Q', 'Esc', or Stop().
  int RunInteractive() {
    cv::namedWindow(config_.window_title, cv::WINDOW_AUTOSIZE);
    const std::string window_name = config_.window_title;
    cv::Mat frame = CreateCanvas();

    std::cout << "[SimpleViewer] Listening on " << config_.endpoint << "\n"
              << "[SimpleViewer] Pitch: " << config_.field_length_m << "x" << config_.field_width_m
              << "m | Resolution: " << config_.canvas_width_px << "x" << config_.canvas_height_px
              << "\n"
              << "[SimpleViewer] Hotkeys: [Space] Pause | [C] Chevrons | [T] Trails | [1-3] Pitch "
                 "| [S] Snap | [Q] Quit\n";

    while (running_) {
      if (!paused_) {
        Step();
      }
      if (frame.rows != config_.canvas_height_px || frame.cols != config_.canvas_width_px) {
        frame = CreateCanvas();
        cv::resizeWindow(window_name, config_.canvas_width_px, config_.canvas_height_px);
        cv::setWindowTitle(window_name, config_.window_title);
      }
      Render(frame);
      cv::imshow(window_name, frame);

      ProcessKey(cv::waitKey(16));
    }

    std::cout << "\n[SimpleViewer] Exited cleanly.\n";
    cv::destroyAllWindows();
    return 0;
  }

  /// \brief Runs headless off-screen rendering until target frames/duration, saving image.
  int RunSnapshot() {
    if (config_.snapshot_duration_s > 0.0f) {
      std::cout << "[SimpleViewer] Capturing snapshot after " << config_.snapshot_duration_s
                << "s to " << config_.snapshot_path << "...\n";
    } else {
      std::cout << "[SimpleViewer] Capturing " << config_.snapshot_frames << " frames to "
                << config_.snapshot_path << "...\n";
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
              << tracks_.size() << " sensors rendered)\n";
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
  std::unique_ptr<IPitchRenderer> pitch_renderer_;
  Position msg_;
  std::atomic<bool> running_{false};
  bool paused_{false};
  bool show_trails_{true};
  bool show_chevrons_{true};
  std::string last_snapshot_path_;
  friend class kinexon::ScopedEngineRun<SimpleViewerEngine>;
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_VIEWER_ENGINE_H_
