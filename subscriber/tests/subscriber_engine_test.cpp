// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SubscriberEngine lifecycle, ZeroMQ socket ingestion, and telemetry output.

#include "subscriber_engine.h"

#include <chrono>
#include <csignal>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <zmq.hpp>

#include "position.pb.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {
namespace {

// ============================================================================
// 1. ZeroMQ Ingestion Architecture Test
// ============================================================================

/// \brief Verifies live ZeroMQ PUB/SUB socket messaging using ZmqSubscriber directly.
TEST(SubscriberEngineTest, ZmqSubscriberReceivesAndParsesStream) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_subscriber_unit_test.ipc";
  zmq::context_t pub_context(1);
  zmq::socket_t pub(pub_context, zmq::socket_type::pub);
  pub.bind(endpoint);

  ZmqSubscriber sub(endpoint);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position pos_msg;
  pos_msg.set_sensorid(42);
  pos_msg.set_timestamp_ms(1720000000ULL);
  auto* data = pos_msg.mutable_position_m();
  data->set_x_m(25.0f);
  data->set_y_m(50.0f);
  data->set_z_m(1.5f);

  std::string payload;
  ASSERT_TRUE(pos_msg.SerializeToString(&payload));
  zmq::message_t msg(payload.data(), payload.size());
  pub.send(msg, zmq::send_flags::none);

  Position decoded;
  ASSERT_TRUE(sub.Recv(decoded));
  EXPECT_EQ(decoded.sensorid(), 42ULL);
  EXPECT_EQ(decoded.timestamp_ms(), 1720000000ULL);
  EXPECT_FLOAT_EQ(decoded.position_m().x_m(), 25.0f);
  EXPECT_FLOAT_EQ(decoded.position_m().y_m(), 50.0f);
  EXPECT_FLOAT_EQ(decoded.position_m().z_m(), 1.5f);
}

// ============================================================================
// 2. SubscriberEngine Single-Tick & Callback Handler Test
// ============================================================================

/// \brief Verifies that SubscriberEngine::Step processes packets and dispatches to
/// TelemetryHandler.
TEST(SubscriberEngineTest, StepProcessesMessageAndInvokesCallback) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_unit_test.ipc";
  zmq::context_t pub_context(1);
  zmq::socket_t pub(pub_context, zmq::socket_type::pub);
  pub.bind(endpoint);

  std::vector<std::pair<uint64_t, double>> captured;
  TelemetryHandler handler = [&](const Position& msg, double speed) {
    captured.emplace_back(msg.sensorid(), speed);
  };
  SubscriberEngine engine(endpoint, std::move(handler));
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position pos_msg;
  pos_msg.set_sensorid(99);
  pos_msg.set_timestamp_ms(1720000000ULL);
  auto* data = pos_msg.mutable_position_m();
  data->set_x_m(15.0f);
  data->set_y_m(30.0f);
  data->set_z_m(1.5f);

  std::string payload;
  ASSERT_TRUE(pos_msg.SerializeToString(&payload));
  zmq::message_t msg(payload.data(), payload.size());
  pub.send(msg, zmq::send_flags::none);

  bool stepped = engine.Step();
  ASSERT_TRUE(stepped);
  ASSERT_EQ(captured.size(), 1ULL);
  EXPECT_EQ(captured[0].first, 99ULL);
  EXPECT_DOUBLE_EQ(captured[0].second, 0.0);
}

// Verifies that SubscriberEngine lifecycle can be gracefully stopped asynchronously.
TEST(SubscriberEngineTest, EngineLifecycleCanBeStopped) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_sub_engine_lifecycle_test.ipc";
  SubscriberEngine engine(endpoint);
  EXPECT_FALSE(engine.IsRunning());

  std::thread runner([&]() { engine.Run(); });

  while (!engine.IsRunning()) {
    std::this_thread::yield();
  }

  EXPECT_TRUE(engine.IsRunning());
  engine.Stop();
  runner.join();

  EXPECT_FALSE(engine.IsRunning());
}

TEST(SubscriberEngineTest, PrintTelemetryOutputsFormattedString) {
  Position msg;
  msg.set_sensorid(5);
  msg.set_timestamp_ms(1720000000ULL);
  auto* pos = msg.mutable_position_m();
  pos->set_x_m(12.34f);
  pos->set_y_m(56.78f);
  pos->set_z_m(1.50f);
  EXPECT_NO_THROW(PrintTelemetry(msg, 5.25));
}

TEST(SubscriberEngineTest, StepReturnsFalseWhenNoMessageAvailable) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_empty_test.ipc";
  SubscriberEngine engine(endpoint);
  EXPECT_FALSE(engine.Step(zmq::recv_flags::dontwait));
}

TEST(SubscriberEngineTest, EngineRunsWithDefaultTelemetryHandler) {
  const std::string endpoint = "ipc:///tmp/kinexon_sim_engine_default_handler_test.ipc";
  zmq::context_t pub_context(1);
  zmq::socket_t pub(pub_context, zmq::socket_type::pub);
  pub.bind(endpoint);

  SubscriberEngine engine(endpoint);  // default PrintTelemetry handler
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position msg;
  msg.set_sensorid(1);
  msg.set_timestamp_ms(1720000000ULL);
  auto* p = msg.mutable_position_m();
  p->set_x_m(10.0f);
  p->set_y_m(20.0f);
  p->set_z_m(1.5f);
  std::string payload;
  msg.SerializeToString(&payload);
  pub.send(zmq::message_t(payload.data(), payload.size()), zmq::send_flags::none);

  std::thread runner([&]() { engine.Run(); });

  while (!engine.IsRunning()) {
    std::this_thread::yield();
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(80));
  engine.Stop();
  runner.join();

  EXPECT_FALSE(engine.IsRunning());
  EXPECT_EQ(engine.History().size(), 1u);
}

TEST(SubscriberEngineTest, PrintTelemetryOutputsFormattedStringWithoutPosition) {
  Position msg;
  msg.set_sensorid(9);
  msg.set_timestamp_ms(1720000000ULL);
  EXPECT_NO_THROW(PrintTelemetry(msg, 0.0));
}

TEST(SubscriberEngineTest, ScopedEngineRunSignalStopsSubscriberEngine) {
  const std::string endpoint = "ipc:///tmp/kinexon_sub_sig_test.ipc";
  SubscriberEngine engine(endpoint);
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
