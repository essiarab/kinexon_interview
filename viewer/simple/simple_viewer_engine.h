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

#include "input_controller.h"
#include "pitch_renderer.h"
#include "position.pb.h"
#include "simple_pitch_renderer.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"
#include "snapshot_runner.h"
#include "stadium_preset.h"
#include "track_manager.h"
#include "util/scoped_engine_run.h"
#include "viewer_window.h"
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
        sub_(config_.Endpoint()),
        pitch_renderer_(CreatePitchRendererFromFlag(config_.StadiumFlag())) {}

  SimpleViewerEngine(SimpleViewConfig config, std::unique_ptr<IPitchRenderer> pitch_renderer)
      : config_(std::move(config)),
        sub_(config_.Endpoint()),
        pitch_renderer_(std::move(pitch_renderer)) {
    if (!pitch_renderer_) {
      pitch_renderer_ = CreatePitchRendererFromFlag(config_.StadiumFlag());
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
  size_t Step() { return track_manager_.Drain(sub_); }

  /// \brief Returns atomic snapshot of current rendering toggles.
  [[nodiscard]] SimplePitchRenderer::RenderOptions GetRenderOptions() const noexcept {
    return {show_trails_.load(), paused_.load(), show_chevrons_.load()};
  }

  /// \brief Renders all visual layers (pitch, trails, athletes, HUD) to canvas.
  void Render(cv::Mat& canvas) const {
    std::lock_guard<std::mutex> lock(mutex_);
    track_manager_.WithTracks([&](const auto& tracks) {
      SimplePitchRenderer::Render(canvas, config_, tracks, *pitch_renderer_, GetRenderOptions());
    });
  }

  /// \brief Allocates an uninitialized canvas sized according to configured pitch geometry.
  cv::Mat CreateCanvas() const {
    std::lock_guard<std::mutex> lock(mutex_);
    // cv::Mat(rows, cols, type) is explicit, so the suggested braced-init-list does not compile.
    // NOLINTNEXTLINE(modernize-return-braced-init-list)
    return cv::Mat(config_.CanvasHeightPx(), config_.CanvasWidthPx(), CV_8UC3);
  }

  /// \brief Generates a fully rendered off-screen canvas with all visual layers.
  cv::Mat RenderFrame() const {
    cv::Mat canvas = CreateCanvas();
    Render(canvas);
    return canvas;
  }

  /// \brief Returns the number of currently tracked athletes.
  [[nodiscard]] size_t TrackCount() const { return track_manager_.Count(); }

  /// \brief Clears all historical sensor tracking state.
  void ClearTracks() { track_manager_.Clear(); }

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
    if (!config_.SnapshotPath().empty()) {
      return config_.SnapshotPath();
    }
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    return std::format("snapshot_{}.png", ms);
  }

  /// \brief Saves an interactive snapshot to disk immediately.
  /// \return The written path, or an empty string if the image could not be saved.
  std::string SaveInteractiveSnapshot() {
    std::string path = ResolveSnapshotPath();
    const cv::Mat frame = RenderFrame();
    if (!WriteSnapshotImage(path, frame)) {
      return {};
    }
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
      case StadiumType::kCustom:
        // Restore the dimensions the viewer was launched with rather than discarding them.
        config_.SetDimensions(initial_length_m_, initial_width_m_);
        break;
      case StadiumType::kStandard:
      default:
        config_.SetStandard();
        break;
    }
    pitch_renderer_ = CreatePitchRendererFromFlag(config_.StadiumFlag());
    std::cout << "[SimpleViewer] Switched stadium to: " << config_.StadiumName() << " ("
              << config_.CanvasWidthPx() << "x" << config_.CanvasHeightPx() << ")\n";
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
    return {config_.CanvasWidthPx(), config_.CanvasHeightPx(), config_.WindowTitle(),
            config_.Endpoint(),      config_.FieldLengthM(),   config_.FieldWidthM()};
  }

  /// \brief Automatically dispatches to snapshot or interactive GUI mode with signal handling.
  int Run() {
    ScopedEngineRun guard(this);
    return (!config_.SnapshotPath().empty()) ? RunSnapshot() : RunInteractive();
  }

  /// \brief Processes user keyboard input in interactive GUI mode.
  /// \return True if an exit key was pressed and the loop was signaled to stop.
  bool ProcessKey(int key) {
    const ViewerAction action = InputController::Translate(key);
    switch (action) {
      case ViewerAction::kQuit:
        running_ = false;
        return true;
      case ViewerAction::kTogglePause:
        TogglePause();
        std::cout << "[SimpleViewer] Simulation " << (paused_.load() ? "PAUSED" : "RESUMED")
                  << "\n";
        return false;
      case ViewerAction::kToggleTrails:
        ToggleTrails();
        std::cout << "[SimpleViewer] Motion trails " << (show_trails_.load() ? "ON" : "OFF")
                  << "\n";
        return false;
      case ViewerAction::kToggleChevrons:
        ToggleChevrons();
        std::cout << "[SimpleViewer] Chevrons " << (show_chevrons_.load() ? "ON" : "OFF") << "\n";
        return false;
      case ViewerAction::kSwitchPitchStandard:
        SwitchPitch(StadiumType::kStandard);
        return false;
      case ViewerAction::kSwitchPitchFifa:
        SwitchPitch(StadiumType::kFifa);
        return false;
      case ViewerAction::kSwitchPitchNba:
        SwitchPitch(StadiumType::kNba);
        return false;
      case ViewerAction::kSaveSnapshot:
        SaveInteractiveSnapshot();
        return false;
      case ViewerAction::kNone:
      default:
        return false;
    }
  }

  /// \brief Synchronizes canvas buffer size and window title to match current stadium geometry.
  static void EnsureWindowDimensions(const WindowState& ws, const std::string& window_name,
                                     cv::Mat& frame) {
    ViewerWindow::EnsureDimensions({ws.width, ws.height, ws.title}, window_name, frame);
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
    return {config_.SnapshotFrames(), config_.SnapshotDurationS(), config_.SnapshotPath()};
  }

  /// \brief Runs interactive ~60 FPS OpenCV GUI window until 'Q', 'Esc', or Stop().
  int RunInteractive() {
    const WindowState initial = GetWindowState();
    ViewerWindow window;
    window.Open({initial.width, initial.height, initial.title});

    std::cout << "[SimpleViewer] Listening on " << initial.endpoint << "\n"
              << "[SimpleViewer] Pitch: " << initial.length_m << "x" << initial.width_m
              << "m | Resolution: " << initial.width << "x" << initial.height << "\n"
              << "[SimpleViewer] Hotkeys: [Space] Pause | [C] Chevrons | [T] Trails | [1/P] Std "
                 "[2/F] FIFA [3/N] NBA | [S] Snap | [Q] Quit\n";

    interactive_ready_.store(true);

    while (running_) {
      if (!paused_.load()) {
        Step();
      }
      const WindowState curr = GetWindowState();
      window.Synchronize({curr.width, curr.height, curr.title});
      Render(window.FrameBuffer());
      window.Show(window.FrameBuffer());

      ProcessKey(ViewerWindow::WaitKey(16));
    }

    std::cout << "\n[SimpleViewer] Exited cleanly.\n";
    window.Close();
    interactive_ready_.store(false);
    return 0;
  }

  /// \brief Runs headless off-screen rendering until target frames/duration, saving image.
  int RunSnapshot() {
    const SnapshotTarget target = GetSnapshotTarget();
    SnapshotOptions options{target.path, target.frames, target.duration_s};
    return SnapshotRunner::Run(
        options, running_, [this]() { return Step(); }, [this]() { return RenderFrame(); },
        [this]() { return TrackCount(); });
  }

  /// \brief Evaluates stopping criteria for headless snapshot capture.
  bool ShouldStopSnapshot(int frames_captured, double elapsed) const {
    std::lock_guard<std::mutex> lock(mutex_);
    SnapshotOptions options{config_.SnapshotPath(), config_.SnapshotFrames(),
                            config_.SnapshotDurationS()};
    return SnapshotRunner::ShouldStop(options, track_manager_.Count(), frames_captured, elapsed);
  }

  /// \brief Asynchronously signals the viewer loop to stop cleanly.
  void Stop() { running_ = false; }

  /// \brief Checks if the engine loop is running.
  [[nodiscard]] bool IsRunning() const { return running_.load(); }

  [[nodiscard]] SimpleViewConfig Config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
  }
  /// \brief Thread-safe snapshot copy of all active sensor tracks.
  [[nodiscard]] std::unordered_map<uint64_t, SimpleSensorTrack> Tracks() const {
    return track_manager_.Snapshot();
  }
  [[nodiscard]] const TrackManager& GetTrackManager() const noexcept { return track_manager_; }
  TrackManager& GetTrackManager() noexcept { return track_manager_; }

  ZmqSubscriber& RawSubscriber() { return sub_; }

 private:
  mutable std::mutex mutex_;
  SimpleViewConfig config_;
  float initial_length_m_{config_.FieldLengthM()};
  float initial_width_m_{config_.FieldWidthM()};
  ZmqSubscriber sub_;
  TrackManager track_manager_;
  std::unique_ptr<IPitchRenderer> pitch_renderer_;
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
