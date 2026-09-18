// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Entry point for the simple baseline tracking data generator.

#include <cstdlib>
#include <iostream>
#include <string>

#include "simple_engine.h"

namespace {

void PrintUsage(const char* prog) {
  std::cout << "Kinexon Simple LPS Telemetry Generator\n"
            << "Usage: " << prog << " [OPTIONS]\n\n"
            << "Options:\n"
            << "  -e, --endpoint <url>   ZeroMQ publisher endpoint (default: tcp://*:5556)\n"
            << "  -n, --players <count>  Number of athletes to simulate (default: 10)\n"
            << "  -r, --rate <hz>        Simulation tick rate in Hz (default: 10)\n"
            << "  -h, --help             Display this help message and exit\n\n"
            << "Examples:\n"
            << "  " << prog << " -e tcp://*:5556\n"
            << "  " << prog << " --players 22 --rate 20\n";
}

}  // namespace

int main(int argc, char* argv[]) {
  std::string endpoint = "tcp://*:5556";
  size_t num_players = kinexon::kNumSensors;
  int frequency_hz = kinexon::kFrequencyHz;

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      PrintUsage(argv[0]);
      return 0;
    } else if ((arg == "-e" || arg == "--endpoint") && i + 1 < argc) {
      endpoint = argv[++i];
    } else if ((arg == "-n" || arg == "--players") && i + 1 < argc) {
      num_players = static_cast<size_t>(std::max(1, std::atoi(argv[++i])));
    } else if ((arg == "-r" || arg == "--rate") && i + 1 < argc) {
      frequency_hz = std::max(1, std::atoi(argv[++i]));
    } else if (arg.rfind("-", 0) != 0) {
      // Positional endpoint argument for backwards compatibility
      endpoint = arg;
    } else {
      std::cerr << "Unknown option: " << arg << "\n";
      PrintUsage(argv[0]);
      return 1;
    }
  }

  return kinexon::SimpleEngine(endpoint, num_players, frequency_hz).Run();
}
