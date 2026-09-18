// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// High-resolution nanosecond micro-benchmarking suite for SimplePlayer
// kinematics and Protocol Buffers serialization.

#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "position.pb.h"
#include "simple_player.h"
#include "simple_sensor_track.h"

namespace {

void BenchmarkSensorTrackUpdate() {
  std::cout << "\n=================================================================\n";
  std::cout << " Benchmark 3: SimpleSensorTrack::Update (Visualization Track Update)\n";
  std::cout << "=================================================================\n";

  kinexon::simple_viewer::SimpleSensorTrack track(1);
  kinexon::Position msg;
  msg.set_sensorid(1);

  std::mt19937 rng(1337);
  std::uniform_real_distribution<float> dist_pos(0.0f, 100.0f);

  // Warm-up phase
  for (int i = 0; i < 50'000; ++i) {
    msg.set_timestamp_ms(1000 + i * 100);
    auto* pos = msg.mutable_position_m();
    pos->set_x_m(dist_pos(rng));
    pos->set_y_m(dist_pos(rng));
    pos->set_z_m(1.5f);
    track.Update(msg);
  }

  // Generate test dataset to avoid RNG overhead inside timed loop
  constexpr int kIterations = 10'000'000;
  std::vector<kinexon::Position> msgs(1000);
  for (int i = 0; i < 1000; ++i) {
    msgs[i].set_sensorid(1);
    msgs[i].set_timestamp_ms(1000 + i * 100);
    auto* pos = msgs[i].mutable_position_m();
    pos->set_x_m(dist_pos(rng));
    pos->set_y_m(dist_pos(rng));
    pos->set_z_m(1.5f);
  }

  const auto start = std::chrono::high_resolution_clock::now();

  for (int i = 0; i < kIterations; ++i) {
    track.Update(msgs[i % 1000]);
  }

  const auto end = std::chrono::high_resolution_clock::now();
  const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  const double ns_per_op = static_cast<double>(total_ns) / kIterations;
  const double ops_per_sec = (1.0e9 / static_cast<double>(total_ns)) * kIterations;

  std::cout << " Iterations:    " << kIterations << "\n";
  std::cout << " Total Time:    " << (total_ns / 1.0e6) << " ms\n";
  std::cout << " Latency:       " << std::fixed << std::setprecision(2) << ns_per_op
            << " ns / op\n";
  std::cout << " Throughput:    " << std::fixed << std::setprecision(0) << (ops_per_sec / 1.0e6)
            << " million updates / sec\n";
  std::cout << "=================================================================\n\n";
}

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

  std::cout << " Iterations:    " << kIterations << "\n";
  std::cout << " Total Time:    " << (total_ns / 1.0e6) << " ms\n";
  std::cout << " Latency:       " << std::fixed << std::setprecision(2) << ns_per_op
            << " ns / op\n";
  std::cout << " Throughput:    " << std::fixed << std::setprecision(0) << (ops_per_sec / 1.0e6)
            << " million steps / sec\n";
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

  std::cout << " Iterations:    " << kIterations << "\n";
  std::cout << " Total Time:    " << (total_ns / 1.0e6) << " ms\n";
  std::cout << " Avg Wire Size: " << (total_bytes / static_cast<double>(kIterations)) << " bytes\n";
  std::cout << " Latency:       " << std::fixed << std::setprecision(2) << ns_per_op
            << " ns / msg\n";
  std::cout << " Throughput:    " << std::fixed << std::setprecision(0) << (msgs_per_sec / 1.0e6)
            << " million msgs / sec (" << std::setprecision(2) << mb_per_sec << " MB/s)\n";
  std::cout << "=================================================================\n\n";
}

}  // namespace

int main() {
  std::cout << "=================================================================\n";
  std::cout << " Kinexon Simple LPS Performance & Throughput Microbenchmark\n";
  std::cout << "=================================================================";

  BenchmarkKinematicStep();
  BenchmarkSerialization();
  BenchmarkSensorTrackUpdate();

  return 0;
}
