// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for StandardPitchRenderer.

#include "standard_pitch.h"

#include <gtest/gtest.h>
#include <opencv2/opencv.hpp>

#include "pitch_renderer.h"
#include "simple_view_config.h"
#include "stadium_preset.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(StandardPitchRendererTest, AccessorsAndPresetProperties) {
  StandardPitchRenderer renderer;
  const StadiumPreset& preset = renderer.Preset();

  EXPECT_EQ(preset.name, "Standard Pitch (100x100m)");
  EXPECT_EQ(preset.flag, "--standard");
  EXPECT_FLOAT_EQ(preset.length_m, 100.0f);
  EXPECT_FLOAT_EQ(preset.width_m, 100.0f);
  EXPECT_FLOAT_EQ(preset.scale_px_per_m, 8.0f);
  EXPECT_EQ(renderer.BackgroundColor(), Palette::kGrass);
}

TEST(StandardPitchRendererTest, DrawPitchRendersGrassAndMarkings) {
  SimpleViewConfig config;
  StandardPitchRenderer renderer;
  config.ApplyPreset(renderer.Preset());

  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));
  renderer.DrawPitch(canvas, config);

  // Verify grass background inside pitch interior (e.g., at field point (20, 20))
  const cv::Point2i inner_pt = config.ToScreen(20.0f, 20.0f);
  const cv::Vec3b inner_pixel = canvas.at<cv::Vec3b>(inner_pt.y, inner_pt.x);
  EXPECT_EQ(inner_pixel[0], static_cast<uchar>(Palette::kGrass[0]));
  EXPECT_EQ(inner_pixel[1], static_cast<uchar>(Palette::kGrass[1]));
  EXPECT_EQ(inner_pixel[2], static_cast<uchar>(Palette::kGrass[2]));

  // Verify center spot pixel rendered with white lines palette
  const cv::Point2i center = config.ToScreen(50.0f, 50.0f);
  const cv::Vec3b center_pixel = canvas.at<cv::Vec3b>(center.y, center.x);
  EXPECT_EQ(center_pixel[0], static_cast<uchar>(Palette::kWhiteLines[0]));
  EXPECT_EQ(center_pixel[1], static_cast<uchar>(Palette::kWhiteLines[1]));
  EXPECT_EQ(center_pixel[2], static_cast<uchar>(Palette::kWhiteLines[2]));

  // Verify center circle perimeter point (radius 9.15m at (50, 50 + 9.15))
  const cv::Point2i circle_pt = config.ToScreen(50.0f, 50.0f + 9.15f);
  const cv::Vec3b circle_pixel = canvas.at<cv::Vec3b>(circle_pt.y, circle_pt.x);
  EXPECT_EQ(circle_pixel[0], static_cast<uchar>(Palette::kWhiteLines[0]));
  EXPECT_EQ(circle_pixel[1], static_cast<uchar>(Palette::kWhiteLines[1]));
  EXPECT_EQ(circle_pixel[2], static_cast<uchar>(Palette::kWhiteLines[2]));

  // Verify halfway line at (50, 25)
  const cv::Point2i halfway_pt = config.ToScreen(50.0f, 25.0f);
  const cv::Vec3b halfway_pixel = canvas.at<cv::Vec3b>(halfway_pt.y, halfway_pt.x);
  EXPECT_EQ(halfway_pixel[0], static_cast<uchar>(Palette::kWhiteLines[0]));
  EXPECT_EQ(halfway_pixel[1], static_cast<uchar>(Palette::kWhiteLines[1]));
  EXPECT_EQ(halfway_pixel[2], static_cast<uchar>(Palette::kWhiteLines[2]));

  // Check overall non-zero pixels count
  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

TEST(StandardPitchRendererTest, DrawPitchWithCustomViewConfig) {
  SimpleViewConfig config;
  StandardPitchRenderer renderer;
  config.ApplyPreset(renderer.Preset());
  config.SetScalePxPerM(10.0f).SetMarginPx(60);

  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));
  renderer.DrawPitch(canvas, config);

  // Center spot should still be drawn at center (50, 50)
  const cv::Point2i center = config.ToScreen(50.0f, 50.0f);
  const cv::Vec3b center_pixel = canvas.at<cv::Vec3b>(center.y, center.x);
  EXPECT_EQ(center_pixel[0], static_cast<uchar>(Palette::kWhiteLines[0]));
  EXPECT_EQ(center_pixel[1], static_cast<uchar>(Palette::kWhiteLines[1]));
  EXPECT_EQ(center_pixel[2], static_cast<uchar>(Palette::kWhiteLines[2]));
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
