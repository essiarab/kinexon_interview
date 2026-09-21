// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// RAII engine lifecycle and POSIX signal management.

#ifndef KINEXON_UTIL_SCOPED_ENGINE_RUN_H_
#define KINEXON_UTIL_SCOPED_ENGINE_RUN_H_

#include <atomic>
#include <csignal>

namespace kinexon {

/// \brief RAII lifecycle guard managing atomic running state and POSIX signal routing.
template <typename Engine>
class ScopedEngineRun {
 public:
  explicit ScopedEngineRun(Engine* engine) : engine_(engine) {
    engine_->running_ = true;
    active_instance_ = engine_;
    prev_sigint_ = std::signal(SIGINT, SignalHandler);
    prev_sigterm_ = std::signal(SIGTERM, SignalHandler);
  }

  ~ScopedEngineRun() {
    std::signal(SIGINT, prev_sigint_);
    std::signal(SIGTERM, prev_sigterm_);
    active_instance_ = nullptr;
    engine_->running_ = false;
  }

  ScopedEngineRun(const ScopedEngineRun&) = delete;
  ScopedEngineRun& operator=(const ScopedEngineRun&) = delete;

 private:
  static void SignalHandler(int /*signal*/) {
    Engine* inst = active_instance_.load();
    if (inst) {
      inst->Stop();
    }
  }

  using SignalHandlerFn = void (*)(int);

  Engine* engine_;
  SignalHandlerFn prev_sigint_{SIG_DFL};
  SignalHandlerFn prev_sigterm_{SIG_DFL};
  static inline std::atomic<Engine*> active_instance_{nullptr};
};

}  // namespace kinexon

#endif  // KINEXON_UTIL_SCOPED_ENGINE_RUN_H_
