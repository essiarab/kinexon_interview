// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Encapsulates sensor fix state tracking and instantaneous speed derivation.

#ifndef KINEXON_SENSOR_STATE_H_
#define KINEXON_SENSOR_STATE_H_

#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <iostream>

#include "position.pb.h"

namespace kinexon {

// ============================================================================
// Physical and Telemetry State Tracking
// ============================================================================

/// \brief Pure data structure representing the last known sensor coordinate fix
/// and encapsulating instantaneous velocity derivation.
struct SensorState {
  uint64_t last_ts{0};  ///< Epoch timestamp of last packet in milliseconds.
  float last_x{0.0f};   ///< Pitch coordinate X in meters.
  float last_y{0.0f};   ///< Pitch coordinate Y in meters.

  /// \brief Updates sensor fix and returns instantaneous velocity in m/s.
  double Update(uint64_t ts, float x, float y) {
    if (!std::isfinite(x) || !std::isfinite(y)) {
      return 0.0;
    }
    double speed = 0.0;
    if (last_ts > 0 && ts > last_ts) {
      const double dt = static_cast<double>(ts - last_ts) / 1000.0;
      if (dt > 0.0) {
        // Fast Euclidean distance calculation using std::sqrt instead of std::hypot overhead.
        const double dx = static_cast<double>(x - last_x);
        const double dy = static_cast<double>(y - last_y);
        speed = std::sqrt(dx * dx + dy * dy) / dt;
      }
    }
    last_ts = ts;
    last_x = x;
    last_y = y;
    return speed;
  }

  /// \brief Overload computing speed from a Protobuf Position message.
  double Update(const Position& msg) {
    if (!msg.has_position_m()) {
      return 0.0;
    }
    const float x = msg.position_m().x_m();
    const float y = msg.position_m().y_m();
    const float z = msg.position_m().z_m();
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
      return 0.0;
    }
    return Update(msg.timestamp_ms(), x, y);
  }

  // Const Accessors
  [[nodiscard]] uint64_t LastTimestampMs() const { return last_ts; }
  [[nodiscard]] float LastX() const { return last_x; }
  [[nodiscard]] float LastY() const { return last_y; }
};

/// \brief Formats and writes a single sensor telemetry row to standard output.
inline void PrintTelemetry(const Position& msg, double speed) {
  if (!msg.has_position_m()) {
    std::cout << std::format(
        "Sensor {:02d} | t={}ms | pos: (   N/A,    N/A,  N/A)m | speed: {:4.2f} m/s\n",
        msg.sensorid(), msg.timestamp_ms(), speed);
    return;
  }
  std::cout << std::format(
      "Sensor {:02d} | t={}ms | pos: ({:6.2f}, {:6.2f}, {:4.2f})m | speed: {:4.2f} m/s\n",
      msg.sensorid(), msg.timestamp_ms(), msg.position_m().x_m(), msg.position_m().y_m(),
      msg.position_m().z_m(), speed);
}

/// \brief Optional callback handler invoked on each ingested telemetry packet.
using TelemetryHandler = std::function<void(const Position&, double)>;

}  // namespace kinexon

#endif  // KINEXON_SENSOR_STATE_H_
