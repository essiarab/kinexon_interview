// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Entry point for the simple baseline tracking data generator.

#include <iostream>

#include "simple_engine.h"

int main(int argc, char* argv[]) {
  const auto config = kinexon::ParseSimpleGeneratorCommandLine(argc, argv);
  if (config.help_requested) {
    kinexon::PrintSimpleGeneratorUsage(argv[0]);
    return 0;
  }
  if (config.error) {
    std::cerr << "Error: " << config.error_msg << "\n\n";
    kinexon::PrintSimpleGeneratorUsage(argv[0]);
    return 1;
  }

  return kinexon::SimpleEngine(config).Run();
}
