// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimplePitchRenderer composite pipeline and forwarding interfaces.

#include "simple_pitch_renderer.h"

#include <gtest/gtest.h>
#include <unordered_map>

#include "fifa.h"
#include "position.pb.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {
namespace {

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

TEST(SimplePitchRendererTest, DrawTranslucentBarClampingAndDirectElements) {
  SimpleViewConfig config;
  cv::Mat canvas(config.canvas_height_px, config.canvas_width_px, CV_8UC3, cv::Scalar(0, 0, 0));

  // In-bounds translucent bar
  SimplePitchRenderer::DrawTranslucentBar(canvas, cv::Rect(50, 50, 100, 30));
  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 0);

  // Out of bounds / zero-sized (hits clamped.width <= 0 early return branch)
  SimplePitchRenderer::DrawTranslucentBar(canvas, cv::Rect(-200, -200, 50, 50));
  SimplePitchRenderer::DrawTranslucentBar(canvas,
                                          cv::Rect(config.canvas_width_px + 100, 10, 50, 50));

  // Direct calls to DrawHudHeader and DrawHudFooter
  SimplePitchRenderer::DrawHudHeader(canvas, 5, config, false);
  SimplePitchRenderer::DrawHudHeader(canvas, 0, config, true);
  SimplePitchRenderer::DrawHudFooter(canvas, config, true, false);
  SimplePitchRenderer::DrawHudFooter(canvas, config, false, true);

  // Direct call to DrawPlayerBadge and decomposed sub-elements
  SimpleSensorTrack track(42);
  SimplePitchRenderer::DrawPlayerBadge(canvas, 42, track, config, true);
  SimplePitchRenderer::DrawDirectionChevron(canvas, cv::Point2i(100, 100), 0.75f);
  SimplePitchRenderer::DrawAthleteMarker(canvas, cv::Point2i(100, 100), cv::Scalar(255, 0, 0));
  SimplePitchRenderer::DrawAthleteLabel(canvas, cv::Point2i(100, 100), 42, 5.5);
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

TEST(SimplePitchRendererTest, HeadingChevronRenderBranches) {
  SimpleViewConfig config;
  cv::Mat canvas1 = cv::Mat::zeros(config.canvas_height_px, config.canvas_width_px, CV_8UC3);
  cv::Mat canvas2 = cv::Mat::zeros(config.canvas_height_px, config.canvas_width_px, CV_8UC3);

  // Track with heading and high speed (>= 0.2 m/s) -> chevron rendered
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks_moving;
  SimpleSensorTrack t1(1);
  Position m1, m2;
  m1.set_sensorid(1);
  m1.set_timestamp_ms(1000);
  m1.mutable_position_m()->set_x_m(50.0f);
  m1.mutable_position_m()->set_y_m(50.0f);
  m1.mutable_position_m()->set_z_m(1.5f);
  t1.Update(m1);
  m2.set_sensorid(1);
  m2.set_timestamp_ms(1100);
  m2.mutable_position_m()->set_x_m(51.0f);
  m2.mutable_position_m()->set_y_m(50.0f);
  m2.mutable_position_m()->set_z_m(1.5f);
  t1.Update(m2);
  tracks_moving[1] = t1;

  SimplePitchRenderer::DrawPlayers(canvas1, tracks_moving, config, true);

  // Track stationary (< 0.2 m/s) or without heading
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks_stationary;
  SimpleSensorTrack t2(1);
  t2.Update(m1);  // single update: has_heading_ is false
  tracks_stationary[1] = t2;

  SimplePitchRenderer::DrawPlayers(canvas2, tracks_stationary, config);

  // Moving track but with show_chevrons = false
  cv::Mat canvas3 = cv::Mat::zeros(config.canvas_height_px, config.canvas_width_px, CV_8UC3);
  SimplePitchRenderer::DrawPlayers(canvas3, tracks_moving, config, false);

  // canvas1 with chevron must have more rendered non-zero pixels than canvas2 and canvas3
  cv::Mat gray1, gray2, gray3;
  cv::cvtColor(canvas1, gray1, cv::COLOR_BGR2GRAY);
  cv::cvtColor(canvas2, gray2, cv::COLOR_BGR2GRAY);
  cv::cvtColor(canvas3, gray3, cv::COLOR_BGR2GRAY);
  int non_zero1 = cv::countNonZero(gray1);
  int non_zero2 = cv::countNonZero(gray2);
  int non_zero3 = cv::countNonZero(gray3);
  EXPECT_GT(non_zero1, non_zero2);
  EXPECT_GT(non_zero1, non_zero3);
}

TEST(SimplePitchRendererTest, DrawHudOptionsAndRenderOverloads) {
  SimpleViewConfig config;
  cv::Mat canvas = cv::Mat::zeros(config.canvas_height_px, config.canvas_width_px, CV_8UC3);

  // DrawHud with paused, trails, and chevrons combinations
  EXPECT_NO_THROW(SimplePitchRenderer::DrawHud(canvas, 10, config, true, true, true));
  EXPECT_NO_THROW(SimplePitchRenderer::DrawHud(canvas, 10, config, false, false, false));

  // Render overloads with show_trails, is_paused, and show_chevrons
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;
  SimpleSensorTrack t(1);
  Position m1, m2;
  m1.set_sensorid(1);
  m1.set_timestamp_ms(1000);
  m1.mutable_position_m()->set_x_m(50.0f);
  m1.mutable_position_m()->set_y_m(50.0f);
  m1.mutable_position_m()->set_z_m(1.5f);
  t.Update(m1);
  m2.set_sensorid(1);
  m2.set_timestamp_ms(1100);
  m2.mutable_position_m()->set_x_m(51.0f);
  m2.mutable_position_m()->set_y_m(51.0f);
  m2.mutable_position_m()->set_z_m(1.5f);
  t.Update(m2);
  tracks[1] = t;

  FifaPitchRenderer fifa_renderer;
  EXPECT_NO_THROW(
      SimplePitchRenderer::Render(canvas, config, tracks, fifa_renderer, true, false, true));
  EXPECT_NO_THROW(
      SimplePitchRenderer::Render(canvas, config, tracks, fifa_renderer, false, true, false));
  EXPECT_NO_THROW(SimplePitchRenderer::Render(canvas, config, tracks, true, false, true));
  EXPECT_NO_THROW(SimplePitchRenderer::Render(canvas, config, tracks, false, true, false));

  // RenderOptions struct overloads
  SimplePitchRenderer::RenderOptions options{true, false, true};
  EXPECT_NO_THROW(SimplePitchRenderer::Render(canvas, config, tracks, fifa_renderer, options));
  EXPECT_NO_THROW(SimplePitchRenderer::Render(canvas, config, tracks, options));
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
