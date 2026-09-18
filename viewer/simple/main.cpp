// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Ultra-minimal entry point for the Simple 2D Pitch Visualizer application.

#include "simple_viewer_engine.h"

int main(int argc, char* argv[]) {
  auto config = kinexon::simple_viewer::ParseSimpleViewerCommandLine(argc, argv);
  kinexon::simple_viewer::SimpleViewerEngine viewer(config);
  return viewer.Run();
}
