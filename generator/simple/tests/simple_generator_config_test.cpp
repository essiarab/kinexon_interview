// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimpleGeneratorConfig.

#include "simple_generator_config.h"

#include <gtest/gtest.h>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace kinexon {
namespace {

TEST(SimpleGeneratorConfigTest, DefaultConstructorValues) {
  SimpleGeneratorConfig cfg;
  EXPECT_FALSE(cfg.Error());
  EXPECT_FALSE(cfg.HelpRequested());
  EXPECT_EQ(cfg.Endpoint(), "tcp://*:5556");
  EXPECT_EQ(cfg.NumPlayers(), 10ULL);
  EXPECT_EQ(cfg.FrequencyHz(), 10);
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), 100.0f);
  EXPECT_TRUE(cfg.ErrorMsg().empty());
}

TEST(SimpleGeneratorConfigTest, SettersEnforceInvariants) {
  SimpleGeneratorConfig cfg;
  cfg.SetEndpoint("ipc:///tmp/test.ipc");
  EXPECT_EQ(cfg.Endpoint(), "ipc:///tmp/test.ipc");

  // NumPlayers clamping
  cfg.SetNumPlayers(0);
  EXPECT_EQ(cfg.NumPlayers(), 1ULL);
  cfg.SetNumPlayers(25);
  EXPECT_EQ(cfg.NumPlayers(), 25ULL);

  // FrequencyHz clamping
  cfg.SetFrequencyHz(0);
  EXPECT_EQ(cfg.FrequencyHz(), 1);
  cfg.SetFrequencyHz(-10);
  EXPECT_EQ(cfg.FrequencyHz(), 1);
  cfg.SetFrequencyHz(50);
  EXPECT_EQ(cfg.FrequencyHz(), 50);

  // Field dimensions clamping
  cfg.SetFieldDimensions(0.0f, -5.0f);
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), kFieldMax);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), kFieldMax);

  cfg.SetFieldDimensions(105.0f, 68.0f);
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), 68.0f);

  cfg.SetFieldLengthM(-1.0f);
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), kFieldMax);
  cfg.SetFieldLengthM(120.0f);
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), 120.0f);

  cfg.SetFieldWidthM(-1.0f);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), kFieldMax);
  cfg.SetFieldWidthM(80.0f);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), 80.0f);

  // Error and Help
  cfg.SetHelpRequested(true);
  EXPECT_TRUE(cfg.HelpRequested());

  cfg.SetError("Custom failure");
  EXPECT_TRUE(cfg.Error());
  EXPECT_EQ(cfg.ErrorMsg(), "Custom failure");

  cfg.ClearError();
  EXPECT_FALSE(cfg.Error());
  EXPECT_TRUE(cfg.ErrorMsg().empty());
}

TEST(SimpleGeneratorConfigTest, CommandLineParserDefaults) {
  char* argv[] = {const_cast<char*>("simple")};
  const auto cfg = SimpleGeneratorConfig::FromCommandLine(1, argv);
  EXPECT_FALSE(cfg.Error());
  EXPECT_FALSE(cfg.HelpRequested());
  EXPECT_EQ(cfg.Endpoint(), "tcp://*:5556");
  EXPECT_EQ(cfg.NumPlayers(), 10ULL);
  EXPECT_EQ(cfg.FrequencyHz(), 10);
}

TEST(SimpleGeneratorConfigTest, CommandLineParserRejectsPositionalArguments) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("tcp://*:5556")};
  const auto cfg = SimpleGeneratorConfig::FromCommandLine(2, argv);
  EXPECT_TRUE(cfg.Error());
  EXPECT_NE(cfg.ErrorMsg().find("positional"), std::string::npos);
}

TEST(SimpleGeneratorConfigTest, CommandLineParserCustomFlags) {
  char* argv[] = {const_cast<char*>("simple"),
                  const_cast<char*>("-e"),
                  const_cast<char*>("tcp://127.0.0.1:9999"),
                  const_cast<char*>("-n"),
                  const_cast<char*>("22"),
                  const_cast<char*>("-r"),
                  const_cast<char*>("20"),
                  const_cast<char*>("-l"),
                  const_cast<char*>("105.0"),
                  const_cast<char*>("-w"),
                  const_cast<char*>("68.0")};
  const auto cfg = SimpleGeneratorConfig::FromCommandLine(11, argv);
  EXPECT_FALSE(cfg.Error());
  EXPECT_EQ(cfg.Endpoint(), "tcp://127.0.0.1:9999");
  EXPECT_EQ(cfg.NumPlayers(), 22ULL);
  EXPECT_EQ(cfg.FrequencyHz(), 20);
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), 68.0f);
}

TEST(SimpleGeneratorConfigTest, CommandLineParserHelpFlag) {
  char* argv_short[] = {const_cast<char*>("simple"), const_cast<char*>("-h")};
  const auto cfg_short = SimpleGeneratorConfig::FromCommandLine(2, argv_short);
  EXPECT_TRUE(cfg_short.HelpRequested());
  EXPECT_FALSE(cfg_short.Error());

  char* argv_long[] = {const_cast<char*>("simple"), const_cast<char*>("--help")};
  const auto cfg_long = SimpleGeneratorConfig::FromCommandLine(2, argv_long);
  EXPECT_TRUE(cfg_long.HelpRequested());
  EXPECT_FALSE(cfg_long.Error());
}

TEST(SimpleGeneratorConfigTest, CommandLineParserRejectsMissingFlagValues) {
  char* argv_e[] = {const_cast<char*>("simple"), const_cast<char*>("-e")};
  EXPECT_TRUE(SimpleGeneratorConfig::FromCommandLine(2, argv_e).Error());

  char* argv_n[] = {const_cast<char*>("simple"), const_cast<char*>("-n")};
  EXPECT_TRUE(SimpleGeneratorConfig::FromCommandLine(2, argv_n).Error());

  char* argv_r[] = {const_cast<char*>("simple"), const_cast<char*>("-r")};
  EXPECT_TRUE(SimpleGeneratorConfig::FromCommandLine(2, argv_r).Error());

  char* argv_l[] = {const_cast<char*>("simple"), const_cast<char*>("-l")};
  EXPECT_TRUE(SimpleGeneratorConfig::FromCommandLine(2, argv_l).Error());

  char* argv_w[] = {const_cast<char*>("simple"), const_cast<char*>("-w")};
  EXPECT_TRUE(SimpleGeneratorConfig::FromCommandLine(2, argv_w).Error());
}

TEST(SimpleGeneratorConfigTest, CommandLineParserRejectsInvalidNumbers) {
  const std::vector<std::vector<const char*>> cases = {
      {"simple", "--length", "abc"}, {"simple", "--width", "12m"},
      {"simple", "-l", "0"},         {"simple", "-w", "-3"},
      {"simple", "-l", "inf"},       {"simple", "-n", "-1"},
      {"simple", "-n", "0"},         {"simple", "-n", "abc"},
      {"simple", "-n", "5x"},        {"simple", "-n", "99999999999999999999"},
      {"simple", "-n", "10001"},     {"simple", "-r", "0"},
      {"simple", "-r", "1001"},      {"simple", "-r", "fast"}};
  for (const auto& args : cases) {
    const auto cfg = SimpleGeneratorConfig::FromCommandLine(static_cast<int>(args.size()),
                                                            const_cast<char**>(args.data()));
    EXPECT_TRUE(cfg.Error()) << args[1] << " " << args[2];
    EXPECT_FALSE(cfg.ErrorMsg().empty());
  }
}

TEST(SimpleGeneratorConfigTest, CommandLineParserAcceptsBoundaryValues) {
  std::vector<const char*> args = {"simple", "-n", "10000", "-r", "1000", "-l", "28.65"};
  const auto cfg = SimpleGeneratorConfig::FromCommandLine(static_cast<int>(args.size()),
                                                          const_cast<char**>(args.data()));
  EXPECT_FALSE(cfg.Error());
  EXPECT_EQ(cfg.NumPlayers(), kMaxPlayers);
  EXPECT_EQ(cfg.FrequencyHz(), kMaxFrequencyHz);
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), 28.65f);
}

TEST(SimpleGeneratorConfigTest, CommandLineParserIgnoresStadiumPresets) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("--fifa"),
                  const_cast<char*>("--nba"), const_cast<char*>("--standard")};
  const auto cfg = SimpleGeneratorConfig::FromCommandLine(4, argv);
  EXPECT_FALSE(cfg.Error());
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), kFieldMax);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), kFieldMax);
}

TEST(SimpleGeneratorConfigTest, PrintUsageOutput) {
  std::stringstream buffer;
  std::streambuf* old_cout = std::cout.rdbuf(buffer.rdbuf());

  SimpleGeneratorConfig::PrintUsage("./bin/simple");

  std::cout.rdbuf(old_cout);

  const std::string output = buffer.str();
  EXPECT_NE(output.find("Kinexon Simple LPS Telemetry Generator"), std::string::npos);
  EXPECT_NE(output.find("Usage: ./bin/simple [OPTIONS]"), std::string::npos);
  EXPECT_NE(output.find("-e, --endpoint <url>"), std::string::npos);
  EXPECT_NE(output.find("-n, --players <count>"), std::string::npos);
  EXPECT_NE(output.find("-r, --rate <hz>"), std::string::npos);
  EXPECT_NE(output.find("-h, --help"), std::string::npos);
  EXPECT_NE(output.find("Examples:"), std::string::npos);
}

TEST(SimpleGeneratorConfigTest, CommandLineParserMissingDimensionValueForEveryAlias) {
  const std::vector<std::pair<std::string, std::string>> cases = {
      {"-l", "requires length in meters"},
      {"--length", "requires length in meters"},
      {"--field-length", "requires length in meters"},
      {"--field_length", "requires length in meters"},
      {"-w", "requires width in meters"},
      {"--width", "requires width in meters"},
      {"--field-width", "requires width in meters"},
      {"--field_width", "requires width in meters"}};
  for (const auto& [flag, message] : cases) {
    char* argv[] = {const_cast<char*>("simple"), const_cast<char*>(flag.c_str())};
    const auto cfg = SimpleGeneratorConfig::FromCommandLine(2, argv);
    EXPECT_TRUE(cfg.Error()) << flag;
    EXPECT_NE(cfg.ErrorMsg().find(message), std::string::npos) << flag;
  }
}

}  // namespace
}  // namespace kinexon
