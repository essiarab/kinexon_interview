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
        return ViewerAction::kSwitchPitchStandard;
      case '2':
        return ViewerAction::kSwitchPitchFifa;
      case '3':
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
