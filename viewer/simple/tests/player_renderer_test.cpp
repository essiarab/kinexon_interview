// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for PlayerRenderer athlete markers, direction chevrons, labels, and trails.

#include "player_renderer.h"

#include <gtest/gtest.h>
#include <unordered_map>

#include "position.pb.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(PlayerRendererTest, DirectDrawTrailsAndMarkers) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;
  Position msg1;
  msg1.set_sensorid(10);
  msg1.set_timestamp_ms(1000);
  msg1.mutable_position_m()->set_x_m(40.0f);
  msg1.mutable_position_m()->set_y_m(40.0f);
  msg1.mutable_position_m()->set_z_m(1.0f);
  tracks[10].Update(msg1);

  Position msg2;
  msg2.set_sensorid(10);
  msg2.set_timestamp_ms(1100);
  msg2.mutable_position_m()->set_x_m(45.0f);
  msg2.mutable_position_m()->set_y_m(45.0f);
  msg2.mutable_position_m()->set_z_m(1.0f);
  tracks[10].Update(msg2);

  PlayerRenderer::DrawTrails(canvas, tracks, config);
  PlayerRenderer::DrawPlayers(canvas, tracks, config, true);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 50);

  // Directly exercise standalone helpers
  PlayerRenderer::DrawDirectionChevron(canvas, cv::Point2i(150, 150), 1.2f);
  PlayerRenderer::DrawAthleteMarker(canvas, cv::Point2i(150, 150), cv::Scalar(0, 255, 0));
  PlayerRenderer::DrawAthleteLabel(canvas, cv::Point2i(150, 150), 10, 7.5);
  PlayerRenderer::DrawPlayerBadge(canvas, 10, tracks[10], config, false);
}

TEST(PlayerRendererTest, DrawTrailsRendersFadingAlphaSegments) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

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

  PlayerRenderer::DrawTrails(canvas, tracks, config);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 10);
}

TEST(PlayerRendererTest, DrawPlayersRendersDropShadowDiscCoreAndText) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;
  Position msg;
  msg.set_sensorid(1);
  msg.set_timestamp_ms(1000);
  msg.mutable_position_m()->set_x_m(50.0f);
  msg.mutable_position_m()->set_y_m(50.0f);
  msg.mutable_position_m()->set_z_m(1.5f);
  tracks[1].Update(msg);

  PlayerRenderer::DrawPlayers(canvas, tracks, config);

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

TEST(PlayerRendererTest, HeadingChevronRenderBranches) {
  SimpleViewConfig config;
  cv::Mat canvas1 = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  cv::Mat canvas2 = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);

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

  PlayerRenderer::DrawPlayers(canvas1, tracks_moving, config, true);

  // Track stationary (< 0.2 m/s) or without heading
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks_stationary;
  SimpleSensorTrack t2(1);
  t2.Update(m1);  // single update: has_heading_ is false
  tracks_stationary[1] = t2;

  PlayerRenderer::DrawPlayers(canvas2, tracks_stationary, config);

  // Moving track but with show_chevrons = false
  cv::Mat canvas3 = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  PlayerRenderer::DrawPlayers(canvas3, tracks_moving, config, false);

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

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
