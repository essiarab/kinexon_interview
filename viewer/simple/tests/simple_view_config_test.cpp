// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimpleViewConfig, coordinate projection, Palette, and CLI options.

#include "simple_view_config.h"

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "simple_sensor_track.h"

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
// 4. Extended CLI and Flag Tests
// ============================================================================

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

TEST(SimpleViewerCommandLineTest, NbaFlagParsesCorrectly) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--nba";
  char* argv[] = {arg0, arg1};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(2, argv);
  EXPECT_FLOAT_EQ(config.field_length_m, 28.65f);
  EXPECT_FLOAT_EQ(config.field_width_m, 15.24f);
  EXPECT_FLOAT_EQ(config.scale_px_per_m, 28.0f);
  EXPECT_EQ(config.stadium_flag, "--nba");
  EXPECT_NE(config.stadium_name.find("NBA"), std::string::npos);
}

TEST(SimpleViewerCommandLineTest, StandardFlagParsesCorrectly) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--standard";
  char* argv[] = {arg0, arg1};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(2, argv);
  EXPECT_FLOAT_EQ(config.field_length_m, 100.0f);
  EXPECT_FLOAT_EQ(config.field_width_m, 100.0f);
  EXPECT_FLOAT_EQ(config.scale_px_per_m, 8.0f);
  EXPECT_EQ(config.stadium_flag, "--standard");
}

TEST(SimpleViewerConfigTest, ConfigurationMethodsAndCoordinateMapping) {
  SimpleViewConfig config;

  config.SetStandard();
  EXPECT_EQ(config.stadium_flag, "--standard");
  EXPECT_FLOAT_EQ(config.field_length_m, 100.0f);
  EXPECT_FLOAT_EQ(config.field_width_m, 100.0f);
  EXPECT_FLOAT_EQ(config.scale_px_per_m, 8.0f);

  config.SetDimensions(105.0f, 68.0f);
  EXPECT_EQ(config.stadium_flag, "--fifa");
  EXPECT_FLOAT_EQ(config.scale_px_per_m, 10.0f);

  config.SetDimensions(28.65f, 15.24f);
  EXPECT_EQ(config.stadium_flag, "--nba");
  EXPECT_FLOAT_EQ(config.scale_px_per_m, 28.0f);

  config.SetDimensions(100.0f, 100.0f);
  EXPECT_EQ(config.stadium_flag, "--standard");
  EXPECT_FLOAT_EQ(config.scale_px_per_m, 8.0f);

  config.SetDimensions(75.0f, 45.0f);
  EXPECT_EQ(config.stadium_flag, "--custom");
  EXPECT_NE(config.stadium_name.find("Custom Pitch"), std::string::npos);

  cv::Point2i pt_from_floats = config.ToScreen(10.0f, 20.0f);
  cv::Point2i pt_from_point2f = config.ToScreen(cv::Point2f(10.0f, 20.0f));
  EXPECT_EQ(pt_from_floats.x, pt_from_point2f.x);
  EXPECT_EQ(pt_from_floats.y, pt_from_point2f.y);

  EXPECT_GT(config.ToPixels(5.0f), 0);
  cv::Rect pitch_rect = config.PitchRectPx();
  EXPECT_EQ(pitch_rect.x, config.margin_px);
  EXPECT_EQ(pitch_rect.y, config.margin_px);
  EXPECT_GT(pitch_rect.width, 0);
  EXPECT_GT(pitch_rect.height, 0);

  EXPECT_NO_THROW(PrintViewerUsage("simple_viewer_test"));
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
