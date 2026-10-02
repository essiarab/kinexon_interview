// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// High-resolution nanosecond micro-benchmarking suite for SimplePlayer
// kinematics, Protocol Buffers serialization, and SensorState speed derivation.

#include <chrono>
#include <format>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "position.pb.h"
#include "sensor_state.h"
#include "simple_player.h"
#include "track_manager.h"
#include "zmq/zmq_publisher.h"
#include "zmq/zmq_subscriber.h"

namespace {

void BenchmarkKinematicStep() {
  std::cout << "\n=================================================================\n";
  std::cout << " Benchmark 1: SimplePlayer::Step (Kinematics & Clamping)\n";
  std::cout << "=================================================================\n";

  kinexon::SimplePlayer player(1, 50.0f, 50.0f, 1.5f, 5.0f, 5.0f);
  std::mt19937 rng(1337);

  // Warm-up phase
  for (int i = 0; i < 50'000; ++i) {
    player.Step(0.1f, rng);
  }

  constexpr int kIterations = 2'000'000;
  const auto start = std::chrono::high_resolution_clock::now();

  for (int i = 0; i < kIterations; ++i) {
    player.Step(0.1f, rng);
  }

  const auto end = std::chrono::high_resolution_clock::now();
  const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  const double ns_per_op = static_cast<double>(total_ns) / kIterations;
  const double ops_per_sec = (1.0e9 / static_cast<double>(total_ns)) * kIterations;

  std::cout << std::format(" Iterations:    {}\n", kIterations);
  std::cout << std::format(" Total Time:    {:.4f} ms\n", static_cast<double>(total_ns) / 1.0e6);
  std::cout << std::format(" Latency:       {:.2f} ns / op\n", ns_per_op);
  std::cout << std::format(" Throughput:    {:.0f} million steps / sec\n", ops_per_sec / 1.0e6);
}

void BenchmarkSerialization() {
  std::cout << "\n=================================================================\n";
  std::cout << " Benchmark 2: SimplePlayer::ToProto & Byte Serialization\n";
  std::cout << "=================================================================\n";

  kinexon::SimplePlayer player(1, 42.0f, 78.5f, 1.5f, 2.5f, -3.1f);
  std::mt19937 rng(1337);
  kinexon::Position msg;
  std::string buffer;
  buffer.reserve(128);

  // Warm-up phase
  for (int i = 0; i < 50'000; ++i) {
    player.ToProto(msg, 1720000000ULL + i, rng);
    msg.SerializeToString(&buffer);
  }

  constexpr int kIterations = 1'000'000;
  size_t total_bytes = 0;
  const auto start = std::chrono::high_resolution_clock::now();

  for (int i = 0; i < kIterations; ++i) {
    player.ToProto(msg, 1720000000ULL + i, rng);
    msg.SerializeToString(&buffer);
    total_bytes += buffer.size();
  }

  const auto end = std::chrono::high_resolution_clock::now();
  const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  const double ns_per_op = static_cast<double>(total_ns) / kIterations;
  const double msgs_per_sec = (1.0e9 / static_cast<double>(total_ns)) * kIterations;
  const double mb_per_sec = (static_cast<double>(total_bytes) / (1024.0 * 1024.0)) /
                            (static_cast<double>(total_ns) / 1.0e9);

  std::cout << std::format(" Iterations:    {}\n", kIterations);
  std::cout << std::format(" Total Time:    {:.2f} ms\n", static_cast<double>(total_ns) / 1.0e6);
  std::cout << std::format(" Avg Wire Size: {:.1f} bytes\n",
                           static_cast<double>(total_bytes) / kIterations);
  std::cout << std::format(" Latency:       {:.2f} ns / msg\n", ns_per_op);
  std::cout << std::format(" Throughput:    {:.0f} million msgs / sec ({:.2f} MB/s)\n",
                           msgs_per_sec / 1.0e6, mb_per_sec);
  std::cout << "=================================================================\n\n";
}

void BenchmarkSensorStateUpdate() {
  std::cout << "\n=================================================================\n";
  std::cout << " Benchmark 3: SensorState::Update (Speed Derivation)\n";
  std::cout << "=================================================================\n";

  kinexon::SensorState state;
  state.Update(1000, 10.0f, 20.0f);

  constexpr int kIterations = 10'000'000;

  // Warm-up phase
  for (int i = 0; i < 50'000; ++i) {
    const uint64_t ts = 1000 + i * 100;
    const float x = 10.0f + static_cast<float>(i % 100) * 0.1f;
    const float y = 20.0f + static_cast<float>(i % 100) * 0.1f;
    state.Update(ts, x, y);
  }

  double sum_speed = 0.0;
  const auto start = std::chrono::high_resolution_clock::now();

  for (int i = 0; i < kIterations; ++i) {
    const uint64_t ts = 1000 + i * 100;
    const float x = 10.0f + static_cast<float>(i % 100) * 0.1f;
    const float y = 20.0f + static_cast<float>(i % 100) * 0.1f;
    sum_speed += state.Update(ts, x, y);
  }

  const auto end = std::chrono::high_resolution_clock::now();
  const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  const double ns_per_op = static_cast<double>(total_ns) / kIterations;
  const double ops_per_sec = (1.0e9 / static_cast<double>(total_ns)) * kIterations;

  std::cout << std::format(" Iterations:    {}\n", kIterations);
  std::cout << std::format(" Total Time:    {:.2f} ms\n", static_cast<double>(total_ns) / 1.0e6);
  std::cout << std::format(" Latency:       {:.2f} ns / op\n", ns_per_op);
  std::cout << std::format(" Throughput:    {:.0f} million updates / sec\n", ops_per_sec / 1.0e6);
  std::cout << std::format(" Sum Check:     {:.2f}\n", sum_speed);
  std::cout << "=================================================================\n\n";
}

void BenchmarkTrackManagerDrain() {
  std::cout << "\n=================================================================\n";
  std::cout << " Benchmark 4: TrackManager::Drain (Telemetry Packet Ingestion)\n";
  std::cout << "=================================================================\n";

  const std::string endpoint = "ipc:///tmp/kinexon_bm_track_manager.ipc";
  kinexon::ZmqPublisher pub(endpoint);
  kinexon::ZmqSubscriber sub(endpoint);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  kinexon::simple_viewer::TrackManager manager;

  constexpr int kBatches = 2000;
  constexpr int kSubBatchSize = 100;

  std::vector<kinexon::Position> messages;
  messages.reserve(kSubBatchSize);
  for (int i = 0; i < kSubBatchSize; ++i) {
    kinexon::Position msg;
    msg.set_sensorid((i % 22) + 1);
    msg.set_timestamp_ms(1720000000ULL + i);
    auto* p = msg.mutable_position_m();
    p->set_x_m(10.0f + static_cast<float>(i % 100));
    p->set_y_m(20.0f + static_cast<float>(i % 100));
    p->set_z_m(1.5f);
    messages.push_back(msg);
  }

  // Warm-up phase
  for (const auto& msg : messages) {
    pub.Send(msg);
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  manager.Drain(sub);

  size_t total_drained = 0;
  const auto start = std::chrono::high_resolution_clock::now();

  for (int b = 0; b < kBatches; ++b) {
    for (const auto& msg : messages) {
      pub.Send(msg);
    }
    // Allow ZMQ transport to deliver socket messages then drain
    size_t batch_drained = 0;
    int retries = 0;
    while (batch_drained < kSubBatchSize && retries < 100) {
      size_t drained = manager.Drain(sub);
      if (drained == 0) {
        std::this_thread::yield();
        ++retries;
      } else {
        batch_drained += drained;
      }
    }
    total_drained += batch_drained;
  }

  const auto end = std::chrono::high_resolution_clock::now();
  const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  const double ns_per_msg = static_cast<double>(total_ns) / static_cast<double>(total_drained);
  const double msgs_per_sec =
      (1.0e9 / static_cast<double>(total_ns)) * static_cast<double>(total_drained);

  std::cout << std::format(" Messages Drained: {}\n", total_drained);
  std::cout << std::format(" Total Time:       {:.2f} ms\n", static_cast<double>(total_ns) / 1.0e6);
  std::cout << std::format(" Latency:          {:.2f} ns / msg\n", ns_per_msg);
  std::cout << std::format(" Throughput:       {:.2f} million msgs / sec\n", msgs_per_sec / 1.0e6);
  std::cout << "=================================================================\n\n";
}

}  // namespace

int main() noexcept {
  try {
    std::cout << "=================================================================\n";
    std::cout << " Kinexon Simple LPS Performance & Throughput Microbenchmark\n";
    std::cout << "=================================================================";

    BenchmarkKinematicStep();
    BenchmarkSerialization();
    BenchmarkSensorStateUpdate();
    BenchmarkTrackManagerDrain();
  } catch (const std::exception& e) {
    std::cerr << "Benchmark failed with exception: " << e.what() << "\n";
    return 1;
  } catch (...) {
    std::cerr << "Benchmark failed with unknown exception.\n";
    return 1;
  }

  return 0;
}
