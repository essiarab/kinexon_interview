// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for SnapshotRunner.

#include "snapshot_runner.h"

#include <atomic>
#include <filesystem>
#include <gtest/gtest.h>
#include <opencv2/core.hpp>

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(SnapshotRunnerTest, ShouldStopWithFramesTarget) {
  SnapshotOptions options{"/tmp/test_snap.png", 10, 0.0f};

  // Frames not reached, has tracks, elapsed < 5s
  EXPECT_FALSE(SnapshotRunner::ShouldStop(options, 5, 2, 1.0));

  // Frames reached
  EXPECT_TRUE(SnapshotRunner::ShouldStop(options, 5, 10, 1.0));
  EXPECT_TRUE(SnapshotRunner::ShouldStop(options, 5, 12, 1.0));

  // Frames not reached, but empty tracks and timeout > 5.0s
  EXPECT_FALSE(SnapshotRunner::ShouldStop(options, 0, 2, 4.0));
  EXPECT_TRUE(SnapshotRunner::ShouldStop(options, 0, 2, 5.1));
}

TEST(SnapshotRunnerTest, ShouldStopWithDurationTarget) {
  SnapshotOptions options{"/tmp/test_snap.png", 100, 20.0f};

  // Duration not reached
  EXPECT_FALSE(SnapshotRunner::ShouldStop(options, 3, 5, 1.0));

  // Duration reached
  EXPECT_TRUE(SnapshotRunner::ShouldStop(options, 3, 5, 20.0));
  EXPECT_TRUE(SnapshotRunner::ShouldStop(options, 3, 5, 25.0));

  // Duration not reached, but empty tracks and timeout > 10.0s
  EXPECT_FALSE(SnapshotRunner::ShouldStop(options, 0, 0, 8.0));
  EXPECT_TRUE(SnapshotRunner::ShouldStop(options, 0, 0, 10.5));
}

TEST(SnapshotRunnerTest, RunExecutesCaptureByFrames) {
  const std::string out_path = "/tmp/kinexon_snap_runner_frames.png";
  if (std::filesystem::exists(out_path)) {
    std::filesystem::remove(out_path);
  }

  SnapshotOptions options{out_path, 2, 0.0f};
  std::atomic<bool> running{true};
  int step_calls = 0;

  int result = SnapshotRunner::Run(
      options, running,
      [&]() {
        ++step_calls;
        return 1;
      },
      []() { return cv::Mat::zeros(50, 50, CV_8UC3); }, []() { return 1; });

  EXPECT_EQ(result, 0);
  EXPECT_GE(step_calls, 2);
  EXPECT_TRUE(std::filesystem::exists(out_path));
  std::filesystem::remove(out_path);
}

TEST(SnapshotRunnerTest, RunExecutesCaptureByDuration) {
  const std::string out_path = "/tmp/kinexon_snap_runner_dur.png";
  if (std::filesystem::exists(out_path)) {
    std::filesystem::remove(out_path);
  }

  SnapshotOptions options{out_path, 100, 0.05f};
  std::atomic<bool> running{true};

  int result = SnapshotRunner::Run(
      options, running, []() { return 1; }, []() { return cv::Mat::zeros(50, 50, CV_8UC3); },
      []() { return 1; });

  EXPECT_EQ(result, 0);
  EXPECT_TRUE(std::filesystem::exists(out_path));
  std::filesystem::remove(out_path);
}

TEST(SnapshotRunnerTest, WriteSnapshotImageReportsFailuresInsteadOfThrowing) {
  const cv::Mat frame = cv::Mat::zeros(10, 10, CV_8UC3);
  // Unsupported extension: cv::imwrite throws cv::Exception.
  EXPECT_FALSE(WriteSnapshotImage("/tmp/kinexon_snap.unsupported_ext", frame));
  // Missing directory: cv::imwrite returns false.
  EXPECT_FALSE(WriteSnapshotImage("/nonexistent_kinexon_dir/snap.png", frame));
}

TEST(SnapshotRunnerTest, WriteSnapshotImageRejectsPathTraversal) {
  const cv::Mat frame = cv::Mat::zeros(10, 10, CV_8UC3);
  EXPECT_FALSE(WriteSnapshotImage("../traversal.png", frame));
  EXPECT_FALSE(WriteSnapshotImage("/tmp/../traversal.png", frame));
  EXPECT_FALSE(WriteSnapshotImage("dir/..", frame));
}

TEST(SnapshotRunnerTest, RunReturnsNonZeroWhenImageCannotBeWritten) {
  SnapshotOptions options{"/tmp/kinexon_snap_runner.unsupported_ext", 1, 0.0f};
  std::atomic<bool> running{true};

  int result = SnapshotRunner::Run(
      options, running, []() { return 1; }, []() { return cv::Mat::zeros(50, 50, CV_8UC3); },
      []() { return 1; });

  EXPECT_EQ(result, 1);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
