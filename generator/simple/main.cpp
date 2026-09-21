// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Entry point for the simple baseline tracking data generator.

#include <iostream>

#include "simple_engine.h"

int main(int argc, char* argv[]) {
  const auto config = kinexon::SimpleGeneratorConfig::FromCommandLine(argc, argv);
  if (config.HelpRequested()) {
    kinexon::SimpleGeneratorConfig::PrintUsage(argv[0]);
    return 0;
  }
  if (config.Error()) {
    std::cerr << "Error: " << config.ErrorMsg() << "\n\n";
    kinexon::SimpleGeneratorConfig::PrintUsage(argv[0]);
    return 1;
  }

  return kinexon::SimpleEngine(config).Run();
}
