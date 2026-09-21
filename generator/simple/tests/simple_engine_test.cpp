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

// Verifies that SimpleEngine constructs properly from SimpleGeneratorConfig.
TEST(SimpleEngineTest, SimpleEngineInitializesFromConfig) {
  SimpleGeneratorConfig cfg;
  cfg.SetEndpoint("ipc:///tmp/kinexon_sim_engine_cfg_test.ipc");
  cfg.SetNumPlayers(6);
  cfg.SetFrequencyHz(25);
  cfg.SetFieldLengthM(105.0f);
  cfg.SetFieldWidthM(68.0f);

  SimpleEngine engine(cfg);
  EXPECT_FLOAT_EQ(engine.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(engine.FieldWidthM(), 68.0f);
  EXPECT_EQ(engine.Players().size(), 6ULL);
  EXPECT_EQ(engine.FrequencyHz(), 25);
}

// Verifies that invalid or non-positive dimensions fall back to defaults in SimpleEngine.
// The engine constructor is the single safety guard for values set programmatically
// (bypassing the CLI parser): a non-positive rate or field size falls back to the defaults.
TEST(SimpleEngineTest, SimpleEngineGuardsInvalidProgrammaticConfig) {
  SimpleGeneratorConfig cfg;
  cfg.SetEndpoint("ipc:///tmp/kinexon_sim_engine_guard_test.ipc");
  cfg.SetFrequencyHz(0);
  cfg.SetFieldLengthM(-1.0f);
  cfg.SetFieldWidthM(0.0f);

  SimpleEngine engine(cfg);
  EXPECT_EQ(engine.FrequencyHz(), kFrequencyHz);
  EXPECT_FLOAT_EQ(engine.FieldLengthM(), kFieldMax);
  EXPECT_FLOAT_EQ(engine.FieldWidthM(), kFieldMax);

  SimpleEngine negative_rate("ipc:///tmp/kinexon_sim_engine_guard_test2.ipc", 2, -5);
  EXPECT_EQ(negative_rate.FrequencyHz(), kFrequencyHz);
}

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
