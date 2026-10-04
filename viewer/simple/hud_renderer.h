// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Heads-Up Display (HUD) banner, glowing LED indicator, hotkey legend, and empty state rendering.

#ifndef KINEXON_SIMPLE_HUD_RENDERER_H_
#define KINEXON_SIMPLE_HUD_RENDERER_H_

#include <algorithm>
#include <cstddef>
#include <format>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <string>

#include "simple_sensor_track.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// HUD & Display Theme Constants
// ============================================================================

namespace HudTheme {
inline const cv::Scalar kBarBackdrop{15, 20, 25};
inline const cv::Scalar kBarBorder{45, 55, 65};
inline const cv::Scalar kLiveGreen{80, 220, 100};
inline const cv::Scalar kLiveGlow{40, 110, 50};
inline const cv::Scalar kPausedAmber{0, 215, 255};
inline const cv::Scalar kPausedGlow{0, 107, 127};
constexpr double kBarAlpha = 0.78;
}  // namespace HudTheme

// ============================================================================
// HUD / Overlay Renderer
// ============================================================================

/// \brief Specialized renderer responsible for heads-up display overlays,
/// status telemetry headers, hotkey footers, translucent backdrops, and empty states.
class HudRenderer {
 public:
  /// \brief Draws a translucent backdrop rectangle with a clean border.
  static void DrawTranslucentBar(cv::Mat& canvas, const cv::Rect& rect,
                                 const cv::Scalar& color = HudTheme::kBarBackdrop,
                                 double alpha = HudTheme::kBarAlpha) {
    cv::Rect clamped = rect & cv::Rect(0, 0, canvas.cols, canvas.rows);
    if (clamped.width <= 0 || clamped.height <= 0) {
      return;
    }
    cv::Mat roi = canvas(clamped);
    cv::Mat overlay(roi.size(), roi.type(), color);
    cv::addWeighted(overlay, alpha, roi, 1.0 - alpha, 0, roi);
    cv::rectangle(canvas, clamped, HudTheme::kBarBorder, 1, cv::LINE_AA);
  }

  /// \brief Renders the top HUD header banner with status pill and stadium metadata.
  static void DrawHudHeader(cv::Mat& canvas, size_t active_sensors, const SimpleViewConfig& config,
                            bool is_paused = false) {
    int bar_x = std::max(10, config.MarginPx() - 10);
    int bar_w = config.CanvasWidthPx() - 2 * bar_x;
    cv::Rect header_box(bar_x, 6, bar_w, 28);
    DrawTranslucentBar(canvas, header_box, HudTheme::kBarBackdrop, HudTheme::kBarAlpha);

    // Glowing status indicator LED
    cv::Scalar led_color = is_paused ? HudTheme::kPausedAmber : HudTheme::kLiveGreen;
    cv::Scalar led_glow = is_paused ? HudTheme::kPausedGlow : HudTheme::kLiveGlow;
    std::string status_label = is_paused ? "PAUSED" : "LIVE";

    cv::circle(canvas, cv::Point(bar_x + 16, 20), 6, led_glow, -1, cv::LINE_AA);
    cv::circle(canvas, cv::Point(bar_x + 16, 20), 3, led_color, -1, cv::LINE_AA);
    cv::putText(canvas, status_label, cv::Point(bar_x + 26, 24), cv::FONT_HERSHEY_SIMPLEX, 0.38,
                led_color, 1, cv::LINE_AA);

    // Stadium & sensor telemetry info
    std::string header = std::format("| Kinexon LPS | {} | Active: {} Sensors",
                                     config.StadiumName(), active_sensors);
    cv::putText(canvas, header, cv::Point(bar_x + 82, 24), cv::FONT_HERSHEY_SIMPLEX, 0.40,
                Palette::kTextPrimary, 1, cv::LINE_AA);
  }

  /// \brief Renders the bottom HUD footer bar with the interactive key controls legend.
  static void DrawHudFooter(cv::Mat& canvas, const SimpleViewConfig& config,
                            bool show_trails = true, bool show_chevrons = true) {
    int bottom_bar_y = config.CanvasHeightPx() - 32;
    int bar_x = std::max(10, config.MarginPx() - 10);
    int bar_w = config.CanvasWidthPx() - 2 * bar_x;
    cv::Rect footer_box(bar_x, bottom_bar_y, bar_w, 24);
    DrawTranslucentBar(canvas, footer_box, HudTheme::kBarBackdrop, HudTheme::kBarAlpha);

    std::string keys_legend = std::format(
        "Hotkeys: [Space] Pause | [C] Chevrons ({}) | [T] Trails ({}) | [1/P] Std [2/F] FIFA [3/N] "
        "NBA | [S] Snap | [Q] Quit",
        show_chevrons ? "ON" : "OFF", show_trails ? "ON" : "OFF");
    cv::putText(canvas, keys_legend, cv::Point(bar_x + 12, bottom_bar_y + 16),
                cv::FONT_HERSHEY_SIMPLEX, 0.35, Palette::kTextSecondary, 1, cv::LINE_AA);
  }

  /// \brief Renders a transient toast notification banner overlay centered below the HUD header.
  static void DrawToastNotification(cv::Mat& canvas, const SimpleViewConfig& config,
                                    const std::string& message) {
    if (message.empty()) {
      return;
    }
    int baseline = 0;
    cv::Size text_size = cv::getTextSize(message, cv::FONT_HERSHEY_SIMPLEX, 0.42, 1, &baseline);
    int box_w = text_size.width + 32;
    int box_h = 28;
    int center_x = config.CanvasWidthPx() / 2;
    int box_y = 38;
    cv::Rect box(center_x - box_w / 2, box_y, box_w, box_h);

    DrawTranslucentBar(canvas, box, HudTheme::kBarBackdrop, 0.85);
    cv::putText(canvas, message, cv::Point(center_x - text_size.width / 2, box_y + 19),
                cv::FONT_HERSHEY_SIMPLEX, 0.42, Palette::kTextPrimary, 1, cv::LINE_AA);
  }

  /// \brief Composite HUD rendering function.
  static void DrawHud(cv::Mat& canvas, size_t active_sensors, const SimpleViewConfig& config,
                      bool is_paused = false, bool show_trails = true, bool show_chevrons = true,
                      const std::string& toast_message = "") {
    DrawHudHeader(canvas, active_sensors, config, is_paused);
    DrawHudFooter(canvas, config, show_trails, show_chevrons);
    if (!toast_message.empty()) {
      DrawToastNotification(canvas, config, toast_message);
    }
  }

  /// \brief Renders empty-state placeholder card when no telemetry packets have been received.
  static void DrawEmptyState(cv::Mat& canvas, const SimpleViewConfig& config) {
    cv::Point center = config.ToScreen(config.FieldLengthM() / 2.0f, config.FieldWidthM() / 2.0f);

    std::string line1 = "Waiting for telemetry feed...";
    std::string line2 = std::format("Listening on {}", config.Endpoint());

    int baseline = 0;
    cv::Size size1 = cv::getTextSize(line1, cv::FONT_HERSHEY_SIMPLEX, 0.48, 1, &baseline);
    cv::Size size2 = cv::getTextSize(line2, cv::FONT_HERSHEY_SIMPLEX, 0.38, 1, &baseline);

    int box_w = std::max(size1.width, size2.width) + 36;
    int box_h = 60;
    cv::Rect box(center.x - box_w / 2, center.y - box_h / 2, box_w, box_h);

    cv::Mat overlay;
    canvas.copyTo(overlay);
    cv::rectangle(overlay, box, cv::Scalar(15, 30, 15), -1);
    cv::rectangle(overlay, box, Palette::kWhiteLines, 1, cv::LINE_AA);
    cv::addWeighted(overlay, 0.75, canvas, 0.25, 0, canvas);

    cv::putText(canvas, line1, cv::Point(center.x - size1.width / 2, center.y - 6),
                cv::FONT_HERSHEY_SIMPLEX, 0.48, Palette::kTextPrimary, 1, cv::LINE_AA);
    cv::putText(canvas, line2, cv::Point(center.x - size2.width / 2, center.y + 16),
                cv::FONT_HERSHEY_SIMPLEX, 0.38, Palette::kTextSecondary, 1, cv::LINE_AA);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_HUD_RENDERER_H_
