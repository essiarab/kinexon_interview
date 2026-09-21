// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Entry point for the Simple 2D Pitch Visualizer application.

#include <exception>
#include <iostream>

#include "simple_viewer_engine.h"

int main(int argc, char* argv[]) {
  auto config = kinexon::simple_viewer::ParseSimpleViewerCommandLine(argc, argv);
  if (config.HelpRequested()) {
    kinexon::simple_viewer::PrintViewerUsage(argv[0]);
    return 0;
  }
  if (config.Error()) {
    std::cerr << "[SimpleViewer Error] " << config.ErrorMsg() << "\n\n";
    kinexon::simple_viewer::PrintViewerUsage(argv[0]);
    return 1;
  }
  try {
    kinexon::simple_viewer::SimpleViewerEngine viewer(config);
    return viewer.Run();
  } catch (const std::exception& e) {
    // e.g. zmq::error_t for a malformed endpoint, or cv::Exception without a display.
    std::cerr << "[SimpleViewer Error] " << e.what() << "\n";
    return 1;
  }
}
