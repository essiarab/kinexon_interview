// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for IPitchRenderer strategies, PitchPainter, PitchRenderer, and stadium presets.

#include "pitch_renderer.h"

#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <vector>

#include "fifa.h"
#include "nba.h"
#include "simple_view_config.h"
#include "stadium_preset.h"
#include "standard_pitch.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(SimpleViewerStadiumTest, FactoryCreatesCorrectStadiums) {
  auto standard = CreatePitchRendererFromFlag("--standard");
  EXPECT_NE(dynamic_cast<StandardPitchRenderer*>(standard.get()), nullptr);
  EXPECT_EQ(standard->CliFlag(), "--standard");
  EXPECT_FLOAT_EQ(standard->DefaultLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(standard->DefaultWidthM(), 100.0f);

  auto fifa = CreatePitchRendererFromFlag("--fifa");
  EXPECT_NE(dynamic_cast<FifaPitchRenderer*>(fifa.get()), nullptr);
  EXPECT_EQ(fifa->CliFlag(), "--fifa");
  EXPECT_FLOAT_EQ(fifa->DefaultLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(fifa->DefaultWidthM(), 68.0f);

  auto nba = CreatePitchRendererFromFlag("--nba");
  EXPECT_NE(dynamic_cast<NbaCourtRenderer*>(nba.get()), nullptr);
  EXPECT_EQ(nba->CliFlag(), "--nba");
  EXPECT_FLOAT_EQ(nba->DefaultLengthM(), 28.65f);
  EXPECT_FLOAT_EQ(nba->DefaultWidthM(), 15.24f);
}

TEST(SimpleViewerStadiumTest, FifaRendererDrawsMarkings) {
  SimpleViewConfig config;
  config.SetFifa();
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  FifaPitchRenderer renderer;
  renderer.DrawPitch(canvas, config);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 10000);
}

TEST(SimpleViewerStadiumTest, NbaRendererDrawsTwoToneCourtAndKeys) {
  SimpleViewConfig config;
  config.SetNba();
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  NbaCourtRenderer renderer;
  renderer.DrawPitch(canvas, config);

  // Crimson red apron background check at corner margin (BGR: 56, 48, 184)
  cv::Vec3b apron_pixel = canvas.at<cv::Vec3b>(10, 10);
  EXPECT_EQ(apron_pixel[0], 56);
  EXPECT_EQ(apron_pixel[1], 48);
  EXPECT_EQ(apron_pixel[2], 184);

  // Royal blue playing court check inside pitch perimeter (e.g. at screen (120, 120))
  cv::Vec3b court_pixel = canvas.at<cv::Vec3b>(120, 120);
  EXPECT_EQ(court_pixel[0], 158);
  EXPECT_EQ(court_pixel[1], 76);
  EXPECT_EQ(court_pixel[2], 24);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 5000);
}

TEST(SimpleViewerStadiumTest, RendererAccessorsAndDefaults) {
  StandardPitchRenderer standard;
  EXPECT_EQ(standard.Name(), "Standard Pitch (100x100m)");
  EXPECT_EQ(standard.CliFlag(), "--standard");
  EXPECT_FLOAT_EQ(standard.DefaultLengthM(), 100.0f);
  EXPECT_FLOAT_EQ(standard.DefaultWidthM(), 100.0f);
  EXPECT_FLOAT_EQ(standard.DefaultScalePxPerM(), 8.0f);
  EXPECT_EQ(standard.BackgroundColor(), Palette::kGrass);

  FifaPitchRenderer fifa;
  EXPECT_EQ(fifa.Name(), "FIFA Regulation Pitch (105x68m)");
  EXPECT_EQ(fifa.CliFlag(), "--fifa");
  EXPECT_FLOAT_EQ(fifa.DefaultLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(fifa.DefaultWidthM(), 68.0f);
  EXPECT_FLOAT_EQ(fifa.DefaultScalePxPerM(), 10.0f);
  EXPECT_EQ(fifa.BackgroundColor(), cv::Scalar(18, 55, 18));

  NbaCourtRenderer nba;
  EXPECT_EQ(nba.Name(), "NBA Basketball Court (28.65x15.24m)");
  EXPECT_EQ(nba.CliFlag(), "--nba");
  EXPECT_FLOAT_EQ(nba.DefaultLengthM(), 28.65f);
  EXPECT_FLOAT_EQ(nba.DefaultWidthM(), 15.24f);
  EXPECT_FLOAT_EQ(nba.DefaultScalePxPerM(), 28.0f);
  EXPECT_EQ(nba.BackgroundColor(), cv::Scalar(56, 48, 184));
}

TEST(SimpleViewerStadiumTest, FactoryHandlesAllEnumAndStringAliases) {
  auto standard_enum = CreatePitchRenderer(StadiumType::kStandard);
  EXPECT_NE(dynamic_cast<StandardPitchRenderer*>(standard_enum.get()), nullptr);

  auto fifa_enum = CreatePitchRenderer(StadiumType::kFifa);
  EXPECT_NE(dynamic_cast<FifaPitchRenderer*>(fifa_enum.get()), nullptr);

  auto nba_enum = CreatePitchRenderer(StadiumType::kNba);
  EXPECT_NE(dynamic_cast<NbaCourtRenderer*>(nba_enum.get()), nullptr);

  auto custom_enum = CreatePitchRenderer(StadiumType::kCustom);
  EXPECT_NE(dynamic_cast<StandardPitchRenderer*>(custom_enum.get()), nullptr);

  const std::vector<std::string> fifa_flags = {"--fifa", "fifa", "--fifa-regulation"};
  for (const auto& flag : fifa_flags) {
    auto r = CreatePitchRendererFromFlag(flag);
    EXPECT_NE(dynamic_cast<FifaPitchRenderer*>(r.get()), nullptr);
  }

  const std::vector<std::string> nba_flags = {"--nba", "nba", "--nba-court", "--basketball"};
  for (const auto& flag : nba_flags) {
    auto r = CreatePitchRendererFromFlag(flag);
    EXPECT_NE(dynamic_cast<NbaCourtRenderer*>(r.get()), nullptr);
  }

  const std::vector<std::string> standard_flags = {"--standard", "standard", "--unknown-custom"};
  for (const auto& flag : standard_flags) {
    auto r = CreatePitchRendererFromFlag(flag);
    EXPECT_NE(dynamic_cast<StandardPitchRenderer*>(r.get()), nullptr);
  }
}

TEST(PitchRendererTest, StandardPitchRendersGrassAndWhiteMarkings) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  StandardPitchRenderer().DrawPitch(canvas, config);

  // Grass turf color inside the pitch perimeter
  const cv::Vec3b turf_pixel = canvas.at<cv::Vec3b>(100, 100);
  EXPECT_EQ(turf_pixel[0], static_cast<uchar>(Palette::kGrass[0]));
  EXPECT_EQ(turf_pixel[1], static_cast<uchar>(Palette::kGrass[1]));
  EXPECT_EQ(turf_pixel[2], static_cast<uchar>(Palette::kGrass[2]));

  // Center spot drawn with white lines
  const cv::Point2i center = config.ToScreen(50.0f, 50.0f);
  const cv::Vec3b center_pixel = canvas.at<cv::Vec3b>(center.y, center.x);
  EXPECT_EQ(center_pixel[0], static_cast<uchar>(Palette::kWhiteLines[0]));
  EXPECT_EQ(center_pixel[1], static_cast<uchar>(Palette::kWhiteLines[1]));
  EXPECT_EQ(center_pixel[2], static_cast<uchar>(Palette::kWhiteLines[2]));
}

TEST(PitchRendererTest, DirectDrawPitchWithStrategy) {
  SimpleViewConfig config;
  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  FifaPitchRenderer fifa_renderer;
  PitchRenderer::DrawPitch(canvas, config, fifa_renderer);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 500);
}

TEST(PitchRendererTest, PitchPainterDrawDashedArcAndApplyStadium) {
  SimpleViewConfig config;
  FifaPitchRenderer fifa;
  config.ApplyStadium(fifa);
  EXPECT_FLOAT_EQ(config.FieldLengthM(), 105.0f);
  EXPECT_FLOAT_EQ(config.FieldWidthM(), 68.0f);
  EXPECT_EQ(config.StadiumFlag(), "--fifa");

  cv::Mat canvas = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  PitchPainter painter(canvas, config);
  painter.DrawDashedArcM(50.0f, 34.0f, 9.15f, 0.0, 180.0, 20.0, 10.0);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 0);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
