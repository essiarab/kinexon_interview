// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimpleViewerEngine packet ingestion, rendering, snapshotting, and lifecycle.

#include "simple_viewer_engine.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <functional>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <unordered_map>

#include "nba.h"
#include "position.pb.h"
#include "simple_view_config.h"
#include "stadium_preset.h"
#include "zmq/zmq_publisher.h"

namespace kinexon {
namespace simple_viewer {
namespace {

/// \brief Runs viewer.Run() on the calling thread while `control` drives it from a helper thread.
///
/// HighGUI calls must stay on the thread that owns the GUI. The Qt backend (used by Ubuntu's
/// libopencv) forwards window calls made on other threads to the GUI thread with a blocking queued
/// connection, so running Run() on a worker while the main thread busy-waits deadlocks forever.
/// The helper thread only touches thread-safe engine controls and always stops the engine, even
/// if the interactive window never becomes ready.
void RunInteractiveWithController(SimpleViewerEngine& viewer,
                                  const std::function<void()>& control) {
  std::atomic<bool> run_finished{false};
  std::thread controller([&]() {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!viewer.IsInteractiveReady() && !run_finished.load() &&
           std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (viewer.IsInteractiveReady()) {
      control();
    } else {
      ADD_FAILURE() << "Interactive viewer never became ready";
    }
    viewer.Stop();
  });

  try {
    viewer.Run();
  } catch (const std::exception& e) {
    ADD_FAILURE() << "viewer.Run() threw: " << e.what();
  }
  run_finished.store(true);
  controller.join();
}

TEST(SimpleViewerEngineTest, StepIngestsPacketsFromZmq) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_step_test.ipc";
  ZmqPublisher pub(endpoint);

  SimpleViewConfig config;
  config.SetEndpoint(endpoint);
  SimpleViewerEngine viewer(config);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position msg;
  msg.set_sensorid(5);
  msg.set_timestamp_ms(1720000000ULL);
  auto* p = msg.mutable_position_m();
  p->set_x_m(45.0f);
  p->set_y_m(55.0f);
  p->set_z_m(1.5f);
  pub.Send(msg);

  std::this_thread::sleep_for(std::chrono::milliseconds(20));

  size_t processed = viewer.Step();
  EXPECT_EQ(processed, 1ULL);
  ASSERT_EQ(viewer.Tracks().count(5), 1ULL);
  EXPECT_EQ(viewer.Tracks().at(5).SensorId(), 5ULL);
  EXPECT_FLOAT_EQ(viewer.Tracks().at(5).X(), 45.0f);
  EXPECT_FLOAT_EQ(viewer.Tracks().at(5).Y(), 55.0f);
}

TEST(SimpleViewerEngineTest, StepDrainsMultipleBatchedPackets) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_batch_test.ipc";
  ZmqPublisher pub(endpoint);

  SimpleViewConfig config;
  config.SetEndpoint(endpoint);
  SimpleViewerEngine viewer(config);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  for (uint64_t i = 1; i <= 5; ++i) {
    Position msg;
    msg.set_sensorid(i);
    msg.set_timestamp_ms(1720000000ULL);
    auto* p = msg.mutable_position_m();
    p->set_x_m(static_cast<float>(i * 10));
    p->set_y_m(static_cast<float>(i * 10));
    p->set_z_m(1.5f);
    pub.Send(msg);
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(30));

  size_t processed = viewer.Step();
  EXPECT_EQ(processed, 5ULL);
  EXPECT_EQ(viewer.Tracks().size(), 5ULL);
}

TEST(SimpleViewerEngineTest, RenderDrawsFullLayeredComposition) {
  SimpleViewConfig config;
  SimpleViewerEngine viewer(config);

  cv::Mat canvas = viewer.CreateCanvas();
  viewer.Render(canvas);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

TEST(SimpleViewerEngineTest, EngineLifecycleCanBeStopped) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_lifecycle_test.ipc";
  SimpleViewConfig config;
  config.SetEndpoint(endpoint);
  SimpleViewerEngine viewer(config);
  EXPECT_FALSE(viewer.IsRunning());

  RunInteractiveWithController(viewer, [&]() {
    EXPECT_TRUE(viewer.IsRunning());
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  });

  EXPECT_FALSE(viewer.IsRunning());
}

TEST(SimpleViewerEngineTest, RunSnapshotGeneratesImageFileOnDisk) {
  const std::string test_image_path = "/tmp/kinexon_viewer_snap_test.png";
  SimpleViewConfig config;
  config.SetSnapshotPath(test_image_path);
  config.SetSnapshotFrames(1);

  SimpleViewerEngine viewer(config);
  int ret = viewer.Run();
  EXPECT_EQ(ret, 0);

  cv::Mat loaded = cv::imread(test_image_path);
  EXPECT_FALSE(loaded.empty());
  EXPECT_EQ(loaded.cols, config.CanvasWidthPx());
  EXPECT_EQ(loaded.rows, config.CanvasHeightPx());

  std::remove(test_image_path.c_str());
}

TEST(SimpleViewerEngineTest, RunSnapshotWithDurationAndTelemetry) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_snap_dur_test.ipc";
  ZmqPublisher pub(endpoint);

  const std::string test_image_path = "/tmp/kinexon_viewer_snap_dur_test.png";
  SimpleViewConfig config;
  config.SetEndpoint(endpoint);
  config.SetSnapshotPath(test_image_path);
  config.SetSnapshotDurationS(0.05f);

  SimpleViewerEngine viewer(config);

  std::thread streamer([&]() {
    for (int i = 0; i < 5; ++i) {
      Position msg;
      msg.set_sensorid(1);
      msg.set_timestamp_ms(1000 + i * 20);
      auto* p = msg.mutable_position_m();
      p->set_x_m(20.0f + static_cast<float>(i));
      p->set_y_m(30.0f);
      p->set_z_m(1.5f);
      pub.Send(msg);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
  });

  int ret = viewer.Run();
  streamer.join();
  EXPECT_EQ(ret, 0);

  cv::Mat loaded = cv::imread(test_image_path);
  EXPECT_FALSE(loaded.empty());
  std::remove(test_image_path.c_str());
}

TEST(SimpleViewerEngineTest, ShouldStopSnapshotEvaluatesLimitsCorrectly) {
  SimpleViewConfig config_frames;
  config_frames.SetSnapshotFrames(5);
  config_frames.SetSnapshotDurationS(0.0f);
  SimpleViewerEngine engine_frames(config_frames);

  EXPECT_FALSE(engine_frames.ShouldStopSnapshot(4, 1.0));
  EXPECT_TRUE(engine_frames.ShouldStopSnapshot(5, 1.0));
  EXPECT_TRUE(engine_frames.ShouldStopSnapshot(6, 1.0));

  SimpleViewConfig config_dur;
  config_dur.SetSnapshotDurationS(2.0f);
  SimpleViewerEngine engine_dur(config_dur);

  EXPECT_FALSE(engine_dur.ShouldStopSnapshot(100, 1.5));
  EXPECT_TRUE(engine_dur.ShouldStopSnapshot(100, 2.0));
  EXPECT_TRUE(engine_dur.ShouldStopSnapshot(100, 2.5));
}

TEST(SimpleViewerEngineTest, ConfigAndTracksAccessors) {
  SimpleViewConfig config;
  config.SetEndpoint("ipc:///tmp/kinexon_sim_accessors_test.ipc");
  config.SetFifa();
  SimpleViewerEngine viewer(config);

  EXPECT_EQ(viewer.Config().Endpoint(), "ipc:///tmp/kinexon_sim_accessors_test.ipc");
  EXPECT_EQ(viewer.Config().StadiumFlag(), "--fifa");
  EXPECT_TRUE(viewer.Tracks().empty());
  EXPECT_NO_THROW(viewer.RawSubscriber());

  SimpleViewerEngine::WindowState ws = viewer.GetWindowState();
  EXPECT_EQ(ws.width, config.CanvasWidthPx());
  EXPECT_EQ(ws.height, config.CanvasHeightPx());
  EXPECT_FLOAT_EQ(ws.length_m, 105.0f);
  EXPECT_FLOAT_EQ(ws.width_m, 68.0f);

  EXPECT_FALSE(viewer.ResolveSnapshotPath().empty());
  config.SetSnapshotPath("/tmp/explicit_snap.png");
  SimpleViewerEngine viewer_explicit(config);
  EXPECT_EQ(viewer_explicit.ResolveSnapshotPath(), "/tmp/explicit_snap.png");

  SimpleViewerEngine::SnapshotTarget st = viewer_explicit.GetSnapshotTarget();
  EXPECT_EQ(st.frames, 15);
  EXPECT_FLOAT_EQ(st.duration_s, 0.0f);
  EXPECT_EQ(st.path, "/tmp/explicit_snap.png");

  SimplePitchRenderer::RenderOptions ro = viewer.GetRenderOptions();
  EXPECT_TRUE(ro.show_trails);
  EXPECT_FALSE(ro.is_paused);
  EXPECT_TRUE(ro.show_chevrons);

  cv::Mat dummy_frame(10, 10, CV_8UC3);
  viewer.EnsureWindowDimensions(ws, ws.title, dummy_frame);
  EXPECT_EQ(dummy_frame.cols, ws.width);
  EXPECT_EQ(dummy_frame.rows, ws.height);
  // Dimensions match (no-op branch)
  viewer.EnsureWindowDimensions(ws, ws.title, dummy_frame);
}

TEST(SimpleViewerEngineTest, CreateCanvasAndRenderFrame) {
  SimpleViewConfig config;
  SimpleViewerEngine viewer(config);

  cv::Mat canvas = viewer.CreateCanvas();
  EXPECT_EQ(canvas.cols, config.CanvasWidthPx());
  EXPECT_EQ(canvas.rows, config.CanvasHeightPx());
  EXPECT_EQ(canvas.type(), CV_8UC3);

  cv::Mat rendered = viewer.RenderFrame();
  EXPECT_EQ(rendered.cols, config.CanvasWidthPx());
  EXPECT_EQ(rendered.rows, config.CanvasHeightPx());

  cv::Mat gray;
  cv::cvtColor(rendered, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

TEST(SimpleViewerEngineTest, TrackCountAndClearTracks) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_track_count_test.ipc";
  ZmqPublisher pub(endpoint);

  SimpleViewConfig config;
  config.SetEndpoint(endpoint);
  SimpleViewerEngine viewer(config);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position msg;
  msg.set_sensorid(6);
  msg.set_timestamp_ms(1720000000ULL);
  auto* p = msg.mutable_position_m();
  p->set_x_m(30.0f);
  p->set_y_m(40.0f);
  p->set_z_m(1.5f);
  pub.Send(msg);

  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  viewer.Step();

  EXPECT_EQ(viewer.TrackCount(), 1ULL);
  viewer.ClearTracks();
  EXPECT_EQ(viewer.TrackCount(), 0ULL);
  EXPECT_TRUE(viewer.Tracks().empty());
}

TEST(SimpleViewerEngineLifecycleTest, RunInteractiveStepsAndExitsCleanly) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_simple_viewer_interactive_test.ipc";
  SimpleViewConfig config;
  config.SetEndpoint(endpoint);
  SimpleViewerEngine viewer(config);

  EXPECT_FALSE(viewer.IsRunning());
  EXPECT_FALSE(viewer.IsInteractiveReady());

  RunInteractiveWithController(viewer, [&]() {
    EXPECT_TRUE(viewer.IsRunning());
    EXPECT_TRUE(viewer.IsInteractiveReady());

    // Wait to ensure RunInteractive has entered its render loop
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    viewer.SwitchPitch(StadiumType::kFifa);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    viewer.TogglePause();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  });

  EXPECT_FALSE(viewer.IsRunning());
  EXPECT_EQ(viewer.Config().StadiumFlag(), "--fifa");
  EXPECT_TRUE(viewer.IsPaused());
  EXPECT_FALSE(viewer.IsInteractiveReady());
}

TEST(SimpleViewerEngineTest, ProcessKeyHandlesExitKeys) {
  SimpleViewerEngine viewer;
  EXPECT_FALSE(viewer.ProcessKey(-1));
  EXPECT_TRUE(viewer.ProcessKey(27));
  EXPECT_TRUE(viewer.ProcessKey('q'));
  EXPECT_TRUE(viewer.ProcessKey('Q'));
}

TEST(SimpleViewerEngineTest, EngineAcceptsCustomPitchRenderer) {
  SimpleViewConfig config;
  config.SetNba();
  auto custom_renderer = std::make_unique<NbaCourtRenderer>();
  SimpleViewerEngine viewer(config, std::move(custom_renderer));

  EXPECT_EQ(viewer.PitchRenderer().CliFlag(), "--nba");
  EXPECT_NE(viewer.PitchRenderer().Name().find("NBA"), std::string::npos);

  cv::Mat canvas = viewer.RenderFrame();
  EXPECT_FALSE(canvas.empty());
  EXPECT_EQ(canvas.cols, config.CanvasWidthPx());
  EXPECT_EQ(canvas.rows, config.CanvasHeightPx());
}

TEST(SimpleViewerEngineTest, NullPitchRendererFallbackAndMutator) {
  SimpleViewConfig config;
  config.SetFifa();
  SimpleViewerEngine viewer(config, nullptr);
  EXPECT_EQ(viewer.PitchRenderer().CliFlag(), "--fifa");

  viewer.SetPitchRenderer(std::make_unique<NbaCourtRenderer>());
  EXPECT_EQ(viewer.PitchRenderer().CliFlag(), "--nba");

  // Setting nullptr must safely be ignored
  viewer.SetPitchRenderer(nullptr);
  EXPECT_EQ(viewer.PitchRenderer().CliFlag(), "--nba");
}

TEST(SimpleViewerEngineTest, ShouldStopSnapshotBranches) {
  SimpleViewConfig dur_cfg;
  dur_cfg.SetSnapshotDurationS(5.0f);
  dur_cfg.SetSnapshotPath("dummy.png");
  SimpleViewerEngine dur_engine(dur_cfg);

  // Duration mode: empty tracks and elapsed > 10s triggers timeout fallback
  EXPECT_TRUE(dur_engine.ShouldStopSnapshot(0, 11.0));
  // Duration mode: under duration limit
  EXPECT_FALSE(dur_engine.ShouldStopSnapshot(0, 2.0));
  // Duration mode: reaches duration limit
  EXPECT_TRUE(dur_engine.ShouldStopSnapshot(0, 5.0));

  SimpleViewConfig frame_cfg;
  frame_cfg.SetSnapshotDurationS(0.0f);
  frame_cfg.SetSnapshotFrames(10);
  frame_cfg.SetSnapshotPath("dummy.png");
  SimpleViewerEngine frame_engine(frame_cfg);

  // Frame mode: reaches frame limit
  EXPECT_TRUE(frame_engine.ShouldStopSnapshot(10, 1.0));
  // Frame mode: under limit and under 5s timeout
  EXPECT_FALSE(frame_engine.ShouldStopSnapshot(2, 2.0));
  // Frame mode: under limit but exceeds 5s idle timeout
  EXPECT_TRUE(frame_engine.ShouldStopSnapshot(2, 6.0));
}

TEST(SimpleViewerEngineTest, ScopedEngineRunSignalStopsEngine) {
  SimpleViewConfig config;
  config.SetEndpoint("ipc:///tmp/kinexon_view_sig_test.ipc");
  SimpleViewerEngine engine(config);
  {
    ScopedEngineRun guard(&engine);
    EXPECT_TRUE(engine.IsRunning());
    std::raise(SIGINT);
    EXPECT_FALSE(engine.IsRunning());
  }
  EXPECT_FALSE(engine.IsRunning());
}

TEST(SimpleViewerEngineTest, InteractiveHotkeysAndProcessKey) {
  SimpleViewConfig config;
  config.SetEndpoint("ipc:///tmp/kinexon_view_hotkey_test.ipc");
  SimpleViewerEngine engine(config);

  EXPECT_FALSE(engine.IsPaused());
  EXPECT_TRUE(engine.ShowTrails());
  EXPECT_TRUE(engine.ShowChevrons());

  // Negative and unhandled keys
  EXPECT_FALSE(engine.ProcessKey(-1));
  EXPECT_FALSE(engine.ProcessKey('z'));

  // Space toggles pause
  EXPECT_FALSE(engine.ProcessKey(' '));
  EXPECT_TRUE(engine.IsPaused());
  engine.SetPaused(false);
  EXPECT_FALSE(engine.IsPaused());
  engine.TogglePause();
  EXPECT_TRUE(engine.IsPaused());
  engine.TogglePause();
  EXPECT_FALSE(engine.IsPaused());

  // 't' and 'T' toggle trails
  EXPECT_FALSE(engine.ProcessKey('t'));
  EXPECT_FALSE(engine.ShowTrails());
  EXPECT_FALSE(engine.ProcessKey('T'));
  EXPECT_TRUE(engine.ShowTrails());
  engine.SetShowTrails(false);
  EXPECT_FALSE(engine.ShowTrails());
  engine.ToggleTrails();
  EXPECT_TRUE(engine.ShowTrails());

  // 'c' and 'C' toggle velocity orientation chevrons
  EXPECT_FALSE(engine.ProcessKey('c'));
  EXPECT_FALSE(engine.ShowChevrons());
  EXPECT_FALSE(engine.ProcessKey('C'));
  EXPECT_TRUE(engine.ShowChevrons());
  engine.SetShowChevrons(false);
  EXPECT_FALSE(engine.ShowChevrons());
  engine.ToggleChevrons();
  EXPECT_TRUE(engine.ShowChevrons());

  // '1', '2', '3' switch pitch
  EXPECT_FALSE(engine.ProcessKey('2'));
  EXPECT_EQ(engine.Config().StadiumFlag(), "--fifa");
  EXPECT_EQ(engine.PitchRenderer().CliFlag(), "--fifa");

  EXPECT_FALSE(engine.ProcessKey('3'));
  EXPECT_EQ(engine.Config().StadiumFlag(), "--nba");
  EXPECT_EQ(engine.PitchRenderer().CliFlag(), "--nba");

  EXPECT_FALSE(engine.ProcessKey('1'));
  EXPECT_EQ(engine.Config().StadiumFlag(), "--standard");
  EXPECT_EQ(engine.PitchRenderer().CliFlag(), "--standard");

  // Letter shortcuts and layout aliases
  EXPECT_FALSE(engine.ProcessKey('f'));
  EXPECT_EQ(engine.Config().StadiumFlag(), "--fifa");
  EXPECT_FALSE(engine.ProcessKey('n'));
  EXPECT_EQ(engine.Config().StadiumFlag(), "--nba");
  EXPECT_FALSE(engine.ProcessKey('p'));
  EXPECT_EQ(engine.Config().StadiumFlag(), "--standard");

  // 's' and 'S' trigger snapshot
  std::string temp_snap = "/tmp/test_interactive_snap.png";
  config.SetSnapshotPath(temp_snap);
  SimpleViewerEngine engine_snap(config);
  EXPECT_FALSE(engine_snap.ProcessKey('s'));
  EXPECT_EQ(engine_snap.LastSnapshotPath(), temp_snap);
  EXPECT_FALSE(engine_snap.ProcessKey('S'));
  EXPECT_EQ(engine_snap.LastSnapshotPath(), temp_snap);
  std::remove(temp_snap.c_str());

  // Auto-generated snapshot path when snapshot_path is empty
  SimpleViewerEngine engine_auto_snap;
  EXPECT_FALSE(engine_auto_snap.ProcessKey('s'));
  std::string auto_path = engine_auto_snap.LastSnapshotPath();
  EXPECT_FALSE(auto_path.empty());
  std::remove(auto_path.c_str());

  // Exit keys: 'q', 'Q', 27 (Esc)
  EXPECT_TRUE(engine.ProcessKey('q'));
  EXPECT_FALSE(engine.IsRunning());
  engine.ProcessKey(' ');  // keep alive
  EXPECT_TRUE(engine.ProcessKey('Q'));
  EXPECT_TRUE(engine.ProcessKey(27));
}

TEST(SimpleViewerEngineTest, SwitchPitchEnumsAndFlags) {
  SimpleViewerEngine engine;

  // StadiumType enum variants
  engine.SwitchPitch(StadiumType::kFifa);
  EXPECT_EQ(engine.Config().StadiumFlag(), "--fifa");
  EXPECT_EQ(engine.PitchRenderer().CliFlag(), "--fifa");

  engine.SwitchPitch(StadiumType::kNba);
  EXPECT_EQ(engine.Config().StadiumFlag(), "--nba");
  EXPECT_EQ(engine.PitchRenderer().CliFlag(), "--nba");

  engine.SwitchPitch(StadiumType::kStandard);
  EXPECT_EQ(engine.Config().StadiumFlag(), "--standard");
  EXPECT_EQ(engine.PitchRenderer().CliFlag(), "--standard");

  engine.SwitchPitch(StadiumType::kCustom);
  EXPECT_EQ(engine.Config().StadiumFlag(), "--standard");

  // String flag variants
  engine.SwitchPitch("--fifa");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--fifa");
  engine.SwitchPitch("fifa");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--fifa");
  engine.SwitchPitch("--fifa-regulation");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--fifa");

  engine.SwitchPitch("--nba");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--nba");
  engine.SwitchPitch("nba");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--nba");
  engine.SwitchPitch("--nba-court");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--nba");
  engine.SwitchPitch("--basketball");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--nba");

  engine.SwitchPitch("--standard");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--standard");
  engine.SwitchPitch("unknown_flag");
  EXPECT_EQ(engine.Config().StadiumFlag(), "--standard");
}

TEST(SimpleViewerEngineTest, SwitchPitchCustomRestoresLaunchDimensions) {
  SimpleViewConfig config;
  config.SetDimensions(60.0f, 40.0f);
  SimpleViewerEngine engine(config);

  engine.SwitchPitch(StadiumType::kFifa);
  EXPECT_FLOAT_EQ(engine.Config().FieldLengthM(), 105.0f);

  engine.SwitchPitch(StadiumType::kCustom);
  EXPECT_FLOAT_EQ(engine.Config().FieldLengthM(), 60.0f);
  EXPECT_FLOAT_EQ(engine.Config().FieldWidthM(), 40.0f);
  EXPECT_EQ(engine.Config().StadiumFlag(), "--custom");
  EXPECT_EQ(engine.PitchRenderer().CliFlag(), "--standard");
}

TEST(SimpleViewerEngineTest, FailedInteractiveSnapshotDoesNotUpdateLastPath) {
  SimpleViewConfig config;
  config.SetSnapshotPath("/tmp/kinexon_interactive.unsupported_ext");
  SimpleViewerEngine engine(config);

  EXPECT_TRUE(engine.SaveInteractiveSnapshot().empty());
  EXPECT_TRUE(engine.LastSnapshotPath().empty());
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
