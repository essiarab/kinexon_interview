// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Entry point for the simple baseline tracking data generator.

#include <exception>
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

  try {
    return kinexon::SimpleEngine(config).Run();
  } catch (const std::exception& e) {
    // e.g. zmq::error_t when the port is already in use or the endpoint is malformed.
    std::cerr << "Error: cannot publish on " << config.Endpoint() << ": " << e.what() << "\n";
    return 1;
  }
}
