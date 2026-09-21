// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Dedicated unit tests for the utility library (lib/util).

#include <atomic>
#include <csignal>
#include <gtest/gtest.h>
#include <stdexcept>

#include "util/scoped_engine_run.h"

namespace kinexon {
namespace {

class MockEngine {
 public:
  void Stop() {
    running_ = false;
    stopped_ = true;
  }
  bool IsRunning() const { return running_.load(); }
  bool WasStopped() const { return stopped_; }

 private:
  std::atomic<bool> running_{false};
  bool stopped_{false};
  friend class ScopedEngineRun<MockEngine>;
};

void DummyCustomHandler(int) {}

TEST(ScopedEngineRunTest, DummyCustomHandlerInvocation) {
  EXPECT_NO_THROW(DummyCustomHandler(0));
}

// ============================================================================
// ScopedEngineRun RAII Lifecycle & Signal Tests
// ============================================================================

TEST(ScopedEngineRunTest, SetsRunningFlagOnEnterAndClearsOnExit) {
  MockEngine engine;
  EXPECT_FALSE(engine.IsRunning());

  {
    ScopedEngineRun guard(&engine);
    EXPECT_TRUE(engine.IsRunning());
  }

  EXPECT_FALSE(engine.IsRunning());
}

TEST(ScopedEngineRunTest, RestoresPreviousSignalHandlerOnExit) {
  MockEngine engine;

  // Install custom handler before ScopedEngineRun
  auto prev_orig = std::signal(SIGINT, DummyCustomHandler);

  {
    ScopedEngineRun guard(&engine);
    EXPECT_TRUE(engine.IsRunning());
  }

  // After guard exit, SIGINT handler should be restored to DummyCustomHandler
  auto restored = std::signal(SIGINT, prev_orig);
  EXPECT_EQ(restored, DummyCustomHandler);
}

TEST(ScopedEngineRunTest, SignalInvocationTriggersEngineStop) {
  MockEngine engine;

  {
    ScopedEngineRun guard(&engine);
    EXPECT_TRUE(engine.IsRunning());
    EXPECT_FALSE(engine.WasStopped());

    // Simulate SIGINT delivery
    std::raise(SIGINT);

    EXPECT_TRUE(engine.WasStopped());
    EXPECT_FALSE(engine.IsRunning());
  }

  EXPECT_FALSE(engine.IsRunning());
}

TEST(ScopedEngineRunTest, ExceptionSafetyGuaranteesCleanup) {
  MockEngine engine;

  auto prev_orig = std::signal(SIGINT, DummyCustomHandler);

  try {
    ScopedEngineRun guard(&engine);
    EXPECT_TRUE(engine.IsRunning());
    throw std::runtime_error("Simulated unexpected exception");
  } catch (const std::runtime_error& e) {
    EXPECT_STREQ(e.what(), "Simulated unexpected exception");
  }

  // running_ must be restored to false despite exception unwinding
  EXPECT_FALSE(engine.IsRunning());

  // Signal must be restored
  auto restored = std::signal(SIGINT, prev_orig);
  EXPECT_EQ(restored, DummyCustomHandler);
}

}  // namespace
}  // namespace kinexon
