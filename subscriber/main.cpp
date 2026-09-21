// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Entry point for the ZeroMQ telemetry subscriber application.

#include <exception>
#include <iostream>
#include <string>

#include "subscriber_engine.h"

namespace {

void PrintUsage(const char* prog) {
  std::cout
      << "Kinexon Simple LPS Telemetry Subscriber\n"
      << "Usage: " << prog << " [OPTIONS]\n\n"
      << "Options:\n"
      << "  -e, --endpoint <url>   ZeroMQ subscriber endpoint (default: tcp://localhost:5556)\n"
      << "  -h, --help             Display this help message and exit\n\n"
      << "Examples:\n"
      << "  " << prog << "\n"
      << "  " << prog << " -e tcp://127.0.0.1:5556\n";
}

}  // namespace

int main(int argc, char* argv[]) {
  std::string endpoint = "tcp://localhost:5556";

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      PrintUsage(argv[0]);
      return 0;
    } else if (arg == "-e" || arg == "--endpoint") {
      if (i + 1 >= argc) {
        std::cerr << "Error: " << arg << " requires an endpoint URL.\n\n";
        PrintUsage(argv[0]);
        return 1;
      }
      endpoint = argv[++i];
    } else if (!arg.starts_with('-')) {
      // Positional endpoint argument for backwards compatibility
      endpoint = arg;
    } else {
      std::cerr << "Unknown option: " << arg << "\n";
      PrintUsage(argv[0]);
      return 1;
    }
  }

  try {
    return kinexon::SubscriberEngine(endpoint).Run();
  } catch (const std::exception& e) {
    // e.g. zmq::error_t for a malformed or unsupported endpoint.
    std::cerr << "Error: cannot subscribe to " << endpoint << ": " << e.what() << "\n";
    return 1;
  }
}
