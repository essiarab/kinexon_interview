// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for stadium preset enums and CreatePitchRendererFromFlag factory function.

#include "stadium_preset.h"

#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "fifa.h"
#include "nba.h"
#include "standard_pitch.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(StadiumPresetTest, StadiumTypeEnumValues) {
  EXPECT_EQ(static_cast<std::uint8_t>(StadiumType::kStandard), 0);
  EXPECT_EQ(static_cast<std::uint8_t>(StadiumType::kFifa), 1);
  EXPECT_EQ(static_cast<std::uint8_t>(StadiumType::kNba), 2);
  EXPECT_EQ(static_cast<std::uint8_t>(StadiumType::kCustom), 3);
}

TEST(StadiumPresetTest, CreatePitchRendererFromFlagFifaFlags) {
  const std::vector<std::string> fifa_flags = {
      std::string(kFifaPreset.flag),
      "fifa",
      "--fifa-regulation",
  };

  for (const auto& flag : fifa_flags) {
    auto renderer = CreatePitchRendererFromFlag(flag);
    ASSERT_NE(renderer, nullptr);
    EXPECT_NE(dynamic_cast<FifaPitchRenderer*>(renderer.get()), nullptr);
    EXPECT_EQ(renderer->Preset().flag, kFifaPreset.flag);
    EXPECT_EQ(renderer->Preset().name, kFifaPreset.name);
    EXPECT_FLOAT_EQ(renderer->Preset().length_m, kFifaPreset.length_m);
    EXPECT_FLOAT_EQ(renderer->Preset().width_m, kFifaPreset.width_m);
    EXPECT_FLOAT_EQ(renderer->Preset().scale_px_per_m, kFifaPreset.scale_px_per_m);
  }
}

TEST(StadiumPresetTest, CreatePitchRendererFromFlagNbaFlags) {
  const std::vector<std::string> nba_flags = {
      std::string(kNbaPreset.flag),
      "nba",
      "--nba-court",
      "--basketball",
  };

  for (const auto& flag : nba_flags) {
    auto renderer = CreatePitchRendererFromFlag(flag);
    ASSERT_NE(renderer, nullptr);
    EXPECT_NE(dynamic_cast<NbaCourtRenderer*>(renderer.get()), nullptr);
    EXPECT_EQ(renderer->Preset().flag, kNbaPreset.flag);
    EXPECT_EQ(renderer->Preset().name, kNbaPreset.name);
    EXPECT_FLOAT_EQ(renderer->Preset().length_m, kNbaPreset.length_m);
    EXPECT_FLOAT_EQ(renderer->Preset().width_m, kNbaPreset.width_m);
    EXPECT_FLOAT_EQ(renderer->Preset().scale_px_per_m, kNbaPreset.scale_px_per_m);
  }
}

TEST(StadiumPresetTest, CreatePitchRendererFromFlagStandardAndFallbackFlags) {
  const std::vector<std::string> standard_or_unknown_flags = {
      std::string(kStandardPreset.flag),
      "standard",
      "--standard",
      "",
      "--unknown",
      "--custom",
      "random_string",
  };

  for (const auto& flag : standard_or_unknown_flags) {
    auto renderer = CreatePitchRendererFromFlag(flag);
    ASSERT_NE(renderer, nullptr);
    EXPECT_NE(dynamic_cast<StandardPitchRenderer*>(renderer.get()), nullptr);
    EXPECT_EQ(renderer->Preset().flag, kStandardPreset.flag);
    EXPECT_EQ(renderer->Preset().name, kStandardPreset.name);
    EXPECT_FLOAT_EQ(renderer->Preset().length_m, kStandardPreset.length_m);
    EXPECT_FLOAT_EQ(renderer->Preset().width_m, kStandardPreset.width_m);
    EXPECT_FLOAT_EQ(renderer->Preset().scale_px_per_m, kStandardPreset.scale_px_per_m);
  }
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
