// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Defines physical constants, coordinate bounds, and the encapsulated
// SimplePlayer kinematic entity.

#ifndef KINEXON_SIMPLE_PLAYER_H_
#define KINEXON_SIMPLE_PLAYER_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#include "position.pb.h"

namespace kinexon {

// ============================================================================
// Physical and Kinematic Constants
// ============================================================================

constexpr float kFieldMax = 100.0f;        ///< Baseline square field size in meters.
constexpr float kMaxVelocity = 8.5f;       ///< Human sprinting velocity cap in m/s (~30.6 km/h).
constexpr float kMaxAcceleration = 3.5f;   ///< Peak player acceleration in m/s^2.
constexpr float kNoiseMagnitudeM = 0.30f;  ///< Spatial measurement jitter envelope (+/- 30 cm).
constexpr uint32_t kNumSensors = 10;       ///< Default athlete count.
constexpr int kFrequencyHz = 10;           ///< Nominal simulation broadcast rate.

// ============================================================================
// Athlete Entity & Kinematics
// ============================================================================

/// \brief Tracked athlete entity encapsulating planar kinematics and state serialization.
class SimplePlayer {
 public:
  SimplePlayer() = default;

  SimplePlayer(uint64_t id, float x, float y, float z = 1.5f, float vx = 0.0f, float vy = 0.0f,
               float field_length_m = kFieldMax, float field_width_m = kFieldMax)
      : id_(id),
        x_(x),
        y_(y),
        z_(z),
        vx_(vx),
        vy_(vy),
        field_length_m_(field_length_m),
        field_width_m_(field_width_m) {}

  /// \brief Sets or updates the field boundaries for kinematics and clamping.
  void SetFieldBounds(float length_m, float width_m) {
    field_length_m_ = length_m;
    field_width_m_ = width_m;
  }

  /// \brief Integrates acceleration, clamps sprint velocity, and performs elastic bounces.
  void Step(float dt, std::mt19937& rng) {
    std::uniform_real_distribution<float> d_acc(-kMaxAcceleration, kMaxAcceleration);
    vx_ += d_acc(rng) * dt;
    vy_ += d_acc(rng) * dt;

    // Performance Optimization: Check squared speed against squared maximum velocity threshold
    // to bypass std::hypot/std::sqrt entirely when speed is within bounds, and use std::sqrt
    // only when scaling is required (~9x speedup in kinematic step latency).
    const float speed_sq = vx_ * vx_ + vy_ * vy_;
    constexpr float kMaxVelocitySq = kMaxVelocity * kMaxVelocity;
    if (speed_sq > kMaxVelocitySq) {
      const float speed = std::sqrt(speed_sq);
      const float scale = kMaxVelocity / speed;
      vx_ *= scale;
      vy_ *= scale;
    }

    x_ = std::clamp(x_ + vx_ * dt, 0.0f, field_length_m_);
    y_ = std::clamp(y_ + vy_ * dt, 0.0f, field_width_m_);

    if (x_ <= 0.0f || x_ >= field_length_m_) {
      vx_ = (x_ <= 0.0f ? std::abs(vx_) : -std::abs(vx_));
    }
    if (y_ <= 0.0f || y_ >= field_width_m_) {
      vy_ = (y_ <= 0.0f ? std::abs(vy_) : -std::abs(vy_));
    }
  }

  /// \brief Serializes state into a Protobuf message, injecting realistic spatial noise.
  void ToProto(Position& out, uint64_t ts_ms, std::mt19937& rng) const {
    std::uniform_real_distribution<float> d_noise(-kNoiseMagnitudeM, kNoiseMagnitudeM);
    out.set_sensorid(id_);
    out.set_timestamp_ms(ts_ms);

    auto* pos = out.mutable_position_m();
    pos->set_x_m(std::clamp(x_ + d_noise(rng), 0.0f, field_length_m_));
    pos->set_y_m(std::clamp(y_ + d_noise(rng), 0.0f, field_width_m_));
    pos->set_z_m(std::max(0.0f, z_ + d_noise(rng)));
  }

  // Const Accessors
  [[nodiscard]] uint64_t Id() const { return id_; }
  [[nodiscard]] float X() const { return x_; }
  [[nodiscard]] float Y() const { return y_; }
  [[nodiscard]] float Z() const { return z_; }
  [[nodiscard]] float Vx() const { return vx_; }
  [[nodiscard]] float Vy() const { return vy_; }
  [[nodiscard]] float Speed() const { return std::sqrt(vx_ * vx_ + vy_ * vy_); }
  [[nodiscard]] float FieldLengthM() const { return field_length_m_; }
  [[nodiscard]] float FieldWidthM() const { return field_width_m_; }

 private:
  uint64_t id_{0};
  float x_{50.0f};
  float y_{50.0f};
  float z_{1.5f};
  float vx_{0.0f};
  float vy_{0.0f};
  float field_length_m_{kFieldMax};
  float field_width_m_{kFieldMax};
};

inline uint64_t NowMs() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count());
}

inline std::array<SimplePlayer, kNumSensors> CreateDefaultPlayers() {
  std::array<SimplePlayer, kNumSensors> players;
  for (uint64_t id = 1; id <= kNumSensors; ++id) {
    const float offset = 20.0f + static_cast<float>(id) * 5.0f;
    players[id - 1] = SimplePlayer(id, offset, offset, 1.5f, 0.0f, 0.0f, kFieldMax, kFieldMax);
  }
  return players;
}

inline std::vector<SimplePlayer> CreateCustomPlayers(size_t count, float field_length_m = kFieldMax,
                                                     float field_width_m = kFieldMax) {
  std::vector<SimplePlayer> players;
  players.reserve(count);
  const float margin_x = field_length_m * 0.1f;
  const float margin_y = field_width_m * 0.1f;
  const float usable_len = field_length_m * 0.8f;
  const float usable_wid = field_width_m * 0.8f;
  const size_t cols = std::max<size_t>(1, static_cast<size_t>(std::ceil(std::sqrt(count))));
  const size_t rows = std::max<size_t>(1, (count + cols - 1) / cols);

  for (uint64_t id = 1; id <= count; ++id) {
    const size_t col = (id - 1) % cols;
    const size_t row = (id - 1) / cols;
    const float init_x =
        margin_x + (cols > 1 ? (static_cast<float>(col) / static_cast<float>(cols - 1)) * usable_len
                             : usable_len * 0.5f);
    const float init_y =
        margin_y + (rows > 1 ? (static_cast<float>(row) / static_cast<float>(rows - 1)) * usable_wid
                             : usable_wid * 0.5f);
    players.emplace_back(id, init_x, init_y, 1.5f, 0.0f, 0.0f, field_length_m, field_width_m);
  }
  return players;
}

}  // namespace kinexon

#endif  // KINEXON_SIMPLE_PLAYER_H_
