// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Thread-safe repository for sensor tracking state and telemetry packet ingestion.

#ifndef KINEXON_SIMPLE_TRACK_MANAGER_H_
#define KINEXON_SIMPLE_TRACK_MANAGER_H_

#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

#include "position.pb.h"
#include "simple_sensor_track.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {
namespace simple_viewer {

/// \brief Maximum telemetry messages processed per Drain step to prevent memory exhaustion
/// and event loop thread starvation (DoS defense).
constexpr size_t kMaxDrainBatch = 10'000;

/// \brief Thread-safe manager for athlete telemetry tracks.
class TrackManager {
 public:
  TrackManager() = default;

  /// \brief Updates or creates an individual sensor track from a Position packet.
  void Update(const Position& msg) {
    std::lock_guard<std::mutex> lock(mutex_);
    tracks_[msg.sensorid()].Update(msg);
  }

  /// \brief Drains queued telemetry packets from ZeroMQ non-blocking up to max_batch limit.
  /// \return Number of packets successfully processed.
  size_t Drain(ZmqSubscriber& subscriber, size_t max_batch = kMaxDrainBatch) {
    Position msg;
    size_t count = 0;
    std::vector<Position> batch;
    while (count < max_batch && subscriber.Recv(msg, zmq::recv_flags::dontwait)) {
      batch.push_back(std::move(msg));
      ++count;
    }
    if (!batch.empty()) {
      std::lock_guard<std::mutex> lock(mutex_);
      for (const auto& pos : batch) {
        tracks_[pos.sensorid()].Update(pos);
      }
    }
    return count;
  }

  /// \brief Returns the number of currently tracked athletes.
  [[nodiscard]] size_t Count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tracks_.size();
  }

  /// \brief Checks whether any athlete tracks are currently recorded.
  [[nodiscard]] bool Empty() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tracks_.empty();
  }

  /// \brief Clears all historical sensor tracking state.
  void Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    tracks_.clear();
  }

  /// \brief Returns an atomic snapshot copy of all active sensor tracks.
  [[nodiscard]] std::unordered_map<uint64_t, SimpleSensorTrack> Snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tracks_;
  }

  /// \brief Executes a callable with a const reference to the internal tracks under lock.
  template <typename Fn>
  auto WithTracks(Fn&& fn) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return fn(tracks_);
  }

 private:
  mutable std::mutex mutex_;
  std::unordered_map<uint64_t, SimpleSensorTrack> tracks_;
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_TRACK_MANAGER_H_
