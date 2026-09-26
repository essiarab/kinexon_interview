// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Translates user keyboard events into viewer control actions.

#ifndef KINEXON_SIMPLE_INPUT_CONTROLLER_H_
#define KINEXON_SIMPLE_INPUT_CONTROLLER_H_

#include <cstdint>

namespace kinexon {
namespace simple_viewer {

/// \brief Dispatched user actions from interactive keyboard input.
enum class ViewerAction : std::uint8_t {
  kNone,
  kQuit,
  kTogglePause,
  kToggleTrails,
  kToggleChevrons,
  kSwitchPitchStandard,
  kSwitchPitchFifa,
  kSwitchPitchNba,
  kSaveSnapshot,
  kToggleHelp
};

/// \brief Pure controller translating raw key codes to viewer actions.
class InputController {
 public:
  /// \brief Decodes a full cv::waitKeyEx() key code into a strongly-typed ViewerAction.
  ///
  /// The GTK backend reports X11 keysyms with the modifier state in bits 16+, so those bits are
  /// stripped first. Keysyms above 0xFF (arrows, F-keys, keypad, ...) must not be truncated to
  /// 8 bits: Left/Up/Right/Down (0xFF51-0xFF54) would otherwise alias to 'Q'/'R'/'S'/'T'.
  [[nodiscard]] static ViewerAction Translate(int key_code) noexcept {
    if (key_code < 0) {
      return ViewerAction::kNone;
    }
    const int key = key_code & 0xFFFF;
    if (key > 0xFF) {
      switch (key) {
        case 0xFF1B:  // XK_Escape
          return ViewerAction::kQuit;
        case 0xFFB1:  // XK_KP_1
          return ViewerAction::kSwitchPitchStandard;
        case 0xFFB2:  // XK_KP_2
          return ViewerAction::kSwitchPitchFifa;
        case 0xFFB3:  // XK_KP_3
          return ViewerAction::kSwitchPitchNba;
        default:
          return ViewerAction::kNone;
      }
    }
    switch (key) {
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
      case 0xB1:  // Legacy truncated Numpad 1 (0xFFB1 & 0xFF)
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
      case 'h':
      case 'H':
      case '?':
        return ViewerAction::kToggleHelp;
      default:
        return ViewerAction::kNone;
    }
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_INPUT_CONTROLLER_H_
