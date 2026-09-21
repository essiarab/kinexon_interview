// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for the minimalist Simple Viewer.

#include <chrono>
#include <gtest/gtest.h>
#include <thread>
#include <vector>

#include "simple_pitch_renderer.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"
#include "simple_viewer_engine.h"
#include "zmq/zmq_publisher.h"

namespace kinexon {
namespace simple_viewer {
namespace {

// ============================================================================
// 1. Simple Viewer Command-Line Parsing Tests
// ============================================================================

TEST(SimpleViewerCommandLineTest, DefaultOptions) {
  char arg0[] = "simple_viewer";
  char* argv[] = {arg0};
  SimpleViewConfig config = ParseSimpleViewerCommandLine(1, argv);

  EXPECT_EQ(config.endpoint, "tcp://localhost:5556");
  EXPECT_TRUE(config.snapshot_path.empty());
  EXPECT_FLOAT_EQ(config.snapshot_duration_s, 0.0f);
}

TEST(SimpleViewerCommandLineTest, CustomEndpointAndSnapshot) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--endpoint";
  char arg2[] = "tcp://127.0.0.1:7777";
  char arg3[] = "--snapshot";
  char arg4[] = "test_snap.png";
  char arg5[] = "--duration";
  char arg6[] = "15";
  char* argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, arg6};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(7, argv);
  EXPECT_EQ(config.endpoint, "tcp://127.0.0.1:7777");
  EXPECT_EQ(config.snapshot_path, "test_snap.png");
  EXPECT_FLOAT_EQ(config.snapshot_duration_s, 15.0f);
}

TEST(SimpleViewerCommandLineTest, CustomFieldDimensions) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--length";
  char arg2[] = "120";
  char arg3[] = "--width";
  char arg4[] = "80";
  char* argv[] = {arg0, arg1, arg2, arg3, arg4};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(5, argv);
  EXPECT_FLOAT_EQ(config.field_length_m, 120.0f);
  EXPECT_FLOAT_EQ(config.field_width_m, 80.0f);
  EXPECT_EQ(config.canvas_width_px, static_cast<int>(120 * 8.0f) + 100);
  EXPECT_EQ(config.canvas_height_px, static_cast<int>(80 * 8.0f) + 100);

  // Also test --field-length and --field-width
  char arg1_alt[] = "--field-length";
  char arg3_alt[] = "--field-width";
  char* argv_alt[] = {arg0, arg1_alt, arg2, arg3_alt, arg4};
  SimpleViewConfig config_alt = ParseSimpleViewerCommandLine(5, argv_alt);
  EXPECT_FLOAT_EQ(config_alt.field_length_m, 120.0f);
  EXPECT_FLOAT_EQ(config_alt.field_width_m, 80.0f);

  // Test --fifa
  char arg_fifa[] = "--fifa";
  char* argv_fifa[] = {arg0, arg_fifa};
  SimpleViewConfig config_fifa = ParseSimpleViewerCommandLine(2, argv_fifa);
  EXPECT_FLOAT_EQ(config_fifa.field_length_m, 105.0f);
  EXPECT_FLOAT_EQ(config_fifa.field_width_m, 68.0f);
}

// ============================================================================
// 2. Simple Coordinate Projection Tests
// ============================================================================

TEST(SimpleCoordinateProjectionTest, PitchDimensionsAndCorners) {
  SimpleViewConfig config;

  EXPECT_FLOAT_EQ(kFieldLengthM, 100.0f);
  EXPECT_FLOAT_EQ(kFieldWidthM, 100.0f);
  EXPECT_FLOAT_EQ(kScalePxPerM, 8.0f);
  EXPECT_EQ(kMarginPx, 50);
  EXPECT_EQ(kCanvasWidthPx, 900);
  EXPECT_EQ(kCanvasHeightPx, 900);

  // Origin (0,0) -> screen bottom-left (50, 850)
  cv::Point2i screen_origin = config.ToScreen(0.0f, 0.0f);
  EXPECT_EQ(screen_origin.x, 50);
  EXPECT_EQ(screen_origin.y, 850);

  // Top-right (100, 100) -> screen top-right (850, 50)
  cv::Point2i screen_tr = config.ToScreen(100.0f, 100.0f);
  EXPECT_EQ(screen_tr.x, 850);
  EXPECT_EQ(screen_tr.y, 50);

  // Center (50, 50) -> screen (450, 450)
  cv::Point2i screen_center = config.ToScreen(50.0f, 50.0f);
  EXPECT_EQ(screen_center.x, 450);
  EXPECT_EQ(screen_center.y, 450);

  // Pitch rect
  cv::Rect pitch_rect = config.PitchRectPx();
  EXPECT_EQ(pitch_rect.x, 50);
  EXPECT_EQ(pitch_rect.y, 50);
  EXPECT_EQ(pitch_rect.width, 800);
  EXPECT_EQ(pitch_rect.height, 800);
}

// ============================================================================
// 3. Color Palette Tests
// ============================================================================

TEST(SimplePaletteTest, SensorsColorsDistinctAndWrap) {
  std::vector<cv::Scalar> colors;
  for (uint64_t i = 1; i <= 16; ++i) {
    colors.push_back(Palette::GetSensorColor(i));
  }

  for (size_t i = 0; i < colors.size(); ++i) {
    for (size_t j = i + 1; j < colors.size(); ++j) {
      EXPECT_NE(colors[i], colors[j]);
    }
  }

  // Modulo wrap check
  EXPECT_EQ(Palette::GetSensorColor(17), Palette::GetSensorColor(1));
  EXPECT_EQ(Palette::GetSensorColor(18), Palette::GetSensorColor(2));
}

// ============================================================================
// 4. Sensor Tracking State Tests
// ============================================================================

TEST(SimpleSensorTrackTest, UpdateAndSpeedCalculation) {
  SimpleSensorTrack track;

  Position msg1;
  msg1.set_sensorid(2);
  msg1.set_timestamp_ms(1000);
  msg1.mutable_position_m()->set_x_m(10.0f);
  msg1.mutable_position_m()->set_y_m(20.0f);
  msg1.mutable_position_m()->set_z_m(1.0f);
  track.Update(msg1);

  EXPECT_EQ(track.SensorId(), 2ULL);
  EXPECT_FLOAT_EQ(track.X(), 10.0f);
  EXPECT_FLOAT_EQ(track.Y(), 20.0f);
  EXPECT_FLOAT_EQ(track.Z(), 1.0f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_FLOAT_EQ(track.Speed(), 0.0);
  ASSERT_EQ(track.Trail().size(), 1ULL);
  EXPECT_FLOAT_EQ(track.Trail().front().x, 10.0f);
  EXPECT_FLOAT_EQ(track.Trail().front().y, 20.0f);

  // Second tick: dx=6, dy=8 (hypot=10) over 1000ms -> speed = 10.0 m/s
  Position msg2;
  msg2.set_sensorid(2);
  msg2.set_timestamp_ms(2000);
  msg2.mutable_position_m()->set_x_m(16.0f);
  msg2.mutable_position_m()->set_y_m(28.0f);
  msg2.mutable_position_m()->set_z_m(1.0f);
  track.Update(msg2);

  EXPECT_NEAR(track.Speed(), 10.0, 1e-4);
  EXPECT_EQ(track.TimestampMs(), 2000ULL);
  EXPECT_EQ(track.Trail().size(), 2ULL);
  EXPECT_FLOAT_EQ(track.Trail().back().x, 16.0f);
  EXPECT_FLOAT_EQ(track.Trail().back().y, 28.0f);
}

TEST(SimpleSensorTrackTest, ExplicitConstructorAndClearTrail) {
  SimpleSensorTrack track(8);
  EXPECT_EQ(track.SensorId(), 8ULL);
  EXPECT_EQ(track.Color(), Palette::GetSensorColor(8));

  Position msg;
  msg.set_sensorid(8);
  msg.set_timestamp_ms(1000);
  msg.mutable_position_m()->set_x_m(30.0f);
  msg.mutable_position_m()->set_y_m(40.0f);
  msg.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg);

  EXPECT_EQ(track.Trail().size(), 1ULL);
  track.ClearTrail();
  EXPECT_TRUE(track.Trail().empty());
}

TEST(SimpleSensorTrackTest, TrailCappedAtMaxPoints) {
  SimpleSensorTrack track;

  for (int i = 0; i < 40; ++i) {
    Position msg;
    msg.set_sensorid(1);
    msg.set_timestamp_ms(1000 + i * 100);
    msg.mutable_position_m()->set_x_m(static_cast<float>(i));
    msg.mutable_position_m()->set_y_m(static_cast<float>(i));
    msg.mutable_position_m()->set_z_m(1.0f);
    track.Update(msg);
  }

  EXPECT_EQ(track.Trail().size(), kMaxTrailLength);
}

TEST(SimpleSensorTrackTest, EncapsulatesColorAndTimestamp) {
  SimpleSensorTrack track;

  Position msg;
  msg.set_sensorid(7);
  msg.set_timestamp_ms(1720000000ULL);
  msg.mutable_position_m()->set_x_m(50.0f);
  msg.mutable_position_m()->set_y_m(50.0f);
  msg.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg);

  EXPECT_EQ(track.SensorId(), 7ULL);
  EXPECT_EQ(track.Color(), Palette::GetSensorColor(7));
  EXPECT_EQ(track.TimestampMs(), 1720000000ULL);
}

TEST(SimpleSensorTrackTest, ZeroOrNegativeDeltaTimeLeavesSpeedUnchanged) {
  SimpleSensorTrack track;

  Position msg1;
  msg1.set_sensorid(2);
  msg1.set_timestamp_ms(1000);
  msg1.mutable_position_m()->set_x_m(10.0f);
  msg1.mutable_position_m()->set_y_m(10.0f);
  msg1.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg1);

  EXPECT_DOUBLE_EQ(track.Speed(), 0.0);

  // Subsequent message with identical timestamp (dt = 0)
  Position msg2;
  msg2.set_sensorid(2);
  msg2.set_timestamp_ms(1000);
  msg2.mutable_position_m()->set_x_m(20.0f);
  msg2.mutable_position_m()->set_y_m(20.0f);
  msg2.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg2);

  EXPECT_DOUBLE_EQ(track.Speed(), 0.0);

  // Out-of-order message with older timestamp (dt < 0)
  Position msg3;
  msg3.set_sensorid(2);
  msg3.set_timestamp_ms(900);
  msg3.mutable_position_m()->set_x_m(30.0f);
  msg3.mutable_position_m()->set_y_m(30.0f);
  msg3.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg3);

  EXPECT_DOUBLE_EQ(track.Speed(), 0.0);
}

TEST(SimpleSensorTrackTest, Encapsulates3DElevationCoordinate) {
  SimpleSensorTrack track;

  Position msg;
  msg.set_sensorid(4);
  msg.set_timestamp_ms(1000);
  msg.mutable_position_m()->set_x_m(12.5f);
  msg.mutable_position_m()->set_y_m(25.0f);
  msg.mutable_position_m()->set_z_m(2.15f);
  track.Update(msg);

  EXPECT_FLOAT_EQ(track.X(), 12.5f);
  EXPECT_FLOAT_EQ(track.Y(), 25.0f);
  EXPECT_FLOAT_EQ(track.Z(), 2.15f);
}

TEST(SimpleSensorTrackTest, MissingPositionSubmessageHandledSafely) {
  SimpleSensorTrack track;

  Position msg_init;
  msg_init.set_sensorid(3);
  msg_init.set_timestamp_ms(1000);
  msg_init.mutable_position_m()->set_x_m(15.0f);
  msg_init.mutable_position_m()->set_y_m(25.0f);
  msg_init.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg_init);

  Position msg_no_pos;
  msg_no_pos.set_sensorid(3);
  msg_no_pos.set_timestamp_ms(1100);
  track.Update(msg_no_pos);

  EXPECT_FLOAT_EQ(track.X(), 15.0f);
  EXPECT_FLOAT_EQ(track.Y(), 25.0f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_EQ(track.Trail().size(), 1ULL);
}

// ============================================================================
// 5. Dedicated Pitch Renderer Tests (Direct Class Interface)
// ============================================================================

TEST(SimplePitchRendererTest, DrawPitchRendersGrassAndWhiteMarkings) {
  SimpleViewConfig config;
  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));

  SimplePitchRenderer::DrawPitch(canvas, config);

  // Verify grass turf color inside pitch perimeter
  cv::Vec3b turf_pixel = canvas.at<cv::Vec3b>(100, 100);
  EXPECT_EQ(turf_pixel[0], static_cast<uchar>(Palette::kGrass[0]));
  EXPECT_EQ(turf_pixel[1], static_cast<uchar>(Palette::kGrass[1]));
  EXPECT_EQ(turf_pixel[2], static_cast<uchar>(Palette::kGrass[2]));

  // Verify center circle spot marking is drawn with white lines
  cv::Point2i center = config.ToScreen(50.0f, 50.0f);
  cv::Vec3b center_pixel = canvas.at<cv::Vec3b>(center.y, center.x);
  EXPECT_EQ(center_pixel[0], static_cast<uchar>(Palette::kWhiteLines[0]));
  EXPECT_EQ(center_pixel[1], static_cast<uchar>(Palette::kWhiteLines[1]));
  EXPECT_EQ(center_pixel[2], static_cast<uchar>(Palette::kWhiteLines[2]));

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

TEST(SimplePitchRendererTest, DrawTrailsRendersFadingAlphaSegments) {
  SimpleViewConfig config;
  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));

  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;
  for (int i = 0; i < 10; ++i) {
    Position msg;
    msg.set_sensorid(1);
    msg.set_timestamp_ms(1000 + i * 100);
    msg.mutable_position_m()->set_x_m(20.0f + i * 2.0f);
    msg.mutable_position_m()->set_y_m(20.0f + i * 2.0f);
    msg.mutable_position_m()->set_z_m(1.5f);
    tracks[1].Update(msg);
  }

  SimplePitchRenderer::DrawTrails(canvas, tracks, config);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 10);
}

TEST(SimplePitchRendererTest, DrawPlayersRendersDropShadowDiscCoreAndText) {
  SimpleViewConfig config;
  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));

  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;
  Position msg;
  msg.set_sensorid(1);
  msg.set_timestamp_ms(1000);
  msg.mutable_position_m()->set_x_m(50.0f);
  msg.mutable_position_m()->set_y_m(50.0f);
  msg.mutable_position_m()->set_z_m(1.5f);
  tracks[1].Update(msg);

  SimplePitchRenderer::DrawPlayers(canvas, tracks, config);

  // Center core dot of athlete disc is white (255, 255, 255)
  cv::Point2i pos = config.ToScreen(50.0f, 50.0f);
  cv::Vec3b core_pixel = canvas.at<cv::Vec3b>(pos.y, pos.x);
  EXPECT_EQ(core_pixel[0], 255);
  EXPECT_EQ(core_pixel[1], 255);
  EXPECT_EQ(core_pixel[2], 255);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 50);
}

TEST(SimplePitchRendererTest, DrawHudRendersHeaderAndFooterAnnotations) {
  SimpleViewConfig config;
  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));

  SimplePitchRenderer::DrawHud(canvas, 10, config);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 100);
}

TEST(SimplePitchRendererTest, DrawEmptyStateRendersOverlayOnCanvas) {
  SimpleViewConfig config;
  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));

  std::unordered_map<uint64_t, SimpleSensorTrack> empty_tracks;
  SimplePitchRenderer::Render(canvas, config, empty_tracks);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

TEST(SimplePitchRendererTest, CompositeRenderExecutesAllLayers) {
  SimpleViewConfig config;
  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));

  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;
  for (uint64_t sid = 1; sid <= 3; ++sid) {
    Position msg;
    msg.set_sensorid(sid);
    msg.set_timestamp_ms(1000);
    msg.mutable_position_m()->set_x_m(static_cast<float>(sid * 20));
    msg.mutable_position_m()->set_y_m(static_cast<float>(sid * 20));
    msg.mutable_position_m()->set_z_m(1.5f);
    tracks[sid].Update(msg);
  }

  SimplePitchRenderer::Render(canvas, config, tracks);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 5000);
}

// ============================================================================
// 6. Simple Viewer Engine Architecture & Lifecycle Tests
// ============================================================================

TEST(SimpleViewerEngineTest, StepIngestsPacketsFromZmq) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_step_test.ipc";
  ZmqPublisher pub(endpoint);

  SimpleViewConfig config;
  config.endpoint = endpoint;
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
  config.endpoint = endpoint;
  SimpleViewerEngine viewer(config);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  for (uint64_t id = 1; id <= 3; ++id) {
    Position msg;
    msg.set_sensorid(id);
    msg.set_timestamp_ms(1720000000ULL + id);
    auto* p = msg.mutable_position_m();
    p->set_x_m(static_cast<float>(id * 10));
    p->set_y_m(static_cast<float>(id * 20));
    p->set_z_m(1.5f);
    pub.Send(msg);
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(20));

  size_t processed = viewer.Step();
  EXPECT_EQ(processed, 3ULL);
  EXPECT_EQ(viewer.Tracks().size(), 3ULL);
  EXPECT_FLOAT_EQ(viewer.Tracks().at(1).X(), 10.0f);
  EXPECT_FLOAT_EQ(viewer.Tracks().at(2).X(), 20.0f);
  EXPECT_FLOAT_EQ(viewer.Tracks().at(3).X(), 30.0f);
}

TEST(SimpleViewerEngineTest, RenderDrawsFullLayeredComposition) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_render_test.ipc";
  ZmqPublisher pub(endpoint);

  SimpleViewConfig config;
  config.endpoint = endpoint;
  SimpleViewerEngine viewer(config);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position msg;
  msg.set_sensorid(3);
  msg.set_timestamp_ms(1720000000ULL);
  auto* p = msg.mutable_position_m();
  p->set_x_m(50.0f);
  p->set_y_m(50.0f);
  p->set_z_m(1.5f);
  pub.Send(msg);

  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  viewer.Step();

  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));
  viewer.Render(canvas);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 2000);
}

TEST(SimpleViewerEngineTest, EngineLifecycleCanBeStopped) {
  SimpleViewConfig config;
  config.endpoint = "ipc:///tmp/kinexon_sim_viewer_lifecycle_test.ipc";
  config.snapshot_path = "/tmp/test_viewer_snap.png";
  config.snapshot_duration_s = 60.0f;
  SimpleViewerEngine viewer(config);

  EXPECT_FALSE(viewer.IsRunning());

  std::thread runner([&]() { viewer.Run(); });

  while (!viewer.IsRunning()) {
    std::this_thread::yield();
  }

  EXPECT_TRUE(viewer.IsRunning());
  viewer.Stop();
  runner.join();

  EXPECT_FALSE(viewer.IsRunning());
}

TEST(SimpleViewerEngineTest, RunSnapshotGeneratesImageFileOnDisk) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_snap_gen_test.ipc";
  const std::string snap_file = "/tmp/kinexon_sim_test_snap_verify.png";
  ZmqPublisher pub(endpoint);

  SimpleViewConfig config;
  config.endpoint = endpoint;
  config.snapshot_path = snap_file;
  config.snapshot_frames = 1;
  SimpleViewerEngine viewer(config);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position msg;
  msg.set_sensorid(9);
  msg.set_timestamp_ms(1720000000ULL);
  auto* p = msg.mutable_position_m();
  p->set_x_m(25.0f);
  p->set_y_m(35.0f);
  p->set_z_m(1.5f);
  pub.Send(msg);

  viewer.Run();

  cv::Mat loaded = cv::imread(snap_file);
  ASSERT_FALSE(loaded.empty());
  EXPECT_EQ(loaded.cols, config.canvas_width_px);
  EXPECT_EQ(loaded.rows, config.canvas_height_px);

  cv::Mat gray;
  cv::cvtColor(loaded, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

TEST(SimpleViewerEngineTest, ShouldStopSnapshotEvaluatesLimitsCorrectly) {
  SimpleViewConfig config_frames;
  config_frames.snapshot_frames = 5;
  config_frames.snapshot_duration_s = 0.0f;
  SimpleViewerEngine viewer_frames(config_frames);

  EXPECT_FALSE(viewer_frames.ShouldStopSnapshot(4, 1.0));
  EXPECT_TRUE(viewer_frames.ShouldStopSnapshot(5, 1.0));
  EXPECT_TRUE(viewer_frames.ShouldStopSnapshot(6, 1.0));

  SimpleViewConfig config_time;
  config_time.snapshot_duration_s = 3.0f;
  SimpleViewerEngine viewer_time(config_time);

  EXPECT_FALSE(viewer_time.ShouldStopSnapshot(100, 2.5));
  EXPECT_TRUE(viewer_time.ShouldStopSnapshot(100, 3.1));

  // Idle timeout when no sensors arrive within 5s (frames mode)
  EXPECT_FALSE(viewer_frames.ShouldStopSnapshot(0, 4.0));
  EXPECT_TRUE(viewer_frames.ShouldStopSnapshot(0, 5.5));
}

TEST(SimpleViewerEngineTest, ConfigAndTracksAccessors) {
  SimpleViewConfig config;
  config.field_length_m = 105.0f;
  config.field_width_m = 68.0f;
  SimpleViewerEngine viewer(config);

  EXPECT_FLOAT_EQ(viewer.Config().field_length_m, 105.0f);
  EXPECT_FLOAT_EQ(viewer.Config().field_width_m, 68.0f);
  EXPECT_TRUE(viewer.Tracks().empty());
  EXPECT_EQ(viewer.TrackCount(), 0ULL);
}

TEST(SimpleViewerEngineTest, CreateCanvasAndRenderFrame) {
  SimpleViewConfig config;
  SimpleViewerEngine viewer(config);

  cv::Mat canvas = viewer.CreateCanvas();
  EXPECT_EQ(canvas.cols, config.canvas_width_px);
  EXPECT_EQ(canvas.rows, config.canvas_height_px);
  EXPECT_EQ(canvas.type(), CV_8UC3);

  cv::Mat rendered = viewer.RenderFrame();
  EXPECT_EQ(rendered.cols, config.canvas_width_px);
  EXPECT_EQ(rendered.rows, config.canvas_height_px);

  cv::Mat gray;
  cv::cvtColor(rendered, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

TEST(SimpleViewerEngineTest, TrackCountAndClearTracks) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_viewer_track_count_test.ipc";
  ZmqPublisher pub(endpoint);

  SimpleViewConfig config;
  config.endpoint = endpoint;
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

TEST(SimpleViewerCommandLineTest, SnapshotFramesFlag) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--frames";
  char arg2[] = "45";
  char* argv[] = {arg0, arg1, arg2};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(3, argv);
  EXPECT_EQ(config.snapshot_frames, 45);
}

TEST(SimpleViewerCommandLineTest, InvalidNumericArgumentsSetErrorFlag) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--frames";
  char arg2[] = "not_a_number";
  char* argv[] = {arg0, arg1, arg2};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(3, argv);
  EXPECT_TRUE(config.error);
  EXPECT_FALSE(config.error_msg.empty());

  char arg_l[] = "--length";
  char arg_invalid[] = "abc";
  char* argv_len[] = {arg0, arg_l, arg_invalid};

  SimpleViewConfig config_len = ParseSimpleViewerCommandLine(3, argv_len);
  EXPECT_TRUE(config_len.error);

  char arg_dur[] = "--duration";
  char* argv_dur[] = {arg0, arg_dur, arg_invalid};

  SimpleViewConfig config_dur = ParseSimpleViewerCommandLine(3, argv_dur);
  EXPECT_TRUE(config_dur.error);
}

TEST(SimpleViewerCommandLineTest, PrintViewerUsage) {
  testing::internal::CaptureStdout();
  PrintViewerUsage("test_simple_viewer");
  std::string output = testing::internal::GetCapturedStdout();

  EXPECT_NE(output.find("Kinexon Simple 2D Pitch Visualizer"), std::string::npos);
  EXPECT_NE(output.find("Usage: test_simple_viewer [OPTIONS]"), std::string::npos);
  EXPECT_NE(output.find("--endpoint <url>"), std::string::npos);
  EXPECT_NE(output.find("-l, --length <meters>"), std::string::npos);
  EXPECT_NE(output.find("-w, --width <meters>"), std::string::npos);
  EXPECT_NE(output.find("--fifa"), std::string::npos);
  EXPECT_NE(output.find("--snapshot <path>"), std::string::npos);
  EXPECT_NE(output.find("--frames <count>"), std::string::npos);
  EXPECT_NE(output.find("--duration <seconds>"), std::string::npos);
  EXPECT_NE(output.find("-h, --help"), std::string::npos);
}

TEST(SimpleViewerCommandLineTest, TrailingFlagsWithoutValuesPreserveDefaults) {
  char arg0[] = "simple_viewer";

  // Test --endpoint with no argument
  char arg_ep[] = "--endpoint";
  char* argv_ep[] = {arg0, arg_ep};
  SimpleViewConfig config_ep = ParseSimpleViewerCommandLine(2, argv_ep);
  EXPECT_EQ(config_ep.endpoint, "tcp://localhost:5556");

  // Test --length with no argument
  char arg_len[] = "--length";
  char* argv_len[] = {arg0, arg_len};
  SimpleViewConfig config_len = ParseSimpleViewerCommandLine(2, argv_len);
  EXPECT_FLOAT_EQ(config_len.field_length_m, 100.0f);

  // Test --width with no argument
  char arg_wid[] = "--width";
  char* argv_wid[] = {arg0, arg_wid};
  SimpleViewConfig config_wid = ParseSimpleViewerCommandLine(2, argv_wid);
  EXPECT_FLOAT_EQ(config_wid.field_width_m, 100.0f);

  // Test --snapshot with no argument
  char arg_snap[] = "--snapshot";
  char* argv_snap[] = {arg0, arg_snap};
  SimpleViewConfig config_snap = ParseSimpleViewerCommandLine(2, argv_snap);
  EXPECT_TRUE(config_snap.snapshot_path.empty());

  // Test --frames with no argument
  char arg_frm[] = "--frames";
  char* argv_frm[] = {arg0, arg_frm};
  SimpleViewConfig config_frm = ParseSimpleViewerCommandLine(2, argv_frm);
  EXPECT_EQ(config_frm.snapshot_frames, 15);

  // Test --duration with no argument
  char arg_dur[] = "--duration";
  char* argv_dur[] = {arg0, arg_dur};
  SimpleViewConfig config_dur = ParseSimpleViewerCommandLine(2, argv_dur);
  EXPECT_FLOAT_EQ(config_dur.snapshot_duration_s, 0.0f);
}

TEST(SimpleViewerCommandLineTest, UnderscoreNormalization) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--field_length";
  char arg2[] = "110";
  char arg3[] = "--field_width";
  char arg4[] = "75";
  char arg5[] = "--snapshot_duration";
  char arg6[] = "5.0";
  char* argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, arg6};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(7, argv);
  EXPECT_FLOAT_EQ(config.field_length_m, 110.0f);
  EXPECT_FLOAT_EQ(config.field_width_m, 75.0f);
  EXPECT_FLOAT_EQ(config.snapshot_duration_s, 5.0f);

  // Test --fifa_regulation
  char arg_fifa[] = "--fifa_regulation";
  char* argv_fifa[] = {arg0, arg_fifa};
  SimpleViewConfig config_fifa = ParseSimpleViewerCommandLine(2, argv_fifa);
  EXPECT_FLOAT_EQ(config_fifa.field_length_m, 105.0f);
  EXPECT_FLOAT_EQ(config_fifa.field_width_m, 68.0f);
}

TEST(SimpleViewerCommandLineTest, UnknownFlagsIgnored) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--unknown-flag";
  char arg2[] = "--foo";
  char arg3[] = "bar";
  char arg4[] = "-z";
  char* argv[] = {arg0, arg1, arg2, arg3, arg4};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(5, argv);
  EXPECT_EQ(config.endpoint, "tcp://localhost:5556");
  EXPECT_FLOAT_EQ(config.field_length_m, 100.0f);
  EXPECT_FLOAT_EQ(config.field_width_m, 100.0f);
  EXPECT_FALSE(config.help_requested);
}

TEST(SimpleViewerCommandLineTest, HelpFlagEarlyReturn) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--endpoint";
  char arg2[] = "tcp://1.2.3.4:5555";
  char arg3[] = "--help";
  char arg4[] = "--length";
  char arg5[] = "200";
  char* argv[] = {arg0, arg1, arg2, arg3, arg4, arg5};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(6, argv);
  EXPECT_TRUE(config.help_requested);
  EXPECT_EQ(config.endpoint, "tcp://1.2.3.4:5555");
  // Sub-sequent argument --length 200 should NOT have been processed due to early return
  EXPECT_FLOAT_EQ(config.field_length_m, 100.0f);
}

TEST(SimpleViewerCommandLineTest, DimensionOverrideBehavior) {
  char arg0[] = "simple_viewer";

  // --fifa followed by --length 120
  char arg1[] = "--fifa";
  char arg2[] = "--length";
  char arg3[] = "120";
  char* argv1[] = {arg0, arg1, arg2, arg3};
  SimpleViewConfig config1 = ParseSimpleViewerCommandLine(4, argv1);
  EXPECT_FLOAT_EQ(config1.field_length_m, 120.0f);
  EXPECT_FLOAT_EQ(config1.field_width_m, 68.0f);

  // --length 120 followed by --fifa
  char* argv2[] = {arg0, arg2, arg3, arg1};
  SimpleViewConfig config2 = ParseSimpleViewerCommandLine(4, argv2);
  EXPECT_FLOAT_EQ(config2.field_length_m, 105.0f);
  EXPECT_FLOAT_EQ(config2.field_width_m, 68.0f);
}

TEST(SimpleViewerEngineLifecycleTest, RunInteractiveStepsAndExitsCleanly) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_simple_viewer_interactive_test.ipc";
  SimpleViewConfig config;
  config.endpoint = endpoint;
  SimpleViewerEngine viewer(config);

  EXPECT_FALSE(viewer.IsRunning());

  std::thread runner([&]() { viewer.Run(); });

  while (!viewer.IsRunning()) {
    std::this_thread::yield();
  }
  EXPECT_TRUE(viewer.IsRunning());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  viewer.Stop();
  runner.join();

  EXPECT_FALSE(viewer.IsRunning());
}

TEST(SimpleViewerEngineTest, ProcessKeyHandlesExitKeys) {
  SimpleViewerEngine viewer;
  EXPECT_FALSE(viewer.ProcessKey(-1));
  EXPECT_TRUE(viewer.ProcessKey(27));
  EXPECT_TRUE(viewer.ProcessKey('q'));
  EXPECT_TRUE(viewer.ProcessKey('Q'));
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
