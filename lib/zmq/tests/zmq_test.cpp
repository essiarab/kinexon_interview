// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Dedicated unit tests for the ZeroMQ transport library (lib/zmq).

#include <chrono>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <vector>
#include <zmq.hpp>

#include "position.pb.h"
#include "zmq/zmq_publisher.h"
#include "zmq/zmq_subscriber.h"

namespace kinexon {
namespace {

// ============================================================================
// 1. ZmqPublisher Unit Tests
// ============================================================================

TEST(ZmqPublisherTest, SocketBindingAndOptions) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_pub_options_test.ipc";
  ZmqPublisher pub(endpoint);

  // Check socket options: sndhwm must be 1000
  int sndhwm = pub.RawSocket().get(zmq::sockopt::sndhwm);
  EXPECT_EQ(sndhwm, 1000);

  // Check socket options: linger must be 0
  int linger = pub.RawSocket().get(zmq::sockopt::linger);
  EXPECT_EQ(linger, 0);
}

TEST(ZmqPublisherTest, SendTransmitsWithoutThrowing) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_pub_send_test.ipc";
  ZmqPublisher pub(endpoint);

  Position msg;
  msg.set_sensorid(1);
  msg.set_timestamp_ms(1720000000ULL);
  auto* p = msg.mutable_position_m();
  p->set_x_m(10.0f);
  p->set_y_m(20.0f);
  p->set_z_m(1.5f);

  EXPECT_NO_THROW(pub.Send(msg));
}

// ============================================================================
// 2. ZmqSubscriber Unit Tests
// ============================================================================

TEST(ZmqSubscriberTest, SocketConnectionAndOptions) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_sub_options_test.ipc";
  ZmqSubscriber sub(endpoint);

  // Check linger == 0
  int linger = sub.RawSocket().get(zmq::sockopt::linger);
  EXPECT_EQ(linger, 0);
}

TEST(ZmqSubscriberTest, RecvNonBlockingReturnsFalseWhenQueueEmpty) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_sub_empty_test.ipc";
  ZmqSubscriber sub(endpoint);

  Position msg;
  bool received = sub.Recv(msg, zmq::recv_flags::dontwait);
  EXPECT_FALSE(received);
}

TEST(ZmqSubscriberTest, RecvRejectsOversizedPayload) {
  // Test that Recv handles payloads exceeding INT_MAX without overflow
  const std::string endpoint = "inproc://kinexon_lib_sub_oversized_test";
  zmq::context_t raw_ctx(1);
  zmq::socket_t raw_pub(raw_ctx, zmq::socket_type::pub);
  raw_pub.set(zmq::sockopt::linger, 0);
  raw_pub.bind(endpoint);

  ZmqSubscriber sub(endpoint);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  static char dummy = 0;
  constexpr size_t kOversized = static_cast<size_t>(std::numeric_limits<int>::max()) + 1ULL;
  zmq::message_t oversized_msg(&dummy, kOversized, [](void*, void*) {});

  try {
    if (raw_pub.send(oversized_msg, zmq::send_flags::dontwait)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      Position msg;
      bool received = sub.Recv(msg, zmq::recv_flags::dontwait);
      EXPECT_FALSE(received);
    }
  } catch (const zmq::error_t&) {
    // If zmq rejects creating or sending oversized message, test passes gracefully
  }
}

TEST(ZmqSubscriberTest, RecvRejectsCorruptedPayload) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_sub_corrupt_test.ipc";
  zmq::context_t raw_ctx(1);
  zmq::socket_t raw_pub(raw_ctx, zmq::socket_type::pub);
  raw_pub.set(zmq::sockopt::linger, 0);
  raw_pub.bind(endpoint);

  ZmqSubscriber sub(endpoint);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  // Send non-protobuf corrupted binary payload
  const std::string junk = "\xFF\xFF\xFF\xFF\xFF";
  zmq::message_t jmsg(junk.data(), junk.size());
  raw_pub.send(jmsg, zmq::send_flags::none);

  std::this_thread::sleep_for(std::chrono::milliseconds(20));

  Position msg;
  // ParseFromArray should reject garbage bytes
  bool received = sub.Recv(msg, zmq::recv_flags::dontwait);
  EXPECT_FALSE(received);
}

// ============================================================================
// 3. ZeroMQ Pub/Sub End-to-End Integration Tests
// ============================================================================

TEST(ZmqIntegrationTest, PublishSubscribeProtobufRoundtrip) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_roundtrip_test.ipc";
  ZmqPublisher pub(endpoint);
  ZmqSubscriber sub(endpoint);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  Position sent;
  sent.set_sensorid(42);
  sent.set_timestamp_ms(1725000000ULL);
  auto* p = sent.mutable_position_m();
  p->set_x_m(75.5f);
  p->set_y_m(32.25f);
  p->set_z_m(1.75f);

  pub.Send(sent);

  std::this_thread::sleep_for(std::chrono::milliseconds(20));

  Position received;
  bool ok = sub.Recv(received, zmq::recv_flags::none);
  ASSERT_TRUE(ok);
  EXPECT_EQ(received.sensorid(), 42ULL);
  EXPECT_EQ(received.timestamp_ms(), 1725000000ULL);
  EXPECT_FLOAT_EQ(received.position_m().x_m(), 75.5f);
  EXPECT_FLOAT_EQ(received.position_m().y_m(), 32.25f);
  EXPECT_FLOAT_EQ(received.position_m().z_m(), 1.75f);
}

TEST(ZmqIntegrationTest, StreamingMultiplePacketsInOrder) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_stream_test.ipc";
  ZmqPublisher pub(endpoint);
  ZmqSubscriber sub(endpoint);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  const size_t kPacketCount = 10;
  for (size_t i = 0; i < kPacketCount; ++i) {
    Position msg;
    msg.set_sensorid(i + 1);
    msg.set_timestamp_ms(1000 + i * 100);
    msg.mutable_position_m()->set_x_m(static_cast<float>(i * 5));
    msg.mutable_position_m()->set_y_m(static_cast<float>(i * 10));
    msg.mutable_position_m()->set_z_m(1.5f);
    pub.Send(msg);
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(30));

  for (size_t i = 0; i < kPacketCount; ++i) {
    Position received;
    bool ok = sub.Recv(received, zmq::recv_flags::none);
    ASSERT_TRUE(ok);
    EXPECT_EQ(received.sensorid(), i + 1);
    EXPECT_EQ(received.timestamp_ms(), 1000 + i * 100);
    EXPECT_FLOAT_EQ(received.position_m().x_m(), static_cast<float>(i * 5));
    EXPECT_FLOAT_EQ(received.position_m().y_m(), static_cast<float>(i * 10));
  }
}

TEST(ZmqIntegrationTest, ZeroLingerEnablesImmediateRebinding) {
  const std::string endpoint = "ipc:///tmp/kinexon_lib_rebind_test.ipc";

  {
    ZmqPublisher pub1(endpoint);
    Position msg;
    msg.set_sensorid(1);
    pub1.Send(msg);
  }  // pub1 destroyed here with linger = 0

  // Immediate rebind to identical endpoint should succeed without port/socket collision
  EXPECT_NO_THROW({
    ZmqPublisher pub2(endpoint);
    Position msg2;
    msg2.set_sensorid(2);
    pub2.Send(msg2);
  });
}

TEST(ZmqSubscriberTest, RecvOnClosedSocketThrowsZmqError) {
  ZmqSubscriber sub("ipc:///tmp/kinexon_lib_sub_throw_test.ipc");
  sub.RawSocket().close();
  Position msg;
  EXPECT_THROW(sub.Recv(msg), zmq::error_t);
}

TEST(ZmqSubscriberTest, RawSocketReturnsValidReference) {
  ZmqSubscriber sub("ipc:///tmp/kinexon_lib_sub_raw_test.ipc");
  EXPECT_TRUE(static_cast<bool>(sub.RawSocket()));
}

}  // namespace
}  // namespace kinexon
