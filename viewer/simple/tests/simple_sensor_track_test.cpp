// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimpleSensorTrack kinematic state, history trail, and velocity derivation.

#include "simple_sensor_track.h"

#include <cmath>
#include <gtest/gtest.h>

#include "position.pb.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(SimpleSensorTrackTest, UpdateAndSpeedCalculation) {
  SimpleSensorTrack track;

  Position msg1;
  msg1.set_sensorid(2);
  msg1.set_timestamp_ms(1000);
  msg1.mutable_position_m()->set_x_m(10.0f);
  msg1.mutable_position_m()->set_y_m(20.0f);
  msg1.mutable_position_m()->set_z_m(1.0f);
  track.Update(msg1);

  EXPECT_EQ(track.SensorId(), 2ULL);
  EXPECT_FLOAT_EQ(track.X(), 10.0f);
  EXPECT_FLOAT_EQ(track.Y(), 20.0f);
  EXPECT_FLOAT_EQ(track.Z(), 1.0f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_FLOAT_EQ(track.Speed(), 0.0);
  ASSERT_EQ(track.Trail().size(), 1ULL);
  EXPECT_FLOAT_EQ(track.Trail().front().x, 10.0f);
  EXPECT_FLOAT_EQ(track.Trail().front().y, 20.0f);

  // Second tick: dx=6, dy=8 (hypot=10) over 1000ms -> speed = 10.0 m/s
  Position msg2;
  msg2.set_sensorid(2);
  msg2.set_timestamp_ms(2000);
  msg2.mutable_position_m()->set_x_m(16.0f);
  msg2.mutable_position_m()->set_y_m(28.0f);
  msg2.mutable_position_m()->set_z_m(1.0f);
  track.Update(msg2);

  EXPECT_NEAR(track.Speed(), 10.0, 1e-4);
  EXPECT_EQ(track.TimestampMs(), 2000ULL);
  EXPECT_EQ(track.Trail().size(), 2ULL);
  EXPECT_FLOAT_EQ(track.Trail().back().x, 16.0f);
  EXPECT_FLOAT_EQ(track.Trail().back().y, 28.0f);
}

TEST(SimpleSensorTrackTest, ExplicitConstructorAndClearTrail) {
  SimpleSensorTrack track(8);
  EXPECT_EQ(track.SensorId(), 8ULL);
  EXPECT_EQ(track.Color(), Palette::GetSensorColor(8));

  Position msg;
  msg.set_sensorid(8);
  msg.set_timestamp_ms(1000);
  msg.mutable_position_m()->set_x_m(30.0f);
  msg.mutable_position_m()->set_y_m(40.0f);
  msg.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg);

  EXPECT_EQ(track.Trail().size(), 1ULL);
  track.ClearTrail();
  EXPECT_TRUE(track.Trail().empty());
}

TEST(SimpleSensorTrackTest, TrailCappedAtMaxPoints) {
  SimpleSensorTrack track;

  for (int i = 0; i < 40; ++i) {
    Position msg;
    msg.set_sensorid(1);
    msg.set_timestamp_ms(1000 + i * 100);
    msg.mutable_position_m()->set_x_m(static_cast<float>(i));
    msg.mutable_position_m()->set_y_m(static_cast<float>(i));
    msg.mutable_position_m()->set_z_m(1.0f);
    track.Update(msg);
  }

  EXPECT_EQ(track.Trail().size(), kMaxTrailLength);
}

TEST(SimpleSensorTrackTest, EncapsulatesColorAndTimestamp) {
  SimpleSensorTrack track;

  Position msg;
  msg.set_sensorid(7);
  msg.set_timestamp_ms(1720000000ULL);
  msg.mutable_position_m()->set_x_m(50.0f);
  msg.mutable_position_m()->set_y_m(50.0f);
  msg.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg);

  EXPECT_EQ(track.SensorId(), 7ULL);
  EXPECT_EQ(track.Color(), Palette::GetSensorColor(7));
  EXPECT_EQ(track.TimestampMs(), 1720000000ULL);
}

TEST(SimpleSensorTrackTest, ZeroOrNegativeDeltaTimeLeavesSpeedUnchanged) {
  SimpleSensorTrack track;

  Position msg1;
  msg1.set_sensorid(2);
  msg1.set_timestamp_ms(1000);
  msg1.mutable_position_m()->set_x_m(10.0f);
  msg1.mutable_position_m()->set_y_m(10.0f);
  msg1.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg1);

  EXPECT_DOUBLE_EQ(track.Speed(), 0.0);

  // Subsequent message with identical timestamp (dt = 0)
  Position msg2;
  msg2.set_sensorid(2);
  msg2.set_timestamp_ms(1000);
  msg2.mutable_position_m()->set_x_m(20.0f);
  msg2.mutable_position_m()->set_y_m(20.0f);
  msg2.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg2);

  EXPECT_DOUBLE_EQ(track.Speed(), 0.0);

  // Out-of-order message with older timestamp (dt < 0)
  Position msg3;
  msg3.set_sensorid(2);
  msg3.set_timestamp_ms(900);
  msg3.mutable_position_m()->set_x_m(30.0f);
  msg3.mutable_position_m()->set_y_m(30.0f);
  msg3.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg3);

  EXPECT_DOUBLE_EQ(track.Speed(), 0.0);
}

TEST(SimpleSensorTrackTest, Encapsulates3DElevationCoordinate) {
  SimpleSensorTrack track;

  Position msg;
  msg.set_sensorid(4);
  msg.set_timestamp_ms(1000);
  msg.mutable_position_m()->set_x_m(12.5f);
  msg.mutable_position_m()->set_y_m(25.0f);
  msg.mutable_position_m()->set_z_m(2.15f);
  track.Update(msg);

  EXPECT_FLOAT_EQ(track.X(), 12.5f);
  EXPECT_FLOAT_EQ(track.Y(), 25.0f);
  EXPECT_FLOAT_EQ(track.Z(), 2.15f);
}

TEST(SimpleSensorTrackTest, MissingPositionSubmessageHandledSafely) {
  SimpleSensorTrack track;

  Position msg_init;
  msg_init.set_sensorid(3);
  msg_init.set_timestamp_ms(1000);
  msg_init.mutable_position_m()->set_x_m(15.0f);
  msg_init.mutable_position_m()->set_y_m(25.0f);
  msg_init.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg_init);

  Position msg_no_pos;
  msg_no_pos.set_sensorid(3);
  msg_no_pos.set_timestamp_ms(1100);
  track.Update(msg_no_pos);

  EXPECT_FLOAT_EQ(track.X(), 15.0f);
  EXPECT_FLOAT_EQ(track.Y(), 25.0f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_EQ(track.Trail().size(), 1ULL);
}

TEST(SimpleSensorTrackTest, HeadingAndVelocityDerivation) {
  SimpleSensorTrack track(1);
  EXPECT_FALSE(track.HasHeading());
  EXPECT_FLOAT_EQ(track.HeadingRad(), 0.0f);
  EXPECT_FLOAT_EQ(track.Vx(), 0.0f);
  EXPECT_FLOAT_EQ(track.Vy(), 0.0f);

  // Initial fix
  Position msg1;
  msg1.set_sensorid(1);
  msg1.set_timestamp_ms(1000);
  msg1.mutable_position_m()->set_x_m(10.0f);
  msg1.mutable_position_m()->set_y_m(20.0f);
  msg1.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg1);

  EXPECT_FALSE(track.HasHeading());

  // Second fix with positive X and Y displacement
  Position msg2;
  msg2.set_sensorid(1);
  msg2.set_timestamp_ms(1100);  // dt = 0.1s
  msg2.mutable_position_m()->set_x_m(10.3f);
  msg2.mutable_position_m()->set_y_m(20.4f);
  msg2.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg2);

  EXPECT_TRUE(track.HasHeading());
  EXPECT_NEAR(track.Vx(), 3.0f, 0.01f);
  EXPECT_NEAR(track.Vy(), 4.0f, 0.01f);
  EXPECT_NEAR(track.Speed(), 5.0, 0.01);
  EXPECT_NEAR(track.HeadingRad(), std::atan2(4.0f, 3.0f), 0.01f);

  // Third fix with very small displacement (dist <= 0.005) preserves previous heading
  Position msg3;
  msg3.set_sensorid(1);
  msg3.set_timestamp_ms(1200);
  msg3.mutable_position_m()->set_x_m(10.301f);
  msg3.mutable_position_m()->set_y_m(20.401f);
  msg3.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg3);

  EXPECT_TRUE(track.HasHeading());
  EXPECT_NEAR(track.HeadingRad(), std::atan2(4.0f, 3.0f), 0.01f);

  // Explicit setters
  track.SetHeading(1.23f);
  EXPECT_FLOAT_EQ(track.HeadingRad(), 1.23f);
  track.SetVelocity(2.5f, -1.5f);
  EXPECT_FLOAT_EQ(track.Vx(), 2.5f);
  EXPECT_FLOAT_EQ(track.Vy(), -1.5f);
}

TEST(SimpleSensorTrackTest, NonFiniteCoordinatesAreIgnored) {
  SimpleSensorTrack track;

  // Set initial valid position
  Position msg_valid;
  msg_valid.set_sensorid(5);
  msg_valid.set_timestamp_ms(1000);
  msg_valid.mutable_position_m()->set_x_m(12.0f);
  msg_valid.mutable_position_m()->set_y_m(24.0f);
  msg_valid.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg_valid);

  EXPECT_FLOAT_EQ(track.X(), 12.0f);
  EXPECT_FLOAT_EQ(track.Y(), 24.0f);
  EXPECT_FLOAT_EQ(track.Z(), 1.5f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_EQ(track.Trail().size(), 1ULL);

  // Message with NaN x coordinate
  Position msg_nan_x;
  msg_nan_x.set_sensorid(5);
  msg_nan_x.set_timestamp_ms(1100);
  msg_nan_x.mutable_position_m()->set_x_m(std::numeric_limits<float>::quiet_NaN());
  msg_nan_x.mutable_position_m()->set_y_m(25.0f);
  msg_nan_x.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg_nan_x);

  // State should remain unchanged
  EXPECT_FLOAT_EQ(track.X(), 12.0f);
  EXPECT_FLOAT_EQ(track.Y(), 24.0f);
  EXPECT_FLOAT_EQ(track.Z(), 1.5f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_EQ(track.Trail().size(), 1ULL);

  // Message with infinity y coordinate
  Position msg_inf_y;
  msg_inf_y.set_sensorid(5);
  msg_inf_y.set_timestamp_ms(1200);
  msg_inf_y.mutable_position_m()->set_x_m(13.0f);
  msg_inf_y.mutable_position_m()->set_y_m(std::numeric_limits<float>::infinity());
  msg_inf_y.mutable_position_m()->set_z_m(1.5f);
  track.Update(msg_inf_y);

  // State should remain unchanged
  EXPECT_FLOAT_EQ(track.X(), 12.0f);
  EXPECT_FLOAT_EQ(track.Y(), 24.0f);
  EXPECT_FLOAT_EQ(track.Z(), 1.5f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_EQ(track.Trail().size(), 1ULL);

  // Message with negative infinity z coordinate
  Position msg_neginf_z;
  msg_neginf_z.set_sensorid(5);
  msg_neginf_z.set_timestamp_ms(1300);
  msg_neginf_z.mutable_position_m()->set_x_m(13.0f);
  msg_neginf_z.mutable_position_m()->set_y_m(25.0f);
  msg_neginf_z.mutable_position_m()->set_z_m(-std::numeric_limits<float>::infinity());
  track.Update(msg_neginf_z);

  // State should remain unchanged
  EXPECT_FLOAT_EQ(track.X(), 12.0f);
  EXPECT_FLOAT_EQ(track.Y(), 24.0f);
  EXPECT_FLOAT_EQ(track.Z(), 1.5f);
  EXPECT_EQ(track.TimestampMs(), 1000ULL);
  EXPECT_EQ(track.Trail().size(), 1ULL);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
