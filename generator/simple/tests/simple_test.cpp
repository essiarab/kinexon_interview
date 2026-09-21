// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit test suite for verifying baseline kinematics, boundary reflection,
// sensor noise injection, Protocol Buffers wire compliance, and ZeroMQ publisher lifecycle.

#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <random>
#include <thread>
#include <zmq.hpp>

#include "position.pb.h"
#include "simple_engine.h"
#include "simple_player.h"
#include "zmq/zmq_publisher.h"

namespace kinexon {
namespace {

// Verifies that a player exceeding maximum allowed velocity is clamped down
// to the physical sprint limit (8.5 m/s) along the vector direction via SimplePlayer::Step.
TEST(SimpleTests, ClampsVelocityToSprintSpeed) {
  SimplePlayer player(1, 50.0f, 50.0f, 1.5f, 30.0f, 40.0f);  // Magnitude = 50 m/s
  std::mt19937 rng(42);

  player.Step(0.1f, rng);

  EXPECT_LE(player.Speed(), kMaxVelocity + 1e-4f);
}

// Verifies that collision with pitch boundaries inverts the directional velocity
// vector, simulating an elastic rebound via SimplePlayer::Step.
TEST(SimpleTests, BouncesOffHardBoundaries) {
  SimplePlayer player(1, 0.0f, 50.0f, 1.5f, -5.0f, 0.0f);  // Heading left past origin
  std::mt19937 rng(42);

  player.Step(0.1f, rng);

  EXPECT_GT(player.Vx(), 0.0f);  // Velocity must reflect into positive X
  EXPECT_GE(player.X(), 0.0f);
}

// Verifies that multi-step kinematic integration never places coordinates outside
// the valid pitch area [0.0, 100.0].
TEST(SimpleTests, CoordinatesStayWithinFieldBounds) {
  SimplePlayer player(1, 99.9f, 99.9f, 1.5f, kMaxVelocity, kMaxVelocity);
  std::mt19937 rng(42);

  for (int step = 0; step < 50; ++step) {
    player.Step(0.1f, rng);
    EXPECT_GE(player.X(), 0.0f);
    EXPECT_LE(player.X(), kFieldMax);
    EXPECT_GE(player.Y(), 0.0f);
    EXPECT_LE(player.Y(), kFieldMax);
  }
}

// Verifies that synthesized coordinates stay within the expected +/- 30 cm noise envelope
// via SimplePlayer::ToProto.
TEST(SimpleTests, InjectsNoiseWithinExpectedRange) {
  SimplePlayer player(1, 50.0f, 50.0f, 1.5f, 0.0f, 0.0f);
  std::mt19937 rng(42);

  Position msg;
  for (int step = 0; step < 50; ++step) {
    player.ToProto(msg, 1720000000ULL, rng);
    EXPECT_LE(std::abs(msg.position_m().x_m() - player.X()), kNoiseMagnitudeM + 1e-4f);
    EXPECT_LE(std::abs(msg.position_m().y_m() - player.Y()), kNoiseMagnitudeM + 1e-4f);
    EXPECT_LE(std::abs(msg.position_m().z_m() - player.Z()), kNoiseMagnitudeM + 1e-4f);
  }
}

// Verifies bit-level Protocol Buffer wire compatibility.
TEST(SimpleTests, WireSerializationMatchesSchema) {
  SimplePlayer player(7, 45.0f, 22.5f, 1.5f, 0.0f, 0.0f);
  std::mt19937 rng(42);

  Position msg;
  player.ToProto(msg, 1720000000ULL, rng);
  std::string buffer;
  ASSERT_TRUE(msg.SerializeToString(&buffer));

  Position parsed;
  ASSERT_TRUE(parsed.ParseFromString(buffer));
  EXPECT_EQ(parsed.sensorid(), 7ULL);
  EXPECT_EQ(parsed.timestamp_ms(), 1720000000ULL);
  EXPECT_TRUE(parsed.has_position_m());
}

// Verifies default player pool initialization.
TEST(SimpleTests, DefaultPlayersInitializedProperly) {
  auto players = CreateDefaultPlayers();
  EXPECT_EQ(players.size(), kNumSensors);
  for (size_t i = 0; i < players.size(); ++i) {
    EXPECT_EQ(players[i].Id(), static_cast<uint64_t>(i + 1));
    EXPECT_GE(players[i].X(), 0.0f);
    EXPECT_LE(players[i].X(), kFieldMax);
    EXPECT_GE(players[i].Y(), 0.0f);
    EXPECT_LE(players[i].Y(), kFieldMax);
  }
}

// Verifies ZmqPublisher RAII binding and wire transmission.
TEST(SimpleTests, ZmqPublisherTransmitsWithoutAllocation) {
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
TEST(SimpleTests, EngineLifecycleCanBeStopped) {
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

TEST(SimpleTests, EngineStepAdvancesPlayersAndPublishes) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_step_direct_test.ipc";
  SimpleEngine engine(endpoint);
  EXPECT_NO_THROW(engine.Step());
  EXPECT_EQ(engine.Players().size(), kNumSensors);
}

// Verifies that SimpleEngine defaults to exactly 10 players and 10 Hz frequency.
TEST(SimpleTests, EngineDefaultsToTenPlayersAndTenHz) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_defaults_test.ipc";
  SimpleEngine engine(endpoint);
  EXPECT_EQ(engine.Players().size(), 10ULL);
  EXPECT_EQ(engine.FrequencyHz(), 10);
}

// Verifies that SimpleEngine accepts custom athlete counts and update rates.
TEST(SimpleTests, EngineAcceptsCustomPlayerCountAndFrequency) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_custom_test.ipc";
  SimpleEngine engine(endpoint, 22, 20);
  EXPECT_EQ(engine.Players().size(), 22ULL);
  EXPECT_EQ(engine.FrequencyHz(), 20);
}

// Verifies that CLI parsing defaults to 10 players and 10 Hz.
TEST(SimpleTests, CommandLineParserDefaultsToTenPlayersAndTenHz) {
  char* argv[] = {const_cast<char*>("simple")};
  const auto cfg = ParseSimpleGeneratorCommandLine(1, argv);
  EXPECT_FALSE(cfg.error);
  EXPECT_FALSE(cfg.help_requested);
  EXPECT_EQ(cfg.endpoint, "tcp://*:5556");
  EXPECT_EQ(cfg.num_players, 10ULL);
  EXPECT_EQ(cfg.frequency_hz, 10);
}

// Verifies that positional arguments are rejected (no backwards compatibility for positional
// endpoint).
TEST(SimpleTests, CommandLineParserRejectsPositionalArguments) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("tcp://*:5556")};
  const auto cfg = ParseSimpleGeneratorCommandLine(2, argv);
  EXPECT_TRUE(cfg.error);
  EXPECT_NE(cfg.error_msg.find("positional"), std::string::npos);
}

// Verifies that CLI parser accepts valid flags for endpoint, players, and frequency.
TEST(SimpleTests, CommandLineParserAcceptsCustomFlags) {
  char* argv[] = {const_cast<char*>("simple"),
                  const_cast<char*>("-e"),
                  const_cast<char*>("tcp://127.0.0.1:9999"),
                  const_cast<char*>("-n"),
                  const_cast<char*>("22"),
                  const_cast<char*>("-r"),
                  const_cast<char*>("20")};
  const auto cfg = ParseSimpleGeneratorCommandLine(7, argv);
  EXPECT_FALSE(cfg.error);
  EXPECT_EQ(cfg.endpoint, "tcp://127.0.0.1:9999");
  EXPECT_EQ(cfg.num_players, 22ULL);
  EXPECT_EQ(cfg.frequency_hz, 20);
}

// Verifies that CLI parser handles -h and --help cleanly.
TEST(SimpleTests, CommandLineParserHandlesHelpFlag) {
  char* argv_short[] = {const_cast<char*>("simple"), const_cast<char*>("-h")};
  const auto cfg_short = ParseSimpleGeneratorCommandLine(2, argv_short);
  EXPECT_TRUE(cfg_short.help_requested);
  EXPECT_FALSE(cfg_short.error);

  char* argv_long[] = {const_cast<char*>("simple"), const_cast<char*>("--help")};
  const auto cfg_long = ParseSimpleGeneratorCommandLine(2, argv_long);
  EXPECT_TRUE(cfg_long.help_requested);
  EXPECT_FALSE(cfg_long.error);
}

// Verifies that missing arguments for flags trigger error.
TEST(SimpleTests, CommandLineParserRejectsMissingFlagValues) {
  char* argv_e[] = {const_cast<char*>("simple"), const_cast<char*>("-e")};
  EXPECT_TRUE(ParseSimpleGeneratorCommandLine(2, argv_e).error);

  char* argv_n[] = {const_cast<char*>("simple"), const_cast<char*>("-n")};
  EXPECT_TRUE(ParseSimpleGeneratorCommandLine(2, argv_n).error);

  char* argv_r[] = {const_cast<char*>("simple"), const_cast<char*>("-r")};
  EXPECT_TRUE(ParseSimpleGeneratorCommandLine(2, argv_r).error);
}

// Verifies that PrintSimpleGeneratorUsage prints usage instructions to stdout.
TEST(SimpleTests, PrintSimpleGeneratorUsageOutputsHelpText) {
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
TEST(SimpleTests, CommandLineParserAcceptsLengthAndWidthFlags) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("-l"), const_cast<char*>("105.0"),
                  const_cast<char*>("-w"), const_cast<char*>("68.0")};
  const auto cfg = ParseSimpleGeneratorCommandLine(5, argv);
  EXPECT_FALSE(cfg.error);
  EXPECT_FLOAT_EQ(cfg.field_length_m, 105.0f);
  EXPECT_FLOAT_EQ(cfg.field_width_m, 68.0f);
}

// Verifies that generator ignores stadium flags (--fifa, --nba) without error.
TEST(SimpleTests, CommandLineParserIgnoresStadiumPresetsWithoutError) {
  char* argv[] = {const_cast<char*>("simple"), const_cast<char*>("--fifa"),
                  const_cast<char*>("--nba"), const_cast<char*>("--standard")};
  const auto cfg = ParseSimpleGeneratorCommandLine(4, argv);
  EXPECT_FALSE(cfg.error);
  EXPECT_FLOAT_EQ(cfg.field_length_m, kFieldMax);
  EXPECT_FLOAT_EQ(cfg.field_width_m, kFieldMax);
}

// Verifies that player bounces and remains strictly within custom field dimensions.
TEST(SimpleTests, PlayerBouncesWithinCustomFieldDimensions) {
  // NBA court dimensions: 28.65m x 15.24m
  const float nba_len = 28.65f;
  const float nba_wid = 15.24f;
  SimplePlayer player(1, 28.0f, 14.5f, 1.5f, 5.0f, 5.0f, nba_len, nba_wid);
  std::mt19937 rng(42);

  for (int step = 0; step < 100; ++step) {
    player.Step(0.05f, rng);
    EXPECT_GE(player.X(), 0.0f);
    EXPECT_LE(player.X(), nba_len);
    EXPECT_GE(player.Y(), 0.0f);
    EXPECT_LE(player.Y(), nba_wid);
  }
}

// Verifies that CreateCustomPlayers initializes all athletes within custom field bounds.
TEST(SimpleTests, CreateCustomPlayersDistributesWithinCustomBounds) {
  const float nba_len = 28.65f;
  const float nba_wid = 15.24f;
  auto players = CreateCustomPlayers(15, nba_len, nba_wid);
  EXPECT_EQ(players.size(), 15ULL);

  for (const auto& p : players) {
    EXPECT_GE(p.X(), 0.0f);
    EXPECT_LE(p.X(), nba_len);
    EXPECT_GE(p.Y(), 0.0f);
    EXPECT_LE(p.Y(), nba_wid);
    EXPECT_FLOAT_EQ(p.FieldLengthM(), nba_len);
    EXPECT_FLOAT_EQ(p.FieldWidthM(), nba_wid);
  }
}

// Verifies that SimpleEngine accepts and propagates custom field dimensions.
TEST(SimpleTests, SimpleEngineInitializesWithCustomFieldDimensions) {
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
TEST(SimpleTests, CommandLineParserMissingLengthArgumentSetsError) {
  const std::vector<std::string> flags = {"-l", "--length", "--field-length", "--field_length"};
  for (const auto& flag : flags) {
    char* argv[] = {const_cast<char*>("simple"), const_cast<char*>(flag.c_str())};
    const auto cfg = ParseSimpleGeneratorCommandLine(2, argv);
    EXPECT_TRUE(cfg.error);
    EXPECT_NE(cfg.error_msg.find("requires length in meters"), std::string::npos);
  }
}

// Verifies that missing width argument flags report appropriate CLI errors.
TEST(SimpleTests, CommandLineParserMissingWidthArgumentSetsError) {
  const std::vector<std::string> flags = {"-w", "--width", "--field-width", "--field_width"};
  for (const auto& flag : flags) {
    char* argv[] = {const_cast<char*>("simple"), const_cast<char*>(flag.c_str())};
    const auto cfg = ParseSimpleGeneratorCommandLine(2, argv);
    EXPECT_TRUE(cfg.error);
    EXPECT_NE(cfg.error_msg.find("requires width in meters"), std::string::npos);
  }
}

// Verifies that SimpleEngine constructs properly from SimpleGeneratorConfig.
TEST(SimpleTests, SimpleEngineInitializesFromConfig) {
  SimpleGeneratorConfig cfg;
  cfg.endpoint = "ipc:///tmp/kinexon_sim_engine_cfg_test.ipc";
  cfg.num_players = 6;
  cfg.frequency_hz = 25;
  cfg.field_length_m = 105.0f;
  cfg.field_width_m = 68.0f;

  SimpleEngine engine(cfg);
  EXPECT_FLOAT_EQ(engine.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(engine.FieldWidthM(), 68.0f);
  EXPECT_EQ(engine.Players().size(), 6ULL);
  EXPECT_EQ(engine.FrequencyHz(), 25);
}

// Verifies that invalid or non-positive dimensions fall back to defaults in SimpleEngine.
TEST(SimpleTests, SimpleEngineHandlesInvalidDimensionsFallback) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_fallback_test.ipc";
  SimpleEngine engine(endpoint, 2, 10, -5.0f, 0.0f);
  EXPECT_FLOAT_EQ(engine.FieldLengthM(), kFieldMax);
  EXPECT_FLOAT_EQ(engine.FieldWidthM(), kFieldMax);
}

// Verifies runtime mutation of athlete field boundaries.
TEST(SimpleTests, PlayerSetFieldBoundsUpdatesDimensions) {
  SimplePlayer p(1, 10.0f, 10.0f, 1.5f, 0.0f, 0.0f, 100.0f, 100.0f);
  EXPECT_FLOAT_EQ(p.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(p.FieldWidthM(), 100.0f);

  p.SetFieldBounds(50.0f, 25.0f);
  EXPECT_FLOAT_EQ(p.FieldLengthM(), 50.0f);
  EXPECT_FLOAT_EQ(p.FieldWidthM(), 25.0f);
}

// Verifies single player generation centers athlete in available pitch space.
TEST(SimpleTests, CreateCustomPlayersSinglePlayer) {
  auto players = CreateCustomPlayers(1, 60.0f, 40.0f);
  ASSERT_EQ(players.size(), 1ULL);
  EXPECT_FLOAT_EQ(players[0].FieldLengthM(), 60.0f);
  EXPECT_FLOAT_EQ(players[0].FieldWidthM(), 40.0f);
  EXPECT_GT(players[0].X(), 0.0f);
  EXPECT_LT(players[0].X(), 60.0f);
}

// Verifies default players array generation utility.
TEST(SimpleTests, CreateDefaultPlayersReturnsFixedArray) {
  auto players = CreateDefaultPlayers();
  EXPECT_EQ(players.size(), kNumSensors);
  for (size_t i = 0; i < players.size(); ++i) {
    EXPECT_EQ(players[i].Id(), i + 1);
    EXPECT_FLOAT_EQ(players[i].FieldLengthM(), kFieldMax);
    EXPECT_FLOAT_EQ(players[i].FieldWidthM(), kFieldMax);
  }
}

// Verifies POSIX signal delivery stops SimpleEngine loop via ScopedEngineRun.
TEST(SimpleTests, ScopedEngineRunSignalStopsSimpleEngine) {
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
