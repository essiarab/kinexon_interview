# Utility Library (`lib/util`)

Header-only [`ScopedEngineRun<Engine>`](scoped_engine_run.h): an RAII guard that runs an engine loop and stops it cleanly on `SIGINT` (`Ctrl+C`) or `SIGTERM` (Docker, systemd). The generator, subscriber, and viewer engines all use it.

## Behavior

- **Construction** sets the engine's `running_` flag, records the engine as the signal target, and installs `SIGINT`/`SIGTERM` handlers, saving the previous ones.
- **A signal** calls `engine->Stop()`, so the loop ends after its current iteration.
- **Destruction**, on normal return or while an exception unwinds, restores the previous handlers, clears the signal target, and clears `running_`.
- The guard cannot be copied or moved.
- The signal target is one `static` pointer per `Engine` type, so only one guarded engine of a given type should run at a time.

## Usage

The engine needs an atomic `running_` flag (reachable by the guard) and a `Stop()` method:

```cpp
#include "util/scoped_engine_run.h"

class TelemetryEngine {
 public:
  void Run() {
    kinexon::ScopedEngineRun guard(this);
    while (running_) {
      ProcessTelemetryPacket();
    }
  }
  void Stop() { running_ = false; }

 private:
  std::atomic<bool> running_{false};
  friend class kinexon::ScopedEngineRun<TelemetryEngine>;
};
```

## Tests

[`tests/util_test.cpp`](tests/util_test.cpp) checks that the flag is set and cleared, that the previous handlers are restored, that `raise(SIGINT)` stops the engine, and that cleanup also runs when an exception is thrown.
