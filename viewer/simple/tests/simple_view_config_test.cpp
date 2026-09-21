// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimpleViewConfig, coordinate projection, stadium detection, and Palette.

#include "simple_view_config.h"

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "fifa.h"
#include "simple_sensor_track.h"

namespace kinexon {
namespace simple_viewer {
namespace {

// ============================================================================
// 1. Simple Coordinate Projection Tests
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
// 2. Color Palette Tests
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
// 3. Stadium Detection and Coordinate Mapping
// ============================================================================

TEST(SimpleViewerConfigTest, ConfigurationMethodsAndCoordinateMapping) {
  SimpleViewConfig config;

  config.SetStandard();
  EXPECT_EQ(config.StadiumFlag(), "--standard");
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 100.0f);
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 8.0f);

  config.SetDimensions(105.0f, 68.0f);
  EXPECT_EQ(config.StadiumFlag(), "--fifa");
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 10.0f);

  config.SetDimensions(28.65f, 15.24f);
  EXPECT_EQ(config.StadiumFlag(), "--nba");
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 28.0f);

  config.SetDimensions(100.0f, 100.0f);
  EXPECT_EQ(config.StadiumFlag(), "--standard");
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 8.0f);

  config.SetDimensions(75.0f, 45.0f);
  EXPECT_EQ(config.StadiumFlag(), "--custom");
  EXPECT_NE(config.StadiumName().find("Custom Pitch"), std::string::npos);

  cv::Point2i pt_from_floats = config.ToScreen(10.0f, 20.0f);
  cv::Point2i pt_from_point2f = config.ToScreen(cv::Point2f(10.0f, 20.0f));
  EXPECT_EQ(pt_from_floats.x, pt_from_point2f.x);
  EXPECT_EQ(pt_from_floats.y, pt_from_point2f.y);

  EXPECT_GT(config.ToPixels(5.0f), 0);
  cv::Rect pitch_rect = config.PitchRectPx();
  EXPECT_EQ(pitch_rect.x, config.MarginPx());
  EXPECT_EQ(pitch_rect.y, config.MarginPx());
  EXPECT_GT(pitch_rect.width, 0);
  EXPECT_GT(pitch_rect.height, 0);
}

// ============================================================================
// 4. Encapsulated Class Methods, Mutators, and Invariants
// ============================================================================

TEST(SimpleViewConfigClassTest, DefaultValues) {
  SimpleViewConfig config;

  EXPECT_EQ(config.Endpoint(), "tcp://localhost:5556");
  EXPECT_FLOAT_EQ(config.FieldLengthM(), kFieldLengthM);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), kFieldWidthM);
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), kScalePxPerM);
  EXPECT_EQ(config.MarginPx(), kMarginPx);
  EXPECT_EQ(config.CanvasWidthPx(), kCanvasWidthPx);
  EXPECT_EQ(config.CanvasHeightPx(), kCanvasHeightPx);
  EXPECT_EQ(config.StadiumFlag(), "--standard");
  EXPECT_EQ(config.StadiumName(), "Standard Pitch (100x100m)");
  EXPECT_TRUE(config.SnapshotPath().empty());
  EXPECT_EQ(config.SnapshotFrames(), 15);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 0.0f);
  EXPECT_FALSE(config.HelpRequested());
  EXPECT_FALSE(config.Error());
  EXPECT_TRUE(config.ErrorMsg().empty());
  EXPECT_FALSE(config.WindowTitle().empty());
}

TEST(SimpleViewConfigClassTest, MutatorsAndInvariants) {
  SimpleViewConfig config;

  // SetEndpoint
  config.SetEndpoint("tcp://10.0.0.1:9999");
  EXPECT_EQ(config.Endpoint(), "tcp://10.0.0.1:9999");

  // SetSnapshotPath
  config.SetSnapshotPath("/tmp/test_out.png");
  EXPECT_EQ(config.SnapshotPath(), "/tmp/test_out.png");

  // SetSnapshotFrames clamps to >= 1
  config.SetSnapshotFrames(50);
  EXPECT_EQ(config.SnapshotFrames(), 50);
  config.SetSnapshotFrames(0);
  EXPECT_EQ(config.SnapshotFrames(), 1);
  config.SetSnapshotFrames(-10);
  EXPECT_EQ(config.SnapshotFrames(), 1);

  // SetSnapshotDurationS clamps to >= 0.0f
  config.SetSnapshotDurationS(3.5f);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 3.5f);
  config.SetSnapshotDurationS(-2.0f);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 0.0f);

  // SetMarginPx clamps to >= 0 and recalculates dimensions
  config.SetMarginPx(25);
  EXPECT_EQ(config.MarginPx(), 25);
  config.SetMarginPx(-10);
  EXPECT_EQ(config.MarginPx(), 0);

  // SetScalePxPerM requires positive scale
  config.SetScalePxPerM(12.0f);
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 12.0f);
  config.SetScalePxPerM(0.0f);  // no change
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 12.0f);
  config.SetScalePxPerM(-5.0f);  // no change
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 12.0f);

  // SetFieldLengthM & SetFieldWidthM
  config.SetFieldLengthM(115.0f);
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 115.0f);
  config.SetFieldLengthM(0.0f);  // no change
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 115.0f);

  config.SetFieldWidthM(75.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 75.0f);
  config.SetFieldWidthM(-1.0f);  // no change
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 75.0f);

  // SetDimensions
  config.SetDimensions(105.0f, 68.0f);
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 68.0f);
  EXPECT_EQ(config.StadiumFlag(), "--fifa");

  // SetDimensions with non-positive values falls back to defaults
  config.SetDimensions(0.0f, -10.0f);
  EXPECT_FLOAT_EQ(config.FieldLengthM(), kFieldLengthM);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), kFieldWidthM);

  // Error handling
  EXPECT_FALSE(config.Error());
  EXPECT_TRUE(config.ErrorMsg().empty());
  config.SetError("Invalid configuration parameter");
  EXPECT_TRUE(config.Error());
  EXPECT_EQ(config.ErrorMsg(), "Invalid configuration parameter");

  // Help requested
  EXPECT_FALSE(config.HelpRequested());
  config.SetHelpRequested(true);
  EXPECT_TRUE(config.HelpRequested());
  config.SetHelpRequested(false);
  EXPECT_FALSE(config.HelpRequested());
}

TEST(SimpleViewConfigClassTest, ApplyStadiumDelegatesToPitchRenderer) {
  SimpleViewConfig config;
  FifaPitchRenderer fifa;
  config.ApplyStadium(fifa);

  EXPECT_FLOAT_EQ(config.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 68.0f);
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 10.0f);
  EXPECT_EQ(config.StadiumFlag(), "--fifa");
  EXPECT_EQ(config.StadiumName(), "FIFA Regulation Pitch (105x68m)");
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
