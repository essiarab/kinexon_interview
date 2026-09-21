// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Desktop presentation window managing OpenCV HighGUI display and geometry synchronization.

#ifndef KINEXON_SIMPLE_VIEWER_WINDOW_H_
#define KINEXON_SIMPLE_VIEWER_WINDOW_H_

#include <opencv2/highgui.hpp>
#include <string>

namespace kinexon {
namespace simple_viewer {

/// \brief Encapsulates OpenCV HighGUI desktop window presentation, frame buffer, and resizing.
class ViewerWindow {
 public:
  struct WindowConfig {
    int width{900};
    int height{900};
    std::string title{"Kinexon Simple LPS Viewer"};
  };

  ViewerWindow() = default;

  ~ViewerWindow() { Close(); }

  /// \brief Opens the desktop highgui window and allocates initial canvas frame buffer.
  void Open(const WindowConfig& cfg) {
    name_ = cfg.title;
    cv::namedWindow(name_, cv::WINDOW_NORMAL);
    frame_ = cv::Mat(cfg.height, cfg.width, CV_8UC3);
    is_open_ = true;
  }

  /// \brief Synchronizes window dimensions, canvas buffer size, and title to match current stadium.
  void Synchronize(const WindowConfig& cfg) {
    if (!is_open_) {
      Open(cfg);
      return;
    }
    EnsureDimensions(cfg, name_, frame_);
  }

  /// \brief Presents the rendered frame buffer to the user.
  void Show(const cv::Mat& frame) {
    if (is_open_) {
      cv::imshow(name_, frame);
    }
  }

  /// \brief Blocks for keyboard input up to timeout_ms, returning the full (untruncated) key code.
  [[nodiscard]] static int WaitKey(int timeout_ms = 16) { return cv::waitKeyEx(timeout_ms); }

  /// \brief Closes the OpenCV desktop window and releases resources.
  void Close() {
    if (is_open_) {
      cv::destroyAllWindows();
      is_open_ = false;
    }
  }

  /// \brief Static helper synchronizing canvas buffer and OpenCV window dimensions.
  ///
  /// The \c cv::Mat frame buffer is always resized. The OS window resize is skipped
  /// gracefully in headless / CI environments where the Qt HighGUI backend has no
  /// display connection — every Qt HighGUI entry point (including getWindowProperty)
  /// throws \c cv::Exception in that case, so we catch and discard it.
  static void EnsureDimensions(const WindowConfig& cfg, const std::string& window_name,
                               cv::Mat& frame) {
    if (frame.rows != cfg.height || frame.cols != cfg.width) {
      frame = cv::Mat(cfg.height, cfg.width, CV_8UC3);
      // Silently skip OS-level window ops when no Qt display is available.
      try {
        cv::resizeWindow(window_name, cfg.width, cfg.height);
        cv::setWindowTitle(window_name, cfg.title);
      } catch (const cv::Exception&) {  // NOLINT(bugprone-empty-catch): intentional, see above
      }
    }
  }

  [[nodiscard]] bool IsOpen() const noexcept { return is_open_; }
  [[nodiscard]] const std::string& Name() const noexcept { return name_; }
  [[nodiscard]] cv::Mat& FrameBuffer() noexcept { return frame_; }

 private:
  std::string name_;
  cv::Mat frame_;
  bool is_open_{false};
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_VIEWER_WINDOW_H_
