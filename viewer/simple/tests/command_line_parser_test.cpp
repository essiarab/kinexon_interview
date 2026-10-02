// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for CommandLineParser and viewer CLI options.

#include "command_line_parser.h"

#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace kinexon {
namespace simple_viewer {
namespace {

SimpleViewConfig ParseArgs(std::vector<const char*> args) {
  return CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
}

TEST(CommandLineParserTest, DefaultOptions) {
  const auto config = ParseArgs({"simple_viewer"});
  EXPECT_FALSE(config.HelpRequested());
  EXPECT_FALSE(config.Error());
  EXPECT_EQ(config.Endpoint(), "tcp://localhost:5556");
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 100.0f);
  EXPECT_TRUE(config.SnapshotPath().empty());
  EXPECT_EQ(config.SnapshotFrames(), 15);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 0.0f);
}

TEST(CommandLineParserTest, EndpointAndSnapshotOptions) {
  const auto config =
      ParseArgs({"simple_viewer", "--endpoint", "ipc:///tmp/custom.ipc", "--snapshot",
                 "/tmp/out.png", "--frames", "30", "--duration", "2.5"});
  EXPECT_FALSE(config.HelpRequested());
  EXPECT_FALSE(config.Error());
  EXPECT_EQ(config.Endpoint(), "ipc:///tmp/custom.ipc");
  EXPECT_EQ(config.SnapshotPath(), "/tmp/out.png");
  EXPECT_EQ(config.SnapshotFrames(), 30);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 2.5f);

  const auto short_endpoint = ParseArgs({"simple_viewer", "-e", "ipc:///tmp/x.ipc"});
  EXPECT_FALSE(short_endpoint.Error());
  EXPECT_EQ(short_endpoint.Endpoint(), "ipc:///tmp/x.ipc");
}

TEST(CommandLineParserTest, FieldDimensionsAndCanvasSize) {
  const auto config = ParseArgs({"simple_viewer", "-l", "120", "-w", "80"});
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 120.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 80.0f);
  EXPECT_EQ(config.CanvasWidthPx(), static_cast<int>(120 * 8.0f) + 100);
  EXPECT_EQ(config.CanvasHeightPx(), static_cast<int>(80 * 8.0f) + 100);
}

TEST(CommandLineParserTest, AliasesAndUnderscoreSpellings) {
  const auto config = ParseArgs({"simple_viewer", "--field_length", "110", "--field-width", "75",
                                 "--snapshot_duration", "5.0"});
  EXPECT_FALSE(config.Error());
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 110.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 75.0f);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 5.0f);

  EXPECT_FLOAT_EQ(ParseArgs({"simple_viewer", "--fifa_regulation"}).FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(ParseArgs({"simple_viewer", "--basketball"}).FieldLengthM(), 28.65f);
}

TEST(CommandLineParserTest, StadiumPresets) {
  const auto fifa = ParseArgs({"simple_viewer", "--fifa"});
  EXPECT_FLOAT_EQ(fifa.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(fifa.FieldWidthM(), 68.0f);
  EXPECT_FLOAT_EQ(fifa.ScalePxPerM(), 10.0f);
  EXPECT_EQ(fifa.StadiumFlag(), "--fifa");

  const auto nba = ParseArgs({"simple_viewer", "--nba"});
  EXPECT_FLOAT_EQ(nba.FieldLengthM(), 28.65f);
  EXPECT_FLOAT_EQ(nba.FieldWidthM(), 15.24f);
  EXPECT_FLOAT_EQ(nba.ScalePxPerM(), 28.0f);
  EXPECT_EQ(nba.StadiumFlag(), "--nba");
  EXPECT_NE(nba.StadiumName().find("NBA"), std::string::npos);

  const auto standard = ParseArgs({"simple_viewer", "--standard"});
  EXPECT_FLOAT_EQ(standard.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(standard.FieldWidthM(), 100.0f);
  EXPECT_FLOAT_EQ(standard.ScalePxPerM(), 8.0f);
  EXPECT_EQ(standard.StadiumFlag(), "--standard");
}

TEST(CommandLineParserTest, OptionsApplyLeftToRight) {
  // A dimension after a preset turns it into a custom pitch (no FIFA markings on 120x68m).
  const auto dims_last = ParseArgs({"simple_viewer", "--fifa", "--length", "120"});
  EXPECT_FLOAT_EQ(dims_last.FieldLengthM(), 120.0f);
  EXPECT_FLOAT_EQ(dims_last.FieldWidthM(), 68.0f);
  EXPECT_EQ(dims_last.StadiumFlag(), "--custom");

  const auto preset_last = ParseArgs({"simple_viewer", "--length", "120", "--fifa"});
  EXPECT_FLOAT_EQ(preset_last.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(preset_last.FieldWidthM(), 68.0f);
}

TEST(CommandLineParserTest, CustomDimensionsUpdateStadiumClassification) {
  const auto custom = ParseArgs({"simple_viewer", "-l", "60.0", "-w", "40.0"});
  EXPECT_FALSE(custom.Error());
  EXPECT_EQ(custom.StadiumFlag(), "--custom");
  EXPECT_NE(custom.StadiumName().find("60x40"), std::string::npos);

  const auto fifa = ParseArgs({"simple_viewer", "--length", "105", "--width", "68"});
  EXPECT_EQ(fifa.StadiumFlag(), "--fifa");
  EXPECT_FLOAT_EQ(fifa.ScalePxPerM(), 10.0f);
}

TEST(CommandLineParserTest, HelpStopsParsing) {
  const auto config =
      ParseArgs({"simple_viewer", "--endpoint", "tcp://1.2.3.4:5555", "--help", "--length", "200"});
  EXPECT_TRUE(config.HelpRequested());
  EXPECT_EQ(config.Endpoint(), "tcp://1.2.3.4:5555");
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);  // --length after --help is not processed
}

TEST(CommandLineParserTest, UnknownOptionSetsErrorFlag) {
  const auto config = ParseArgs({"simple_viewer", "--bogus-flag"});
  EXPECT_TRUE(config.Error());
  EXPECT_NE(config.ErrorMsg().find("--bogus-flag"), std::string::npos);

  EXPECT_TRUE(ParseArgs({"simple_viewer", "positional"}).Error());
}

TEST(CommandLineParserTest, MissingOptionValueSetsErrorFlag) {
  for (const char* opt :
       {"--endpoint", "-e", "--length", "-w", "--snapshot", "--frames", "--duration"}) {
    EXPECT_TRUE(ParseArgs({"simple_viewer", opt}).Error()) << opt;
  }
}

TEST(CommandLineParserTest, RejectsInvalidNumbers) {
  const auto config = ParseArgs({"simple_viewer", "--length", "invalid_number"});
  EXPECT_TRUE(config.Error());
  EXPECT_EQ(config.ErrorMsg(), "Invalid numeric argument for option --length");

  EXPECT_TRUE(ParseArgs({"simple_viewer", "--frames", "not_a_number"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--duration", "abc"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--length", "12abc"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--frames", "3x"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--width", "0"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--length", "-5"}).Error());
}

TEST(CommandLineParserTest, CatchBlockNumericArgumentExceptions) {
  // Test all numeric options and aliases with various exception-triggering inputs:
  // 1. Non-numeric text (std::invalid_argument from stoi/stof)
  // 2. Trailing characters (std::invalid_argument from ParseStrict)
  // 3. Overflow / out of range (std::out_of_range from stoi/stof)
  // 4. Zero, negative, or non-finite values for strictly positive options (ParsePositive)

  struct TestCase {
    std::string option;
    std::string norm_option;
    std::vector<std::string> invalid_values;
  };

  const std::vector<TestCase> test_cases = {
      {"--frames", "--frames", {"abc", "15x", "9999999999999999999999999999"}},
      {"--duration", "--duration", {"abc", "2.5s", "1e39"}},
      {"--snapshot_duration", "--snapshot-duration", {"xyz", "3.0sec", "1e39"}},
      {"-l", "-l", {"not_a_num", "100m", "0", "-10", "nan", "inf"}},
      {"--length", "--length", {"invalid", "105.0m", "0.0", "-5.5", "-inf"}},
      {"--field_length", "--field-length", {"bad", "120px", "-1"}},
      {"-w", "-w", {"abc", "68m", "0", "-2"}},
      {"--width", "--width", {"invalid", "80m", "0.0", "-100"}},
      {"--field_width", "--field-width", {"bad", "75m", "-0.1"}},
  };

  for (const auto& tc : test_cases) {
    for (const auto& invalid_val : tc.invalid_values) {
      const auto config = ParseArgs({"simple_viewer", tc.option.c_str(), invalid_val.c_str()});
      EXPECT_TRUE(config.Error()) << "Option " << tc.option << " with value '" << invalid_val
                                  << "' should set error flag";
      EXPECT_EQ(config.ErrorMsg(), "Invalid numeric argument for option " + tc.norm_option)
          << "Option " << tc.option << " with value '" << invalid_val << "'";
    }
  }
}

TEST(CommandLineParserTest, PrintUsageListsOptions) {
  testing::internal::CaptureStdout();
  CommandLineParser::PrintUsage("test_prog");
  const std::string output = testing::internal::GetCapturedStdout();
  for (const char* expected :
       {"Kinexon Simple 2D Pitch Visualizer", "Usage: test_prog [OPTIONS]", "--endpoint <url>",
        "-l, --length <meters>", "-w, --width <meters>", "--fifa", "--snapshot <path>",
        "--frames <count>", "--duration <seconds>", "-h, --help"}) {
    EXPECT_NE(output.find(expected), std::string::npos) << expected;
  }
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
