// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Entry point for the Simple 2D Pitch Visualizer application.

#include "simple_viewer_engine.h"

int main(int argc, char* argv[]) {
  auto config = kinexon::simple_viewer::ParseSimpleViewerCommandLine(argc, argv);
  if (config.help_requested) {
    kinexon::simple_viewer::PrintViewerUsage(argv[0]);
    return 0;
  }
  if (config.error) {
    std::cerr << "[SimpleViewer Error] " << config.error_msg << "\n\n";
    kinexon::simple_viewer::PrintViewerUsage(argv[0]);
    return 1;
  }
  kinexon::simple_viewer::SimpleViewerEngine viewer(config);
  return viewer.Run();
}
