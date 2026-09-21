// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Translates user keyboard events into viewer control actions.

#ifndef KINEXON_SIMPLE_INPUT_CONTROLLER_H_
#define KINEXON_SIMPLE_INPUT_CONTROLLER_H_

namespace kinexon {
namespace simple_viewer {

/// \brief Dispatched user actions from interactive keyboard input.
enum class ViewerAction {
  kNone,
  kQuit,
  kTogglePause,
  kToggleTrails,
  kToggleChevrons,
  kSwitchPitchStandard,
  kSwitchPitchFifa,
  kSwitchPitchNba,
  kSaveSnapshot
};

/// \brief Pure controller translating raw key codes to viewer actions.
class InputController {
 public:
  /// \brief Decodes an OpenCV key code into a strongly-typed ViewerAction.
  [[nodiscard]] static ViewerAction Translate(int key_code) noexcept {
    if (key_code < 0) {
      return ViewerAction::kNone;
    }
    switch (key_code & 0xFF) {
      case 27:   // ESC
      case 'q':  // Lowercase q
      case 'Q':  // Uppercase Q
        return ViewerAction::kQuit;
      case ' ':  // Spacebar
        return ViewerAction::kTogglePause;
      case 't':
      case 'T':
        return ViewerAction::kToggleTrails;
      case 'c':
      case 'C':
        return ViewerAction::kToggleChevrons;
      case '1':
      case '&':   // AZERTY unshifted '1'
      case 0xB1:  // Numpad 1 (0xFFB1 & 0xFF)
      case 'p':   // Letter shortcut: Pitch / Primary
      case 'P':
      case 'b':  // Letter shortcut: Base / Standard
      case 'B':
        return ViewerAction::kSwitchPitchStandard;
      case '2':
      case 0xE9:  // AZERTY unshifted '2' ('é' = 233)
      case 0xB2:  // Numpad 2 (0xFFB2 & 0xFF)
      case 'f':   // Letter shortcut: FIFA
      case 'F':
        return ViewerAction::kSwitchPitchFifa;
      case '3':
      case '"':   // AZERTY unshifted '3'
      case 0xB3:  // Numpad 3 (0xFFB3 & 0xFF)
      case 'n':   // Letter shortcut: NBA
      case 'N':
        return ViewerAction::kSwitchPitchNba;
      case 's':
      case 'S':
        return ViewerAction::kSaveSnapshot;
      default:
        return ViewerAction::kNone;
    }
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_INPUT_CONTROLLER_H_
