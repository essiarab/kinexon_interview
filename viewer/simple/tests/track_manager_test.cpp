// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for TrackManager.

#include "track_manager.h"

#include <gtest/gtest.h>
#include <string>

#include "position.pb.h"
#include "zmq/zmq_publisher.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {
namespace simple_viewer {
namespace {

Position CreateTestPosition(uint64_t sensor_id, float x, float y, float z, uint64_t ts) {
  Position pos;
  pos.set_sensorid(sensor_id);
  pos.set_timestamp_ms(ts);
  auto* coords = pos.mutable_position_m();
  coords->set_x_m(x);
  coords->set_y_m(y);
  coords->set_z_m(z);
  return pos;
}

TEST(TrackManagerTest, DefaultStateIsEmpty) {
  TrackManager manager;
  EXPECT_TRUE(manager.Empty());
  EXPECT_EQ(manager.Count(), 0u);
  EXPECT_TRUE(manager.Snapshot().empty());
}

TEST(TrackManagerTest, UpdateTracksAndQueries) {
  TrackManager manager;
  Position p1 = CreateTestPosition(101, 10.0f, 20.0f, 1.0f, 1000);
  manager.Update(p1);

  EXPECT_FALSE(manager.Empty());
  EXPECT_EQ(manager.Count(), 1u);

  bool inspected = false;
  manager.WithTracks([&](const auto& tracks) {
    auto it = tracks.find(101);
    ASSERT_NE(it, tracks.end());
    EXPECT_FLOAT_EQ(it->second.X(), 10.0f);
    EXPECT_FLOAT_EQ(it->second.Y(), 20.0f);
    inspected = true;
  });
  EXPECT_TRUE(inspected);

  auto snap = manager.Snapshot();
  EXPECT_EQ(snap.size(), 1u);
  EXPECT_FLOAT_EQ(snap[101].X(), 10.0f);

  manager.Clear();
  EXPECT_TRUE(manager.Empty());
  EXPECT_EQ(manager.Count(), 0u);
}

TEST(TrackManagerTest, DrainFromZeroMQ) {
  const std::string endpoint = "ipc:///tmp/kinexon_tm_drain_test.ipc";
  ZmqPublisher pub(endpoint);
  ZmqSubscriber sub(endpoint);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  TrackManager manager;
  EXPECT_EQ(manager.Drain(sub), 0u);

  Position p1 = CreateTestPosition(1, 15.0f, 25.0f, 0.5f, 1000);
  Position p2 = CreateTestPosition(2, 35.0f, 45.0f, 0.5f, 1000);
  pub.Send(p1);
  pub.Send(p2);
  std::this_thread::sleep_for(std::chrono::milliseconds(60));

  size_t drained = manager.Drain(sub);
  EXPECT_GE(drained, 2u);
  EXPECT_EQ(manager.Count(), 2u);
}

TEST(TrackManagerTest, DrainRespectsMaxBatchLimit) {
  const std::string endpoint = "ipc:///tmp/kinexon_tm_max_batch_test.ipc";
  ZmqPublisher pub(endpoint);
  ZmqSubscriber sub(endpoint);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  TrackManager manager;
  // Send 10 messages
  for (uint64_t i = 1; i <= 10; ++i) {
    Position p = CreateTestPosition(i, static_cast<float>(i), static_cast<float>(i), 0.5f, 1000);
    pub.Send(p);
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(60));

  // Drain with max_batch = 3
  size_t drained_first = manager.Drain(sub, 3);
  EXPECT_EQ(drained_first, 3u);
  EXPECT_EQ(manager.Count(), 3u);

  // Remaining messages drained in subsequent step
  size_t drained_second = manager.Drain(sub, 100);
  EXPECT_EQ(drained_second, 7u);
  EXPECT_EQ(manager.Count(), 10u);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
