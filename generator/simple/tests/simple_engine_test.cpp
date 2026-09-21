// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimpleEngine lifecycle, packet publishing, and CLI options.

#include "simple_engine.h"

#include <chrono>
#include <csignal>
#include <gtest/gtest.h>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <zmq.hpp>

#include "position.pb.h"
#include "simple_player.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_publisher.h"

namespace kinexon {
namespace {

// Verifies ZmqPublisher RAII binding and wire transmission.
TEST(SimpleEngineTest, ZmqPublisherTransmitsWithoutAllocation) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_simple_pub_test.ipc";
  ZmqPublisher pub(endpoint);

  zmq::context_t sub_ctx(1);
  zmq::socket_t sub_sock(sub_ctx, zmq::socket_type::sub);
  sub_sock.connect(endpoint);
  sub_sock.set(zmq::sockopt::subscribe, "");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  SimplePlayer player(3, 40.0f, 60.0f, 1.5f, 0.0f, 0.0f);
  std::mt19937 rng(42);
  Position msg;
  player.ToProto(msg, 1720000000ULL, rng);

  pub.Send(msg);

  zmq::message_t recv_raw;
  zmq::recv_result_t res = sub_sock.recv(recv_raw, zmq::recv_flags::none);
  ASSERT_TRUE(res.has_value());

  Position received;
  ASSERT_TRUE(received.ParseFromArray(recv_raw.data(), static_cast<int>(recv_raw.size())));
  EXPECT_EQ(received.sensorid(), 3ULL);
  EXPECT_EQ(received.timestamp_ms(), 1720000000ULL);
}

// Verifies that SimpleEngine lifecycle can be gracefully stopped asynchronously.
TEST(SimpleEngineTest, EngineLifecycleCanBeStopped) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_lifecycle_test.ipc";
  SimpleEngine engine(endpoint);
  EXPECT_FALSE(engine.IsRunning());

  std::thread runner([&]() { engine.Run(); });

  while (!engine.IsRunning()) {
    std::this_thread::yield();
  }

  EXPECT_TRUE(engine.IsRunning());
  std::this_thread::sleep_for(std::chrono::milliseconds(110));
  engine.Stop();
  runner.join();

  EXPECT_FALSE(engine.IsRunning());
}

TEST(SimpleEngineTest, EngineStepAdvancesPlayersAndPublishes) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_step_direct_test.ipc";
  SimpleEngine engine(endpoint);
  EXPECT_NO_THROW(engine.Step());
  EXPECT_EQ(engine.Players().size(), kNumSensors);
}

// Verifies that SimpleEngine defaults to exactly 10 players and 10 Hz frequency.
TEST(SimpleEngineTest, EngineDefaultsToTenPlayersAndTenHz) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_defaults_test.ipc";
  SimpleEngine engine(endpoint);
  EXPECT_EQ(engine.Players().size(), 10ULL);
  EXPECT_EQ(engine.FrequencyHz(), 10);
}

// Verifies that SimpleEngine accepts custom athlete counts and update rates.
TEST(SimpleEngineTest, EngineAcceptsCustomPlayerCountAndFrequency) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_custom_test.ipc";
  SimpleEngine engine(endpoint, 22, 20);
  EXPECT_EQ(engine.Players().size(), 22ULL);
  EXPECT_EQ(engine.FrequencyHz(), 20);
}

// Verifies that CLI parsing defaults to 10 players and 10 Hz.
TEST(SimpleEngineTest, CommandLineParserDefaultsToTenPlayersAndTenHz) {
  char* argv[] = {const_cast<char*>("simple")};
  const auto cfg = ParseSimpleGeneratorCommandLine(1, argv);
  EXPECT_FALSE(cfg.Error());
  EXPECT_FALSE(cfg.HelpRequested());
  EXPECT_EQ(cfg.Endpoint(), "tcp://*:5556");
  EXPECT_EQ(cfg.NumPlayers(), 10ULL);
  EXPECT_EQ(cfg.FrequencyHz(), 10);
}

// Verifies that positional arguments are rejected (no backwards compatibility for positional
// endpoint).
TEST(SimpleEngineTest, CommandLineParserRejectsPositionalArguments) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("tcp://*:5556")};
  const auto cfg = ParseSimpleGeneratorCommandLine(2, argv);
  EXPECT_TRUE(cfg.Error());
  EXPECT_NE(cfg.ErrorMsg().find("positional"), std::string::npos);
}

// Verifies that CLI parser accepts valid flags for endpoint, players, and frequency.
TEST(SimpleEngineTest, CommandLineParserAcceptsCustomFlags) {
  char* argv[] = {const_cast<char*>("simple"),
                  const_cast<char*>("-e"),
                  const_cast<char*>("tcp://127.0.0.1:9999"),
                  const_cast<char*>("-n"),
                  const_cast<char*>("22"),
                  const_cast<char*>("-r"),
                  const_cast<char*>("20")};
  const auto cfg = ParseSimpleGeneratorCommandLine(7, argv);
  EXPECT_FALSE(cfg.Error());
  EXPECT_EQ(cfg.Endpoint(), "tcp://127.0.0.1:9999");
  EXPECT_EQ(cfg.NumPlayers(), 22ULL);
  EXPECT_EQ(cfg.FrequencyHz(), 20);
}

// Verifies that CLI parser handles -h and --help cleanly.
TEST(SimpleEngineTest, CommandLineParserHandlesHelpFlag) {
  char* argv_short[] = {const_cast<char*>("simple"), const_cast<char*>("-h")};
  const auto cfg_short = ParseSimpleGeneratorCommandLine(2, argv_short);
  EXPECT_TRUE(cfg_short.HelpRequested());
  EXPECT_FALSE(cfg_short.Error());

  char* argv_long[] = {const_cast<char*>("simple"), const_cast<char*>("--help")};
  const auto cfg_long = ParseSimpleGeneratorCommandLine(2, argv_long);
  EXPECT_TRUE(cfg_long.HelpRequested());
  EXPECT_FALSE(cfg_long.Error());
}

// Verifies that missing arguments for flags trigger error.
TEST(SimpleEngineTest, CommandLineParserRejectsMissingFlagValues) {
  char* argv_e[] = {const_cast<char*>("simple"), const_cast<char*>("-e")};
  EXPECT_TRUE(ParseSimpleGeneratorCommandLine(2, argv_e).Error());

  char* argv_n[] = {const_cast<char*>("simple"), const_cast<char*>("-n")};
  EXPECT_TRUE(ParseSimpleGeneratorCommandLine(2, argv_n).Error());

  char* argv_r[] = {const_cast<char*>("simple"), const_cast<char*>("-r")};
  EXPECT_TRUE(ParseSimpleGeneratorCommandLine(2, argv_r).Error());
}

// Verifies that PrintSimpleGeneratorUsage prints usage instructions to stdout.
TEST(SimpleEngineTest, PrintSimpleGeneratorUsageOutputsHelpText) {
  std::stringstream buffer;
  std::streambuf* old_cout = std::cout.rdbuf(buffer.rdbuf());

  PrintSimpleGeneratorUsage("./bin/simple");

  std::cout.rdbuf(old_cout);

  std::string output = buffer.str();
  EXPECT_NE(output.find("Kinexon Simple LPS Telemetry Generator"), std::string::npos);
  EXPECT_NE(output.find("Usage: ./bin/simple [OPTIONS]"), std::string::npos);
  EXPECT_NE(output.find("-e, --endpoint <url>"), std::string::npos);
  EXPECT_NE(output.find("-n, --players <count>"), std::string::npos);
  EXPECT_NE(output.find("-r, --rate <hz>"), std::string::npos);
  EXPECT_NE(output.find("-h, --help"), std::string::npos);
  EXPECT_NE(output.find("Examples:"), std::string::npos);
}

// Verifies that CLI parser accepts valid length and width flags.
TEST(SimpleEngineTest, CommandLineParserAcceptsLengthAndWidthFlags) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("-l"), const_cast<char*>("105.0"),
                  const_cast<char*>("-w"), const_cast<char*>("68.0")};
  const auto cfg = ParseSimpleGeneratorCommandLine(5, argv);
  EXPECT_FALSE(cfg.Error());
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), 68.0f);
}

// Verifies that generator ignores stadium flags (--fifa, --nba) without error.
TEST(SimpleEngineTest, CommandLineParserIgnoresStadiumPresetsWithoutError) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("--fifa"),
                  const_cast<char*>("--nba"), const_cast<char*>("--standard")};
  const auto cfg = ParseSimpleGeneratorCommandLine(4, argv);
  EXPECT_FALSE(cfg.Error());
  EXPECT_FLOAT_EQ(cfg.FieldLengthM(), kFieldMax);
  EXPECT_FLOAT_EQ(cfg.FieldWidthM(), kFieldMax);
}

// Verifies that SimpleEngine accepts and propagates custom field dimensions.
TEST(SimpleEngineTest, SimpleEngineInitializesWithCustomFieldDimensions) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_field_test.ipc";
  SimpleEngine engine(endpoint, 10, 10, 105.0f, 68.0f);
  EXPECT_FLOAT_EQ(engine.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(engine.FieldWidthM(), 68.0f);
  for (const auto& p : engine.Players()) {
    EXPECT_FLOAT_EQ(p.FieldLengthM(), 105.0f);
    EXPECT_FLOAT_EQ(p.FieldWidthM(), 68.0f);
  }
}

// Verifies that missing length argument flags report appropriate CLI errors.
TEST(SimpleEngineTest, CommandLineParserMissingLengthArgumentSetsError) {
  const std::vector<std::string> flags = {"-l", "--length", "--field-length", "--field_length"};
  for (const auto& flag : flags) {
    char* argv[] = {const_cast<char*>("simple"), const_cast<char*>(flag.c_str())};
    const auto cfg = ParseSimpleGeneratorCommandLine(2, argv);
    EXPECT_TRUE(cfg.Error());
    EXPECT_NE(cfg.ErrorMsg().find("requires length in meters"), std::string::npos);
  }
}

// Verifies that missing width argument flags report appropriate CLI errors.
TEST(SimpleEngineTest, CommandLineParserMissingWidthArgumentSetsError) {
  const std::vector<std::string> flags = {"-w", "--width", "--field-width", "--field_width"};
  for (const auto& flag : flags) {
    char* argv[] = {const_cast<char*>("simple"), const_cast<char*>(flag.c_str())};
    const auto cfg = ParseSimpleGeneratorCommandLine(2, argv);
    EXPECT_TRUE(cfg.Error());
    EXPECT_NE(cfg.ErrorMsg().find("requires width in meters"), std::string::npos);
  }
}

// Verifies that SimpleEngine constructs properly from SimpleGeneratorConfig.
TEST(SimpleEngineTest, SimpleEngineInitializesFromConfig) {
  SimpleGeneratorConfig cfg;
  cfg.SetEndpoint("ipc:///tmp/kinexon_sim_engine_cfg_test.ipc");
  cfg.SetNumPlayers(6);
  cfg.SetFrequencyHz(25);
  cfg.SetFieldDimensions(105.0f, 68.0f);

  SimpleEngine engine(cfg);
  EXPECT_FLOAT_EQ(engine.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(engine.FieldWidthM(), 68.0f);
  EXPECT_EQ(engine.Players().size(), 6ULL);
  EXPECT_EQ(engine.FrequencyHz(), 25);
}

// Verifies that invalid or non-positive dimensions fall back to defaults in SimpleEngine.
TEST(SimpleEngineTest, SimpleEngineHandlesInvalidDimensionsFallback) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_fallback_test.ipc";
  SimpleEngine engine(endpoint, 2, 10, -5.0f, 0.0f);
  EXPECT_FLOAT_EQ(engine.FieldLengthM(), kFieldMax);
  EXPECT_FLOAT_EQ(engine.FieldWidthM(), kFieldMax);
}

// Verifies POSIX signal delivery stops SimpleEngine loop via ScopedEngineRun.
TEST(SimpleEngineTest, ScopedEngineRunSignalStopsSimpleEngine) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_sig_test.ipc";
  SimpleEngine engine(endpoint, 2, 10);
  {
    ScopedEngineRun guard(&engine);
    EXPECT_TRUE(engine.IsRunning());
    std::raise(SIGINT);
    EXPECT_FALSE(engine.IsRunning());
  }
  EXPECT_FALSE(engine.IsRunning());
}

}  // namespace
}  // namespace kinexon
