// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Stadium preset factory instantiating IPitchRenderer implementations.

#ifndef KINEXON_SIMPLE_STADIUM_PRESET_H_
#define KINEXON_SIMPLE_STADIUM_PRESET_H_

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "fifa.h"
#include "nba.h"
#include "pitch_renderer.h"
#include "standard_pitch.h"

namespace kinexon {
namespace simple_viewer {

enum class StadiumType : std::uint8_t {
  kStandard,
  kFifa,
  kNba,
  kCustom,
};

/// \brief Factory function creating the appropriate IPitchRenderer for a StadiumType enum.
inline std::unique_ptr<IPitchRenderer> CreatePitchRenderer(StadiumType type) {
  switch (type) {
    case StadiumType::kFifa:
      return std::make_unique<FifaPitchRenderer>();
    case StadiumType::kNba:
      return std::make_unique<NbaCourtRenderer>();
    case StadiumType::kStandard:
    case StadiumType::kCustom:
    default:
      return std::make_unique<StandardPitchRenderer>();
  }
}

/// \brief Factory function resolving a CLI argument or stadium name to an IPitchRenderer.
inline std::unique_ptr<IPitchRenderer> CreatePitchRendererFromFlag(const std::string& flag) {
  if (flag == "--fifa" || flag == "fifa" || flag == "--fifa-regulation") {
    return std::make_unique<FifaPitchRenderer>();
  }
  if (flag == "--nba" || flag == "nba" || flag == "--nba-court" || flag == "--basketball") {
    return std::make_unique<NbaCourtRenderer>();
  }
  return std::make_unique<StandardPitchRenderer>();
}

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_STADIUM_PRESET_H_
