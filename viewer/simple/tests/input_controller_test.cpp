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
  EXPECT_EQ(InputController::Translate('h'), ViewerAction::kToggleHelp);
  EXPECT_EQ(InputController::Translate('H'), ViewerAction::kToggleHelp);
  EXPECT_EQ(InputController::Translate('?'), ViewerAction::kToggleHelp);
}

TEST(InputControllerTest, PitchSwitchActions) {
  // Standard Pitch (ASCII '1', Numpad 1, AZERTY '&', letter shortcuts 'p'/'P', 'b'/'B')
  EXPECT_EQ(InputController::Translate('1'), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate('&'), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate(0xB1), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate(0xFFB1), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate('p'), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate('P'), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate('b'), ViewerAction::kSwitchPitchStandard);
  EXPECT_EQ(InputController::Translate('B'), ViewerAction::kSwitchPitchStandard);

  // FIFA Pitch (ASCII '2', Numpad 2, AZERTY 'é' 0xE9, letter shortcuts 'f'/'F')
  EXPECT_EQ(InputController::Translate('2'), ViewerAction::kSwitchPitchFifa);
  EXPECT_EQ(InputController::Translate(0xE9), ViewerAction::kSwitchPitchFifa);
  EXPECT_EQ(InputController::Translate(0xB2), ViewerAction::kSwitchPitchFifa);
  EXPECT_EQ(InputController::Translate(0xFFB2), ViewerAction::kSwitchPitchFifa);
  EXPECT_EQ(InputController::Translate('f'), ViewerAction::kSwitchPitchFifa);
  EXPECT_EQ(InputController::Translate('F'), ViewerAction::kSwitchPitchFifa);

  // NBA Court (ASCII '3', Numpad 3, AZERTY '"', letter shortcuts 'n'/'N')
  EXPECT_EQ(InputController::Translate('3'), ViewerAction::kSwitchPitchNba);
  EXPECT_EQ(InputController::Translate('"'), ViewerAction::kSwitchPitchNba);
  EXPECT_EQ(InputController::Translate(0xB3), ViewerAction::kSwitchPitchNba);
  EXPECT_EQ(InputController::Translate(0xFFB3), ViewerAction::kSwitchPitchNba);
  EXPECT_EQ(InputController::Translate('n'), ViewerAction::kSwitchPitchNba);
  EXPECT_EQ(InputController::Translate('N'), ViewerAction::kSwitchPitchNba);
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

TEST(InputControllerTest, ExtendedKeysDoNotAliasAsciiShortcuts) {
  // GTK arrow keysyms: low byte equals 'Q', 'R', 'S', 'T'.
  EXPECT_EQ(InputController::Translate(0xFF51), ViewerAction::kNone);  // Left
  EXPECT_EQ(InputController::Translate(0xFF52), ViewerAction::kNone);  // Up
  EXPECT_EQ(InputController::Translate(0xFF53), ViewerAction::kNone);  // Right
  EXPECT_EQ(InputController::Translate(0xFF54), ViewerAction::kNone);  // Down
  // Windows waitKeyEx arrow codes (virtual key << 16).
  EXPECT_EQ(InputController::Translate(0x250000), ViewerAction::kNone);
  EXPECT_EQ(InputController::Translate(0x270000), ViewerAction::kNone);
  // GTK Escape keysym.
  EXPECT_EQ(InputController::Translate(0xFF1B), ViewerAction::kQuit);
}

TEST(InputControllerTest, ModifierStateBitsAreIgnored) {
  // GTK reports modifier state in bits 16+ (e.g. NumLock = Mod2 = 0x10 -> 0x100000).
  EXPECT_EQ(InputController::Translate('q' | 0x100000), ViewerAction::kQuit);
  EXPECT_EQ(InputController::Translate('S' | 0x10000), ViewerAction::kSaveSnapshot);
  EXPECT_EQ(InputController::Translate(0xFFB2 | 0x100000), ViewerAction::kSwitchPitchFifa);
  EXPECT_EQ(InputController::Translate(0xFF51 | 0x100000), ViewerAction::kNone);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
