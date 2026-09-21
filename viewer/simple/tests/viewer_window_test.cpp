// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for ViewerWindow.

#include "viewer_window.h"

#include <gtest/gtest.h>
#include <opencv2/core.hpp>

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(ViewerWindowTest, DefaultStateIsClosed) {
  ViewerWindow window;
  EXPECT_FALSE(window.IsOpen());
  EXPECT_TRUE(window.Name().empty());
  EXPECT_TRUE(window.FrameBuffer().empty());
}

TEST(ViewerWindowTest, OpenShowAndCloseLifecycle) {
  ViewerWindow window;
  ViewerWindow::WindowConfig cfg{500, 400, "TestWindowLifecycle"};

  window.Open(cfg);
  EXPECT_TRUE(window.IsOpen());
  EXPECT_EQ(window.Name(), "TestWindowLifecycle");
  EXPECT_EQ(window.FrameBuffer().cols, 500);
  EXPECT_EQ(window.FrameBuffer().rows, 400);

  cv::Mat dummy = cv::Mat::zeros(400, 500, CV_8UC3);
  window.Show(dummy);

  window.Close();
  EXPECT_FALSE(window.IsOpen());
  // Second close is idempotent
  window.Close();
}

TEST(ViewerWindowTest, SynchronizeOpensIfNotOpen) {
  ViewerWindow window;
  ViewerWindow::WindowConfig cfg{300, 300, "TestSyncOpen"};

  window.Synchronize(cfg);
  EXPECT_TRUE(window.IsOpen());
  EXPECT_EQ(window.Name(), "TestSyncOpen");
  EXPECT_EQ(window.FrameBuffer().cols, 300);
  EXPECT_EQ(window.FrameBuffer().rows, 300);

  // Synchronize with changed dimensions
  ViewerWindow::WindowConfig updated_cfg{600, 400, "TestSyncUpdated"};
  window.Synchronize(updated_cfg);
  EXPECT_EQ(window.FrameBuffer().cols, 600);
  EXPECT_EQ(window.FrameBuffer().rows, 400);

  window.Close();
}

TEST(ViewerWindowTest, EnsureDimensionsStaticHelper) {
  ViewerWindow::WindowConfig cfg{400, 300, "StaticDimensionTest"};
  cv::Mat frame(100, 100, CV_8UC3);

  ViewerWindow::EnsureDimensions(cfg, "StaticDimensionTest", frame);
  EXPECT_EQ(frame.cols, 400);
  EXPECT_EQ(frame.rows, 300);

  // Already matching dimensions does not reallocate
  uchar* data_ptr = frame.data;
  ViewerWindow::EnsureDimensions(cfg, "StaticDimensionTest", frame);
  EXPECT_EQ(frame.data, data_ptr);
}

TEST(ViewerWindowTest, ShowWhenClosedIsNoOp) {
  ViewerWindow window;
  cv::Mat frame = cv::Mat::zeros(10, 10, CV_8UC3);
  // Should not throw or crash
  window.Show(frame);
  EXPECT_FALSE(window.IsOpen());
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
