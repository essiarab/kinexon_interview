// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimpleViewConfig, coordinate projection, Palette, and CLI options.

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
// 1. Simple Viewer Command-Line Parsing Tests
// ============================================================================

TEST(SimpleViewerCommandLineTest, DefaultOptions) {
  char arg0[] = "simple_viewer";
  char* argv[] = {arg0};
  SimpleViewConfig config = ParseSimpleViewerCommandLine(1, argv);

  EXPECT_EQ(config.Endpoint(), "tcp://localhost:5556");
  EXPECT_TRUE(config.SnapshotPath().empty());
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 0.0f);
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
  EXPECT_EQ(config.Endpoint(), "tcp://127.0.0.1:7777");
  EXPECT_EQ(config.SnapshotPath(), "test_snap.png");
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 15.0f);
}

TEST(SimpleViewerCommandLineTest, CustomFieldDimensions) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--length";
  char arg2[] = "120";
  char arg3[] = "--width";
  char arg4[] = "80";
  char* argv[] = {arg0, arg1, arg2, arg3, arg4};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(5, argv);
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 120.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 80.0f);
  EXPECT_EQ(config.CanvasWidthPx(), static_cast<int>(120 * 8.0f) + 100);
  EXPECT_EQ(config.CanvasHeightPx(), static_cast<int>(80 * 8.0f) + 100);

  // Also test --field-length and --field-width
  char arg1_alt[] = "--field-length";
  char arg3_alt[] = "--field-width";
  char* argv_alt[] = {arg0, arg1_alt, arg2, arg3_alt, arg4};
  SimpleViewConfig config_alt = ParseSimpleViewerCommandLine(5, argv_alt);
  EXPECT_FLOAT_EQ(config_alt.FieldLengthM(), 120.0f);
  EXPECT_FLOAT_EQ(config_alt.FieldWidthM(), 80.0f);

  // Test --fifa
  char arg_fifa[] = "--fifa";
  char* argv_fifa[] = {arg0, arg_fifa};
  SimpleViewConfig config_fifa = ParseSimpleViewerCommandLine(2, argv_fifa);
  EXPECT_FLOAT_EQ(config_fifa.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(config_fifa.FieldWidthM(), 68.0f);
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
  EXPECT_EQ(config.SnapshotFrames(), 45);
}

TEST(SimpleViewerCommandLineTest, InvalidNumericArgumentsSetErrorFlag) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--frames";
  char arg2[] = "not_a_number";
  char* argv[] = {arg0, arg1, arg2};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(3, argv);
  EXPECT_TRUE(config.Error());
  EXPECT_FALSE(config.ErrorMsg().empty());

  char arg_l[] = "--length";
  char arg_invalid[] = "abc";
  char* argv_len[] = {arg0, arg_l, arg_invalid};

  SimpleViewConfig config_len = ParseSimpleViewerCommandLine(3, argv_len);
  EXPECT_TRUE(config_len.Error());

  char arg_dur[] = "--duration";
  char* argv_dur[] = {arg0, arg_dur, arg_invalid};

  SimpleViewConfig config_dur = ParseSimpleViewerCommandLine(3, argv_dur);
  EXPECT_TRUE(config_dur.Error());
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
  EXPECT_EQ(config_ep.Endpoint(), "tcp://localhost:5556");

  // Test --length with no argument
  char arg_len[] = "--length";
  char* argv_len[] = {arg0, arg_len};
  SimpleViewConfig config_len = ParseSimpleViewerCommandLine(2, argv_len);
  EXPECT_FLOAT_EQ(config_len.FieldLengthM(), 100.0f);

  // Test --width with no argument
  char arg_wid[] = "--width";
  char* argv_wid[] = {arg0, arg_wid};
  SimpleViewConfig config_wid = ParseSimpleViewerCommandLine(2, argv_wid);
  EXPECT_FLOAT_EQ(config_wid.FieldWidthM(), 100.0f);

  // Test --snapshot with no argument
  char arg_snap[] = "--snapshot";
  char* argv_snap[] = {arg0, arg_snap};
  SimpleViewConfig config_snap = ParseSimpleViewerCommandLine(2, argv_snap);
  EXPECT_TRUE(config_snap.SnapshotPath().empty());

  // Test --frames with no argument
  char arg_frm[] = "--frames";
  char* argv_frm[] = {arg0, arg_frm};
  SimpleViewConfig config_frm = ParseSimpleViewerCommandLine(2, argv_frm);
  EXPECT_EQ(config_frm.SnapshotFrames(), 15);

  // Test --duration with no argument
  char arg_dur[] = "--duration";
  char* argv_dur[] = {arg0, arg_dur};
  SimpleViewConfig config_dur = ParseSimpleViewerCommandLine(2, argv_dur);
  EXPECT_FLOAT_EQ(config_dur.SnapshotDurationS(), 0.0f);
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
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 110.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 75.0f);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 5.0f);

  // Test --fifa_regulation
  char arg_fifa[] = "--fifa_regulation";
  char* argv_fifa[] = {arg0, arg_fifa};
  SimpleViewConfig config_fifa = ParseSimpleViewerCommandLine(2, argv_fifa);
  EXPECT_FLOAT_EQ(config_fifa.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(config_fifa.FieldWidthM(), 68.0f);
}

TEST(SimpleViewerCommandLineTest, UnknownFlagsIgnored) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--unknown-flag";
  char arg2[] = "--foo";
  char arg3[] = "bar";
  char arg4[] = "-z";
  char* argv[] = {arg0, arg1, arg2, arg3, arg4};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(5, argv);
  EXPECT_EQ(config.Endpoint(), "tcp://localhost:5556");
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 100.0f);
  EXPECT_FALSE(config.HelpRequested());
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
  EXPECT_TRUE(config.HelpRequested());
  EXPECT_EQ(config.Endpoint(), "tcp://1.2.3.4:5555");
  // Sub-sequent argument --length 200 should NOT have been processed due to early return
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);
}

TEST(SimpleViewerCommandLineTest, DimensionOverrideBehavior) {
  char arg0[] = "simple_viewer";

  // --fifa followed by --length 120
  char arg1[] = "--fifa";
  char arg2[] = "--length";
  char arg3[] = "120";
  char* argv1[] = {arg0, arg1, arg2, arg3};
  SimpleViewConfig config1 = ParseSimpleViewerCommandLine(4, argv1);
  EXPECT_FLOAT_EQ(config1.FieldLengthM(), 120.0f);
  EXPECT_FLOAT_EQ(config1.FieldWidthM(), 68.0f);

  // --length 120 followed by --fifa
  char* argv2[] = {arg0, arg2, arg3, arg1};
  SimpleViewConfig config2 = ParseSimpleViewerCommandLine(4, argv2);
  EXPECT_FLOAT_EQ(config2.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(config2.FieldWidthM(), 68.0f);
}

TEST(SimpleViewerCommandLineTest, NbaFlagParsesCorrectly) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--nba";
  char* argv[] = {arg0, arg1};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(2, argv);
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 28.65f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 15.24f);
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 28.0f);
  EXPECT_EQ(config.StadiumFlag(), "--nba");
  EXPECT_NE(config.StadiumName().find("NBA"), std::string::npos);
}

TEST(SimpleViewerCommandLineTest, StandardFlagParsesCorrectly) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--standard";
  char* argv[] = {arg0, arg1};

  SimpleViewConfig config = ParseSimpleViewerCommandLine(2, argv);
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 100.0f);
  EXPECT_FLOAT_EQ(config.ScalePxPerM(), 8.0f);
  EXPECT_EQ(config.StadiumFlag(), "--standard");
}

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

  EXPECT_NO_THROW(PrintViewerUsage("simple_viewer_test"));
}

// ============================================================================
// 5. Encapsulated Class Methods, Mutators, and Invariants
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

  // SetFieldDimensions
  config.SetFieldDimensions(105.0f, 68.0f);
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
  config.ClearError();
  EXPECT_FALSE(config.Error());
  EXPECT_TRUE(config.ErrorMsg().empty());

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

TEST(SimpleViewConfigClassTest, StaticCLIForwarders) {
  char arg0[] = "simple_viewer";
  char arg1[] = "--fifa";
  char* argv[] = {arg0, arg1};

  SimpleViewConfig config = SimpleViewConfig::FromCommandLine(2, argv);
  EXPECT_EQ(config.StadiumFlag(), "--fifa");
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 105.0f);

  testing::internal::CaptureStdout();
  SimpleViewConfig::PrintUsage("test_prog");
  std::string output = testing::internal::GetCapturedStdout();
  EXPECT_NE(output.find("Kinexon Simple 2D Pitch Visualizer"), std::string::npos);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
