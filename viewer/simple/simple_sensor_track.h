// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Defines visual palette colors and historical sensor tracking state.

#ifndef KINEXON_SIMPLE_SENSOR_TRACK_H_
#define KINEXON_SIMPLE_SENSOR_TRACK_H_

#include <cmath>
#include <cstdint>
#include <deque>
#include <opencv2/core.hpp>
#include <vector>

#include "position.pb.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Visual Color Palette
// ============================================================================

namespace Palette {
const cv::Scalar kGrass(22, 68, 22);             ///< Solid dark green pitch lawn.
const cv::Scalar kWhiteLines(240, 240, 240);     ///< Boundary and center markings.
const cv::Scalar kTextPrimary(255, 255, 255);    ///< Primary high-contrast text.
const cv::Scalar kTextSecondary(200, 200, 200);  ///< Secondary annotations.

inline cv::Scalar GetSensorColor(uint64_t sensor_id) {
  static const std::vector<cv::Scalar> kColors = {
      cv::Scalar(0, 0, 255),      // S1: Red
      cv::Scalar(255, 140, 0),    // S2: Deep Sky Blue
      cv::Scalar(0, 215, 255),    // S3: Gold
      cv::Scalar(255, 0, 255),    // S4: Magenta
      cv::Scalar(0, 255, 255),    // S5: Yellow
      cv::Scalar(255, 191, 0),    // S6: Sky Blue
      cv::Scalar(180, 105, 255),  // S7: Light Pink
      cv::Scalar(0, 165, 255),    // S8: Orange
      cv::Scalar(50, 205, 50),    // S9: Lime Green
      cv::Scalar(226, 43, 138),   // S10: Violet
      cv::Scalar(128, 0, 255),    // S11: Purple
      cv::Scalar(0, 255, 128),    // S12: Spring Green
      cv::Scalar(255, 0, 128),    // S13: Rose
      cv::Scalar(255, 215, 0),    // S14: Amber
      cv::Scalar(60, 180, 75),    // S15: Grass Green
      cv::Scalar(70, 240, 240)    // S16: Aqua
  };
  return kColors[(sensor_id - 1) % kColors.size()];
}
}  // namespace Palette

// ============================================================================
// Fixed Tracking Constants
// ============================================================================

constexpr size_t kMaxTrailLength = 25;

// ============================================================================
// Sensor Tracking State
// ============================================================================

/// \brief Encapsulated historical sensor state, instantaneous velocity, and metric breadcrumb
/// trail.
class SimpleSensorTrack {
 public:
  SimpleSensorTrack() = default;
  explicit SimpleSensorTrack(uint64_t sensor_id)
      : sensor_id_(sensor_id),
        color_(Palette::GetSensorColor(sensor_id)),
        color_initialized_(true) {}

  void Update(const Position& msg) {
    if (!msg.has_position_m()) {
      return;
    }

    float prev_x = x_;
    float prev_y = y_;
    uint64_t prev_ts = timestamp_ms_;

    // Performance Optimization: Only update sensor color when unitialized or sensor_id changes
    // to bypass redundant palette color lookups on every packet update.
    if (!color_initialized_ || sensor_id_ != msg.sensorid()) {
      sensor_id_ = msg.sensorid();
      color_ = Palette::GetSensorColor(sensor_id_);
      color_initialized_ = true;
    }

    x_ = msg.position_m().x_m();
    y_ = msg.position_m().y_m();
    z_ = msg.position_m().z_m();
    timestamp_ms_ = msg.has_timestamp_ms() ? msg.timestamp_ms() : 0;

    if (prev_ts > 0 && timestamp_ms_ > prev_ts) {
      double dt = static_cast<double>(timestamp_ms_ - prev_ts) / 1000.0;
      // Fast Euclidean distance calculation using std::sqrt instead of std::hypot overhead.
      const auto dx = static_cast<double>(x_ - prev_x);
      const auto dy = static_cast<double>(y_ - prev_y);
      double dist = std::sqrt(dx * dx + dy * dy);
      speed_mps_ = dist / dt;
      if (dist > 0.005) {
        vx_ = static_cast<float>(dx / dt);
        vy_ = static_cast<float>(dy / dt);
        heading_rad_ = std::atan2(static_cast<float>(dy), static_cast<float>(dx));
        has_heading_ = true;
      }
    }

    trail_.emplace_back(x_, y_);
    if (trail_.size() > kMaxTrailLength) {
      trail_.pop_front();
    }
  }

  void ClearTrail() { trail_.clear(); }

  // Const Accessors
  [[nodiscard]] uint64_t SensorId() const { return sensor_id_; }
  [[nodiscard]] float X() const { return x_; }
  [[nodiscard]] float Y() const { return y_; }
  [[nodiscard]] float Z() const { return z_; }
  [[nodiscard]] uint64_t TimestampMs() const { return timestamp_ms_; }
  [[nodiscard]] double Speed() const { return speed_mps_; }
  [[nodiscard]] float Vx() const noexcept { return vx_; }
  [[nodiscard]] float Vy() const noexcept { return vy_; }
  [[nodiscard]] float HeadingRad() const noexcept { return heading_rad_; }
  [[nodiscard]] bool HasHeading() const noexcept { return has_heading_; }
  [[nodiscard]] const cv::Scalar& Color() const { return color_; }
  [[nodiscard]] const std::deque<cv::Point2f>& Trail() const { return trail_; }

  void SetHeading(float rad) noexcept {
    heading_rad_ = rad;
    has_heading_ = true;
  }
  void SetVelocity(float vx, float vy) noexcept {
    vx_ = vx;
    vy_ = vy;
  }

 private:
  uint64_t sensor_id_{0};
  float x_{0.0f};
  float y_{0.0f};
  float z_{0.0f};
  float vx_{0.0f};
  float vy_{0.0f};
  float heading_rad_{0.0f};
  bool has_heading_{false};
  uint64_t timestamp_ms_{0};
  double speed_mps_{0.0};
  cv::Scalar color_{Palette::kTextPrimary};
  bool color_initialized_{false};
  std::deque<cv::Point2f> trail_;
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_SENSOR_TRACK_H_
