// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Ultra-minimal entry point for the simple baseline tracking data generator.

#include "simple_engine.h"

int main(int argc, char* argv[]) {
  const std::string endpoint = (argc > 1) ? argv[1] : "tcp://*:5556";
  return kinexon::SimpleEngine(endpoint).Run();
}
