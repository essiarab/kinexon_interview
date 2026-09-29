// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SensorState kinematic state, speed derivation, and Protobuf updates.

#include "sensor_state.h"

#include <gtest/gtest.h>
#include <string>
#include <unordered_map>

#include "position.pb.h"

namespace kinexon {
namespace {

// ============================================================================
// 1. Protobuf Serialization & Wire Contract Tests
// ============================================================================

/// \brief Verifies successful round-trip serialization and field retrieval for standard positions.
TEST(SensorStateTest, SerializeAndDeserializeRoundTrip) {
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
TEST(SensorStateTest, MalformedPayloadFailsGracefully) {
  Position decoded_msg;
  const std::string corrupted_data = "\xFF\xFE\xFD\xFC\x00\x01\x02";
  EXPECT_FALSE(decoded_msg.ParseFromString(corrupted_data));
}

// ============================================================================
// 2. Encapsulated SensorState & Speed Calculation Tests
// ============================================================================

/// \brief Verifies that the initial fix establishes baseline state and returns zero speed.
TEST(SensorStateTest, InitialUpdateReturnsZeroSpeed) {
  SensorState state;
  double speed = state.Update(1000, 10.0f, 20.0f);
  EXPECT_DOUBLE_EQ(speed, 0.0);
  EXPECT_EQ(state.last_ts, 1000ULL);
  EXPECT_FLOAT_EQ(state.last_x, 10.0f);
  EXPECT_FLOAT_EQ(state.last_y, 20.0f);
}

/// \brief Verifies that speed calculations are accurate across consecutive timestamp ticks.
TEST(SensorStateTest, SpeedCalculationAccurateBetweenTicks) {
  SensorState state;
  state.Update(1000, 10.0f, 20.0f);

  // Subsequent position at t=1100ms (dt = 0.1s), distance = 0.5m -> 5.0 m/s
  double speed = state.Update(1100, 10.3f, 20.4f);
  EXPECT_NEAR(speed, 5.0, 0.01);
}

/// \brief Verifies that the Protobuf overload of SensorState::Update computes equivalent velocity.
TEST(SensorStateTest, ProtobufOverloadComputesAccurateSpeed) {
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
TEST(SensorStateTest, MultipleSensorsTrackedIndependently) {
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

TEST(SensorStateTest, NonMonotonicTimestampReturnsZeroAndPreservesState) {
  SensorState state;
  state.Update(2000, 10.0f, 10.0f);
  // Duplicate timestamp:
  double speed_dup = state.Update(2000, 15.0f, 15.0f);
  EXPECT_DOUBLE_EQ(speed_dup, 0.0);
  // Out of order timestamp:
  double speed_past = state.Update(1999, 20.0f, 20.0f);
  EXPECT_DOUBLE_EQ(speed_past, 0.0);
  EXPECT_EQ(state.last_ts, 1999ULL);
  EXPECT_FLOAT_EQ(state.last_x, 20.0f);
  EXPECT_FLOAT_EQ(state.last_y, 20.0f);
}

TEST(SensorStateTest, MissingPositionSubmessageHandledSafely) {
  SensorState state;
  state.Update(1000, 10.0f, 20.0f);

  Position msg_no_pos;
  msg_no_pos.set_sensorid(5);
  msg_no_pos.set_timestamp_ms(1100);

  double speed = state.Update(msg_no_pos);
  EXPECT_DOUBLE_EQ(speed, 0.0);
  EXPECT_EQ(state.last_ts, 1000ULL);
  EXPECT_FLOAT_EQ(state.last_x, 10.0f);
  EXPECT_FLOAT_EQ(state.last_y, 20.0f);
}

TEST(SensorStateTest, ConstAccessorsReturnState) {
  SensorState state;
  state.Update(1500, 42.0f, 84.0f);
  EXPECT_EQ(state.last_ts, 1500ULL);
  EXPECT_FLOAT_EQ(state.last_x, 42.0f);
  EXPECT_FLOAT_EQ(state.last_y, 84.0f);
}

TEST(SensorStateTest, UpdateWithoutPositionSubmessageReturnsZero) {
  SensorState state;
  Position msg;
  msg.set_sensorid(9);
  EXPECT_DOUBLE_EQ(state.Update(msg), 0.0);
}

TEST(SensorStateTest, NonFiniteCoordinatesHandledSafely) {
  SensorState state;
  state.Update(1000, 10.0f, 20.0f);

  // NaN in x
  EXPECT_DOUBLE_EQ(state.Update(1100, std::numeric_limits<float>::quiet_NaN(), 20.0f), 0.0);
  // Infinity in y
  EXPECT_DOUBLE_EQ(state.Update(1200, 10.0f, std::numeric_limits<float>::infinity()), 0.0);

  // Protobuf with NaN
  Position msg_nan;
  msg_nan.set_sensorid(1);
  msg_nan.set_timestamp_ms(1300);
  auto* pos = msg_nan.mutable_position_m();
  pos->set_x_m(std::numeric_limits<float>::quiet_NaN());
  pos->set_y_m(10.0f);
  pos->set_z_m(1.0f);
  EXPECT_DOUBLE_EQ(state.Update(msg_nan), 0.0);

  // Protobuf with Inf
  Position msg_inf;
  msg_inf.set_sensorid(1);
  msg_inf.set_timestamp_ms(1400);
  pos = msg_inf.mutable_position_m();
  pos->set_x_m(10.0f);
  pos->set_y_m(std::numeric_limits<float>::infinity());
  pos->set_z_m(1.0f);
  EXPECT_DOUBLE_EQ(state.Update(msg_inf), 0.0);

  // Verify previous valid state is preserved
  EXPECT_EQ(state.last_ts, 1000ULL);
  EXPECT_FLOAT_EQ(state.last_x, 10.0f);
  EXPECT_FLOAT_EQ(state.last_y, 20.0f);
}

}  // namespace
}  // namespace kinexon
