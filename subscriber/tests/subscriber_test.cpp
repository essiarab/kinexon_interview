// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit test suite for verifying subscriber telemetry parsing, SensorState
// encapsulated kinematics, speed computation logic, and ZeroMQ subscriber architecture.

#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "position.pb.h"
#include "sensor_state.h"
#include "subscriber_engine.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {
namespace {

// ============================================================================
// 1. Protobuf Serialization & Wire Contract Tests
// ============================================================================

/// \brief Verifies successful round-trip serialization and field retrieval for
/// standard positions.
TEST(SubscriberProtobufTest, SerializeAndDeserializeRoundTrip) {
  Position original_msg;
  original_msg.set_sensorid(7);
  original_msg.set_timestamp_ms(1694900000123ULL);

  auto* data = original_msg.mutable_position_m();
  data->set_x_m(45.5f);
  data->set_y_m(67.8f);
  data->set_z_m(1.52f);

  std::string serialized_buffer;
  ASSERT_TRUE(original_msg.SerializeToString(&serialized_buffer));
  ASSERT_FALSE(serialized_buffer.empty());

  Position decoded_msg;
  ASSERT_TRUE(decoded_msg.ParseFromString(serialized_buffer));

  EXPECT_EQ(decoded_msg.sensorid(), 7ULL);
  EXPECT_TRUE(decoded_msg.has_timestamp_ms());
  EXPECT_EQ(decoded_msg.timestamp_ms(), 1694900000123ULL);
  EXPECT_FLOAT_EQ(decoded_msg.position_m().x_m(), 45.5f);
  EXPECT_FLOAT_EQ(decoded_msg.position_m().y_m(), 67.8f);
  EXPECT_FLOAT_EQ(decoded_msg.position_m().z_m(), 1.52f);
}

/// \brief Verifies that malformed or corrupted payloads fail parsing gracefully.
TEST(SubscriberProtobufTest, MalformedPayloadFailsGracefully) {
  Position decoded_msg;
  const std::string corrupted_data = "\xFF\xFE\xFD\xFC\x00\x01\x02";
  EXPECT_FALSE(decoded_msg.ParseFromString(corrupted_data));
}

// ============================================================================
// 2. Encapsulated SensorState & Speed Calculation Tests
// ============================================================================

/// \brief Verifies that the initial fix establishes baseline state and returns zero speed.
TEST(SubscriberSpeedTest, InitialUpdateReturnsZeroSpeed) {
  SensorState state;
  double speed = state.Update(1000, 10.0f, 20.0f);
  EXPECT_DOUBLE_EQ(speed, 0.0);
  EXPECT_EQ(state.last_ts, 1000ULL);
  EXPECT_FLOAT_EQ(state.last_x, 10.0f);
  EXPECT_FLOAT_EQ(state.last_y, 20.0f);
}

/// \brief Verifies that speed calculations are accurate across consecutive timestamp ticks.
TEST(SubscriberSpeedTest, SpeedCalculationAccurateBetweenTicks) {
  SensorState state;
  state.Update(1000, 10.0f, 20.0f);

  // Subsequent position at t=1100ms (dt = 0.1s), distance = 0.5m -> 5.0 m/s
  double speed = state.Update(1100, 10.3f, 20.4f);
  EXPECT_NEAR(speed, 5.0, 0.01);
}

/// \brief Verifies that the Protobuf overload of SensorState::Update computes equivalent velocity.
TEST(SubscriberSpeedTest, ProtobufOverloadComputesAccurateSpeed) {
  SensorState state;
  state.Update(1000, 10.0f, 10.0f);

  Position msg;
  msg.set_sensorid(5);
  msg.set_timestamp_ms(1100);
  auto* pos = msg.mutable_position_m();
  pos->set_x_m(10.6f);
  pos->set_y_m(10.8f);
  pos->set_z_m(1.5f);

  double speed = state.Update(msg);
  EXPECT_NEAR(speed, 10.0, 0.01);
  EXPECT_EQ(state.last_ts, 1100ULL);
}

/// \brief Verifies that multiple sensors maintain independent kinematic trajectories.
TEST(SubscriberSpeedTest, MultipleSensorsTrackedIndependently) {
  std::unordered_map<uint64_t, SensorState> history;

  double s1_init = history[1].Update(1000, 0.0f, 0.0f);
  double s2_init = history[2].Update(1000, 50.0f, 50.0f);
  EXPECT_DOUBLE_EQ(s1_init, 0.0);
  EXPECT_DOUBLE_EQ(s2_init, 0.0);

  double speed1 = history[1].Update(2000, 3.0f, 0.0f);
  double speed2 = history[2].Update(2000, 50.0f, 54.0f);

  EXPECT_NEAR(speed1, 3.0, 0.01);
  EXPECT_NEAR(speed2, 4.0, 0.01);
}

// ============================================================================
// 3. ZeroMQ Ingestion Architecture Test
// ============================================================================

/// \brief Verifies live ZeroMQ PUB/SUB socket messaging using ZmqSubscriber directly.
TEST(SubscriberZeroMQTest, ZmqSubscriberReceivesAndParsesStream) {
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
// 4. SubscriberEngine Single-Tick & Callback Handler Test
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

TEST(SubscriberSpeedTest, NonMonotonicTimestampReturnsZeroAndPreservesState) {
  SensorState state;
  state.Update(2000, 10.0f, 10.0f);
  // Duplicate timestamp:
  double speed_dup = state.Update(2000, 15.0f, 15.0f);
  EXPECT_DOUBLE_EQ(speed_dup, 0.0);
  // Out of order timestamp:
  double speed_past = state.Update(1999, 20.0f, 20.0f);
  EXPECT_DOUBLE_EQ(speed_past, 0.0);
  EXPECT_EQ(state.LastTimestampMs(), 1999ULL);
  EXPECT_FLOAT_EQ(state.LastX(), 20.0f);
  EXPECT_FLOAT_EQ(state.LastY(), 20.0f);
}

TEST(SubscriberSpeedTest, MissingPositionSubmessageHandledSafely) {
  SensorState state;
  state.Update(1000, 10.0f, 20.0f);

  Position msg_no_pos;
  msg_no_pos.set_sensorid(5);
  msg_no_pos.set_timestamp_ms(1100);

  double speed = state.Update(msg_no_pos);
  EXPECT_DOUBLE_EQ(speed, 0.0);
  EXPECT_EQ(state.LastTimestampMs(), 1000ULL);
  EXPECT_FLOAT_EQ(state.LastX(), 10.0f);
  EXPECT_FLOAT_EQ(state.LastY(), 20.0f);
}

TEST(SubscriberSpeedTest, NonFinitePositionMetricsDiscardedSafely) {
  SensorState state;
  state.Update(1000, 10.0f, 20.0f);

  const float nan_val = std::numeric_limits<float>::quiet_NaN();
  const float inf_val = std::numeric_limits<float>::infinity();

  double speed_nan = state.Update(1100, nan_val, 20.0f);
  EXPECT_DOUBLE_EQ(speed_nan, 0.0);

  double speed_inf = state.Update(1200, 10.0f, inf_val);
  EXPECT_DOUBLE_EQ(speed_inf, 0.0);

  Position msg_nan;
  msg_nan.set_sensorid(1);
  msg_nan.set_timestamp_ms(1300);
  auto* pos_nan = msg_nan.mutable_position_m();
  pos_nan->set_x_m(nan_val);
  pos_nan->set_y_m(25.0f);
  pos_nan->set_z_m(1.5f);

  double speed_proto_nan = state.Update(msg_nan);
  EXPECT_DOUBLE_EQ(speed_proto_nan, 0.0);

  EXPECT_EQ(state.LastTimestampMs(), 1000ULL);
  EXPECT_FLOAT_EQ(state.LastX(), 10.0f);
  EXPECT_FLOAT_EQ(state.LastY(), 20.0f);
}

TEST(SubscriberSpeedTest, ConstAccessorsReturnState) {
  SensorState state;
  state.Update(1500, 42.0f, 84.0f);
  EXPECT_EQ(state.LastTimestampMs(), 1500ULL);
  EXPECT_FLOAT_EQ(state.LastX(), 42.0f);
  EXPECT_FLOAT_EQ(state.LastY(), 84.0f);
}

TEST(SubscriberTelemetryTest, PrintTelemetryOutputsFormattedString) {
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

TEST(SubscriberTelemetryTest, PrintTelemetryOutputsFormattedStringWithoutPosition) {
  Position msg;
  msg.set_sensorid(9);
  msg.set_timestamp_ms(1720000000ULL);
  EXPECT_NO_THROW(PrintTelemetry(msg, 0.0));
}

TEST(SubscriberSpeedTest, UpdateWithoutPositionSubmessageReturnsZero) {
  SensorState state;
  Position msg;
  msg.set_sensorid(9);
  EXPECT_DOUBLE_EQ(state.Update(msg), 0.0);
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