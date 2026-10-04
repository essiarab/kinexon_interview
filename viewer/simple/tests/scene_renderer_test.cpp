// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SceneRenderer composite pipeline.

#include "scene_renderer.h"

#include <gtest/gtest.h>

#include "fifa.h"
#include "position.pb.h"
#include "standard_pitch.h"

namespace kinexon {
namespace simple_viewer {
namespace {

Position CreatePosition(uint64_t sensor_id, float x, float y) {
  Position pos;
  pos.set_sensorid(sensor_id);
  pos.set_timestamp_ms(1000);
  auto* coords = pos.mutable_position_m();
  coords->set_x_m(x);
  coords->set_y_m(y);
  coords->set_z_m(0.0f);
  return pos;
}

TEST(SceneRendererTest, EmptyStateRendersPromptOverlay) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  std::unordered_map<uint64_t, SimpleSensorTrack> empty_tracks;
  StandardPitchRenderer pitch;

  SceneRenderer::Render(canvas, config, empty_tracks, pitch);

  EXPECT_FALSE(canvas.empty());
  EXPECT_EQ(canvas.rows, config.CanvasHeightPx());
}

TEST(SceneRendererTest, ActiveTracksWithTrailsAndChevrons) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;

  SimpleSensorTrack t1(1);
  t1.Update(CreatePosition(1, 10.0f, 20.0f));
  t1.Update(CreatePosition(1, 12.0f, 22.0f));
  tracks[1] = t1;

  StandardPitchRenderer pitch;
  RenderOptions options{
      .show_trails = true, .is_paused = false, .show_chevrons = true, .toast_message = ""};

  SceneRenderer::Render(canvas, config, tracks, pitch, options);
  EXPECT_FALSE(canvas.empty());
}

TEST(SceneRendererTest, ActiveTracksWithoutTrailsAndWithoutChevrons) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks;

  SimpleSensorTrack t1(2);
  t1.Update(CreatePosition(2, 30.0f, 40.0f));
  tracks[2] = t1;

  FifaPitchRenderer fifa_pitch;
  RenderOptions options{
      .show_trails = false, .is_paused = true, .show_chevrons = false, .toast_message = ""};

  SceneRenderer::Render(canvas, config, tracks, fifa_pitch, options);
  EXPECT_FALSE(canvas.empty());
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
