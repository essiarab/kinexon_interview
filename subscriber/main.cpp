// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Ultra-minimal entry point for the ZeroMQ telemetry subscriber application.

#include <string>

#include "subscriber_engine.h"

int main(int argc, char* argv[]) {
  const std::string endpoint = (argc > 1) ? argv[1] : "tcp://localhost:5556";
  return kinexon::SubscriberEngine(endpoint).Run();
}
