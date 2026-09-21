// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for InputController.

#include "input_controller.h"

#include <gtest/gtest.h>

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(InputControllerTest, NegativeKeyCodeReturnsNone) {
  EXPECT_EQ(InputController::Translate(-1), ViewerAction::kNone);
  EXPECT_EQ(InputController::Translate(-100), ViewerAction::kNone);
}

TEST(InputControllerTest, QuitActions) {
  EXPECT_EQ(InputController::Translate(27), ViewerAction::kQuit);
  EXPECT_EQ(InputController::Translate('q'), ViewerAction::kQuit);
  EXPECT_EQ(InputController::Translate('Q'), ViewerAction::kQuit);
}

TEST(InputControllerTest, ToggleActions) {
  EXPECT_EQ(InputController::Translate(' '), ViewerAction::kTogglePause);
  EXPECT_EQ(InputController::Translate('t'), ViewerAction::kToggleTrails);
  EXPECT_EQ(InputController::Translate('T'), ViewerAction::kToggleTrails);
  EXPECT_EQ(InputController::Translate('c'), ViewerAction::kToggleChevrons);
  EXPECT_EQ(InputController::Translate('C'), ViewerAction::kToggleChevrons);
}

TEST(InputControllerTest, PitchSwitchActions) {
  EXPECT_EQ(InputController::Translate('1'), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate('2'), ViewerAction::kSwitchPitchFifa);
  EXPECT_EQ(InputController::Translate('3'), ViewerAction::kSwitchPitchNba);
}

TEST(InputControllerTest, SnapshotAction) {
  EXPECT_EQ(InputController::Translate('s'), ViewerAction::kSaveSnapshot);
  EXPECT_EQ(InputController::Translate('S'), ViewerAction::kSaveSnapshot);
}

TEST(InputControllerTest, UnmappedKeysReturnNone) {
  EXPECT_EQ(InputController::Translate('x'), ViewerAction::kNone);
  EXPECT_EQ(InputController::Translate('9'), ViewerAction::kNone);
  EXPECT_EQ(InputController::Translate('\n'), ViewerAction::kNone);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
