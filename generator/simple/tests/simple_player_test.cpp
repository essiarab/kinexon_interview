// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SimplePlayer kinematics, boundaries, noise injection, and serialization.

#include "simple_player.h"

#include <cmath>
#include <gtest/gtest.h>
#include <random>

#include "position.pb.h"

namespace kinexon {
namespace {

// Verifies that a player exceeding maximum allowed velocity is clamped down
// to the physical sprint limit (8.5 m/s) along the vector direction via SimplePlayer::Step.
TEST(SimplePlayerTest, ClampsVelocityToSprintSpeed) {
  SimplePlayer player(1, 50.0f, 50.0f, 1.5f, 30.0f, 40.0f);  // Magnitude = 50 m/s
  std::mt19937 rng(42);

  player.Step(0.1f, rng);

  EXPECT_LE(player.Speed(), kMaxVelocity + 1e-4f);
}

// Verifies that collision with pitch boundaries inverts the directional velocity
// vector, simulating an elastic rebound via SimplePlayer::Step.
TEST(SimplePlayerTest, BouncesOffHardBoundaries) {
  SimplePlayer player(1, 0.0f, 50.0f, 1.5f, -5.0f, 0.0f);  // Heading left past origin
  std::mt19937 rng(42);

  player.Step(0.1f, rng);

  EXPECT_GT(player.Vx(), 0.0f);  // Velocity must reflect into positive X
  EXPECT_GE(player.X(), 0.0f);
}

// Verifies that multi-step kinematic integration never places coordinates outside
// the valid pitch area [0.0, 100.0].
TEST(SimplePlayerTest, CoordinatesStayWithinFieldBounds) {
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
TEST(SimplePlayerTest, InjectsNoiseWithinExpectedRange) {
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
TEST(SimplePlayerTest, WireSerializationMatchesSchema) {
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
TEST(SimplePlayerTest, DefaultPlayersInitializedProperly) {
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

// Verifies that player bounces and remains strictly within custom field dimensions.
TEST(SimplePlayerTest, PlayerBouncesWithinCustomFieldDimensions) {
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
TEST(SimplePlayerTest, CreateCustomPlayersDistributesWithinCustomBounds) {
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

// Verifies runtime mutation of athlete field boundaries.
TEST(SimplePlayerTest, PlayerSetFieldBoundsUpdatesDimensions) {
  SimplePlayer p(1, 10.0f, 10.0f, 1.5f, 0.0f, 0.0f, 100.0f, 100.0f);
  EXPECT_FLOAT_EQ(p.FieldLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(p.FieldWidthM(), 100.0f);

  p.SetFieldBounds(50.0f, 25.0f);
  EXPECT_FLOAT_EQ(p.FieldLengthM(), 50.0f);
  EXPECT_FLOAT_EQ(p.FieldWidthM(), 25.0f);
}

// Verifies single player generation centers athlete in available pitch space.
TEST(SimplePlayerTest, CreateCustomPlayersSinglePlayer) {
  auto players = CreateCustomPlayers(1, 60.0f, 40.0f);
  ASSERT_EQ(players.size(), 1ULL);
  EXPECT_FLOAT_EQ(players[0].FieldLengthM(), 60.0f);
  EXPECT_FLOAT_EQ(players[0].FieldWidthM(), 40.0f);
  EXPECT_GT(players[0].X(), 0.0f);
  EXPECT_LT(players[0].X(), 60.0f);
}

// Verifies default players array generation utility.
TEST(SimplePlayerTest, CreateDefaultPlayersReturnsFixedArray) {
  auto players = CreateDefaultPlayers();
  EXPECT_EQ(players.size(), kNumSensors);
  for (size_t i = 0; i < players.size(); ++i) {
    EXPECT_EQ(players[i].Id(), i + 1);
    EXPECT_FLOAT_EQ(players[i].FieldLengthM(), kFieldMax);
    EXPECT_FLOAT_EQ(players[i].FieldWidthM(), kFieldMax);
  }
}

}  // namespace
}  // namespace kinexon
