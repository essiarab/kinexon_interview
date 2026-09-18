// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Telemetry subscriber orchestration engine runner and lifecycle management.

#ifndef KINEXON_SUBSCRIBER_ENGINE_H_
#define KINEXON_SUBSCRIBER_ENGINE_H_

#include <atomic>
#include <iostream>
#include <string>
#include <unordered_map>
#include <utility>

#include "position.pb.h"
#include "sensor_state.h"
#include "util/scoped_engine_run.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {

// ============================================================================
// Telemetry Subscriber Engine
// ============================================================================

/// \brief Encapsulates the entire telemetry ingestion, tracking, and logging lifecycle.
class SubscriberEngine {
 public:
  explicit SubscriberEngine(std::string endpoint = "tcp://localhost:5556",
                            TelemetryHandler on_telemetry = PrintTelemetry)
      : endpoint_(std::move(endpoint)),
        sub_(endpoint_),
        on_telemetry_(std::move(on_telemetry)) {
    sub_.RawSocket().set(zmq::sockopt::rcvtimeo, 250);
  }

  /// \brief Ingests a single packet, computes velocity, and invokes the handler.
  bool Step(zmq::recv_flags flags = zmq::recv_flags::none) {
    if (sub_.Recv(msg_, flags)) {
      const double speed = history_[msg_.sensorid()].Update(msg_);
      if (on_telemetry_) {
        on_telemetry_(msg_, speed);
      }
      return true;
    }
    return false;
  }

  /// \brief Enters stream ingestion loop until Stop() is invoked.
  int Run() {
    ScopedEngineRun guard(this);

    std::cout << "[Subscriber] Listening on " << endpoint_ << "...\n\n";

    while (running_) {
      Step();
    }

    std::cout << "\n[Subscriber] Exited cleanly.\n";
    return 0;
  }

  /// \brief Signals the ingestion loop to terminate cleanly.
  void Stop() { running_ = false; }

  /// \brief Queries whether the subscriber engine loop is actively running.
  bool IsRunning() const { return running_.load(); }

  const std::unordered_map<uint64_t, SensorState>& History() const { return history_; }

 private:
  std::string endpoint_;
  ZmqSubscriber sub_;
  TelemetryHandler on_telemetry_;
  std::unordered_map<uint64_t, SensorState> history_;
  Position msg_;
  std::atomic<bool> running_{false};
  friend class ScopedEngineRun<SubscriberEngine>;
};

}  // namespace kinexon

#endif  // KINEXON_SUBSCRIBER_ENGINE_H_
