// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for HudRenderer headers, footers, status indicators, bars, and empty states.

#include "hud_renderer.h"

#include <gtest/gtest.h>

#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(HudRendererTest, DirectDrawHudAndEmptyState) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  HudRenderer::DrawHudHeader(canvas, 5, config, false);
  HudRenderer::DrawHudHeader(canvas, 0, config, true);
  HudRenderer::DrawHudFooter(canvas, config, true, false);
  HudRenderer::DrawHudFooter(canvas, config, false, true);
  HudRenderer::DrawHud(canvas, 5, config, false, true, true);
  HudRenderer::DrawEmptyState(canvas, config);

  // Clamping and out-of-bounds checks
  HudRenderer::DrawTranslucentBar(canvas, cv::Rect(10, 10, 80, 20));
  HudRenderer::DrawTranslucentBar(canvas, cv::Rect(-50, -50, 20, 20));

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 200);
}

TEST(HudRendererTest, DrawTranslucentBarClampingAndDirectElements) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  // In-bounds translucent bar
  HudRenderer::DrawTranslucentBar(canvas, cv::Rect(50, 50, 100, 30));
  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 0);

  // Out of bounds / zero-sized (hits clamped.width <= 0 early return branch)
  HudRenderer::DrawTranslucentBar(canvas, cv::Rect(-200, -200, 50, 50));
  HudRenderer::DrawTranslucentBar(canvas, cv::Rect(config.CanvasWidthPx() + 100, 10, 50, 50));

  // Direct calls to DrawHudHeader and DrawHudFooter
  HudRenderer::DrawHudHeader(canvas, 5, config, false);
  HudRenderer::DrawHudHeader(canvas, 0, config, true);
  HudRenderer::DrawHudFooter(canvas, config, true, false);
  HudRenderer::DrawHudFooter(canvas, config, false, true);
}

TEST(HudRendererTest, DrawHudRendersHeaderAndFooterAnnotations) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  HudRenderer::DrawHud(canvas, 10, config);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 100);
}

TEST(HudRendererTest, DrawHudOptionsAndRenderOverloads) {
  SimpleViewConfig config;
  cv::Mat canvas = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);

  // DrawHud with paused, trails, chevrons, and snapshot notice combinations
  EXPECT_NO_THROW(HudRenderer::DrawHud(canvas, 10, config, true, true, true, false));
  EXPECT_NO_THROW(HudRenderer::DrawHud(canvas, 10, config, false, false, false, true));
}

TEST(HudRendererTest, DrawHudHeaderWithSnapshotNotice) {
  SimpleViewConfig config;
  cv::Mat canvas_without = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  cv::Mat canvas_with = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);

  HudRenderer::DrawHudHeader(canvas_without, 5, config, false, false);
  HudRenderer::DrawHudHeader(canvas_with, 5, config, false, true);

  cv::Mat diff;
  cv::absdiff(canvas_without, canvas_with, diff);
  cv::Mat gray;
  cv::cvtColor(diff, gray, cv::COLOR_BGR2GRAY);

  EXPECT_GT(cv::countNonZero(gray), 0);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
