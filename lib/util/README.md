# Utility Library (`lib/util`)

A lightweight, header-only C++20 utility library providing RAII lifecycle management and signal-safe process teardown for real-time engines in the Local Positioning System (LPS) platform.

---

## Overview

Long-running simulation and telemetry engines (such as `SimpleEngine`, `SubscriberEngine`, and `SimpleViewerEngine`) require clean, deterministic lifecycle coordination:
- Sockets must be unbound and closed gracefully.
- Background threads must complete their current iteration and join.
- OS process termination signals (`SIGINT` from `Ctrl+C`, `SIGTERM` from Docker / Kubernetes / systemd) must be intercepted safely without crashing, aborting, or corrupting state.
- Pre-existing signal handlers must be restored when an engine finishes execution or exits early due to an exception.

`kinexon::ScopedEngineRun` provides a **template-based RAII guard** that automates this entire lifecycle.

---

## Architecture & Lifecycle Flow

```mermaid
flowchart TD
    subgraph INIT["1. Construction (Scope Enter)"]
        A1["ScopedEngineRun guard(engine)"] --> A2["engine->running_ = true"]
        A2 --> A3["active_instance_ = engine"]
        A3 --> A4["Register SIGINT / SIGTERM Handlers<br/>(Save previous handlers)"]
    end

    subgraph EXEC["2. Normal Execution Loop"]
        B1["while (engine->IsRunning())"] --> B2["Execute Engine Step / Tick"]
        B2 --> B1
    end

    subgraph SIGNAL["3. Signal Interception (SIGINT / SIGTERM)"]
        C1["User presses Ctrl+C (SIGINT)"] --> C2["SignalHandler(sig)"]
        C2 --> C3["engine->Stop()"]
        C3 --> C4["engine->running_ = false"]
        C4 --> B1
    end

    subgraph TEARDOWN["4. Destruction (Scope Exit / Exception)"]
        D1["~ScopedEngineRun()"] --> D2["Restore previous SIGINT / SIGTERM handlers"]
        D2 --> D3["active_instance_ = nullptr"]
        D3 --> D4["engine->running_ = false"]
    end

    INIT --> EXEC
    SIGNAL -.-> EXEC
    EXEC --> TEARDOWN
```

---

## Component Reference: `ScopedEngineRun<Engine>`

Located in [`scoped_engine_run.h`](scoped_engine_run.h).

### Class Definition

```cpp
namespace kinexon {

template <typename Engine>
class ScopedEngineRun {
 public:
  explicit ScopedEngineRun(Engine* engine);
  ~ScopedEngineRun();

  // Copying is deleted; because of that, no move operations are generated either.
  ScopedEngineRun(const ScopedEngineRun&) = delete;
  ScopedEngineRun& operator=(const ScopedEngineRun&) = delete;
};

}  // namespace kinexon
```

### Key Design Principles

| Principle | Implementation Mechanism |
| :--- | :--- |
| **Zero Global State** | Signal dispatch routes to a type-safe `std::atomic<Engine*>` pointer rather than hardcoded global engine instances. |
| **Strict RAII** | Entering scope sets `running_ = true`; exiting scope (normal return or stack unwinding) sets `running_ = false` and restores previous signal handlers. |
| **Exception Safety** | If an engine's execution loop throws an unhandled exception, C++ stack unwinding invokes `~ScopedEngineRun()`, ensuring system signal handlers are not left in a dangling state. |
| **Non-Copyable & Non-Movable** | Copy operations are explicitly deleted (`= delete`), which also suppresses the implicit move operations, enforcing strict 1:1 scope ownership. |
| **One Active Engine per Type** | The signal target is a `static` pointer per `Engine` type, so only one guarded engine of a given type should run at a time; a second guard would redirect signals to itself and clear the pointer when it exits. |

---

## Usage Example

Any engine class providing an atomic `running_` boolean flag and a `Stop()` method can be managed by `ScopedEngineRun`:

```cpp
#include "util/scoped_engine_run.h"

class TelemetryEngine {
 public:
  void Run() {
    // 1. Establish RAII lifecycle guard and signal trap
    kinexon::ScopedEngineRun guard(this);

    // 2. Main processing loop
    while (running_) {
      ProcessTelemetryPacket();
    }
    // 3. Clean teardown occurs automatically on exit
  }

  void Stop() {
    running_ = false;
  }

  bool IsRunning() const {
    return running_.load();
  }

 private:
  std::atomic<bool> running_{false};
  friend class kinexon::ScopedEngineRun<TelemetryEngine>;
};
```

---

## Unit Testing & Verification (`tests/util_test.cpp`)

The utility library is verified by 5 tests in [`tests/util_test.cpp`](tests/util_test.cpp). Besides the four lifecycle tests below, `DummyCustomHandlerInvocation` exercises the placeholder handler that the tests install as a "previous" signal handler.

1. **`SetsRunningFlagOnEnterAndClearsOnExit`**: Asserts that `engine->IsRunning()` transitions from `false` $\to$ `true` inside the guard scope, and reverts to `false` upon exit.
2. **`RestoresPreviousSignalHandlerOnExit`**: Installs a dummy signal handler, creates a `ScopedEngineRun` guard, and confirms that exiting the guard restores the original handler.
3. **`SignalInvocationTriggersEngineStop`**: Simulates OS signal delivery via `std::raise(SIGINT)` and verifies that `engine->Stop()` is triggered, terminating the running state.
4. **`ExceptionSafetyGuaranteesCleanup`**: Verifies that throwing an exception inside a guarded block correctly triggers destructor cleanup, clearing `running_` and restoring signal handlers during stack unwinding.
