// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for CommandLineParser and viewer CLI options.

#include "command_line_parser.h"

#include <gtest/gtest.h>
#include <vector>

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(CommandLineParserTest, DefaultOptions) {
  std::vector<const char*> args = {"simple_viewer"};
  auto config =
      CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));

  EXPECT_FALSE(config.HelpRequested());
  EXPECT_FALSE(config.Error());
  EXPECT_EQ(config.Endpoint(), "tcp://localhost:5556");
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 100.0f);
  EXPECT_EQ(config.SnapshotFrames(), 15);
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 0.0f);
}

TEST(CommandLineParserTest, CustomEndpointAndSnapshot) {
  std::vector<const char*> args = {
      "simple_viewer", "--endpoint", "ipc:///tmp/custom.ipc", "--snapshot", "/tmp/out.png",
      "--frames",      "30"};
  auto config =
      CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));

  EXPECT_FALSE(config.HelpRequested());
  EXPECT_FALSE(config.Error());
  EXPECT_EQ(config.Endpoint(), "ipc:///tmp/custom.ipc");
  EXPECT_EQ(config.SnapshotPath(), "/tmp/out.png");
  EXPECT_EQ(config.SnapshotFrames(), 30);
}

TEST(CommandLineParserTest, CustomFieldDimensions) {
  std::vector<const char*> args = {"simple_viewer", "-l", "60.0", "-w", "40.0"};
  auto config =
      CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));

  EXPECT_FLOAT_EQ(config.FieldLengthM(), 60.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 40.0f);
}

TEST(CommandLineParserTest, StadiumFlags) {
  {
    std::vector<const char*> args = {"simple_viewer", "--fifa"};
    auto config =
        CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
    EXPECT_FLOAT_EQ(config.FieldLengthM(), 105.0f);
    EXPECT_FLOAT_EQ(config.FieldWidthM(), 68.0f);
  }
  {
    std::vector<const char*> args = {"simple_viewer", "--nba"};
    auto config =
        CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
    EXPECT_FLOAT_EQ(config.FieldLengthM(), 28.65f);
    EXPECT_FLOAT_EQ(config.FieldWidthM(), 15.24f);
  }
  {
    std::vector<const char*> args = {"simple_viewer", "--standard"};
    auto config =
        CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
    EXPECT_FLOAT_EQ(config.FieldLengthM(), 100.0f);
    EXPECT_FLOAT_EQ(config.FieldWidthM(), 100.0f);
  }
}

TEST(CommandLineParserTest, SnapshotDurationFlag) {
  std::vector<const char*> args = {"simple_viewer", "--duration", "2.5"};
  auto config =
      CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
  EXPECT_FLOAT_EQ(config.SnapshotDurationS(), 2.5f);
}

TEST(CommandLineParserTest, HelpFlag) {
  std::vector<const char*> args = {"simple_viewer", "--help"};
  auto config =
      CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
  EXPECT_TRUE(config.HelpRequested());
}

TEST(CommandLineParserTest, InvalidNumericArgumentsSetErrorFlag) {
  std::vector<const char*> args = {"simple_viewer", "--length", "invalid_number"};
  auto config =
      CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
  EXPECT_TRUE(config.Error());
  EXPECT_FALSE(config.ErrorMsg().empty());
}

SimpleViewConfig ParseArgs(std::vector<const char*> args) {
  return CommandLineParser::Parse(static_cast<int>(args.size()), const_cast<char**>(args.data()));
}

TEST(CommandLineParserTest, UnknownOptionSetsErrorFlag) {
  auto config = ParseArgs({"simple_viewer", "--bogus-flag"});
  EXPECT_TRUE(config.Error());
  EXPECT_NE(config.ErrorMsg().find("--bogus-flag"), std::string::npos);

  EXPECT_TRUE(ParseArgs({"simple_viewer", "positional"}).Error());
}

TEST(CommandLineParserTest, MissingOptionValueSetsErrorFlag) {
  for (const char* opt :
       {"--endpoint", "-e", "--length", "-w", "--snapshot", "--frames", "--duration"}) {
    auto config = ParseArgs({"simple_viewer", opt});
    EXPECT_TRUE(config.Error()) << opt;
  }
}

TEST(CommandLineParserTest, RejectsTrailingGarbageAndNonPositiveDimensions) {
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--length", "12abc"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--frames", "3x"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--width", "0"}).Error());
  EXPECT_TRUE(ParseArgs({"simple_viewer", "--length", "-5"}).Error());
}

TEST(CommandLineParserTest, CustomDimensionsUpdateStadiumClassification) {
  auto custom = ParseArgs({"simple_viewer", "-l", "60.0", "-w", "40.0"});
  EXPECT_FALSE(custom.Error());
  EXPECT_EQ(custom.StadiumFlag(), "--custom");
  EXPECT_NE(custom.StadiumName().find("60x40"), std::string::npos);

  auto fifa = ParseArgs({"simple_viewer", "--length", "105", "--width", "68"});
  EXPECT_EQ(fifa.StadiumFlag(), "--fifa");
  EXPECT_FLOAT_EQ(fifa.ScalePxPerM(), 10.0f);

  // A dimension after a preset turns it into a custom pitch (no FIFA markings on 50x68m).
  auto overridden = ParseArgs({"simple_viewer", "--fifa", "--length", "50"});
  EXPECT_FLOAT_EQ(overridden.FieldLengthM(), 50.0f);
  EXPECT_FLOAT_EQ(overridden.FieldWidthM(), 68.0f);
  EXPECT_EQ(overridden.StadiumFlag(), "--custom");
}

TEST(CommandLineParserTest, ShortEndpointFlag) {
  auto config = ParseArgs({"simple_viewer", "-e", "ipc:///tmp/x.ipc"});
  EXPECT_FALSE(config.Error());
  EXPECT_EQ(config.Endpoint(), "ipc:///tmp/x.ipc");
}

TEST(CommandLineParserTest, PrintUsageAndStandaloneWrappers) {
  testing::internal::CaptureStdout();
  CommandLineParser::PrintUsage("simple_viewer");
  std::string output = testing::internal::GetCapturedStdout();
  EXPECT_NE(output.find("Kinexon Simple 2D Pitch Visualizer"), std::string::npos);

  testing::internal::CaptureStdout();
  PrintViewerUsage("test_prog");
  std::string wrapper_output = testing::internal::GetCapturedStdout();
  EXPECT_NE(wrapper_output.find("test_prog"), std::string::npos);

  std::vector<const char*> args = {"test_prog", "--fifa"};
  auto config =
      ParseSimpleViewerCommandLine(static_cast<int>(args.size()), const_cast<char**>(args.data()));
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 105.0f);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
