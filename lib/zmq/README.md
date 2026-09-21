# ZeroMQ Transport Library (`lib/zmq`)

A header-only, RAII-governed C++20 transport library encapsulating **ZeroMQ (ØMQ)** for high-throughput, low-latency telemetry distribution in the Local Positioning System (LPS) pipeline.

---

## What is ZeroMQ?

**ZeroMQ (ØMQ / `libzmq`)** is an open-source, high-performance asynchronous messaging library and concurrency framework. Unlike traditional enterprise message brokers (such as RabbitMQ, Apache Kafka, or ActiveMQ), ZeroMQ operates **without a centralized broker daemon**.

```mermaid
flowchart TD
    subgraph TRADITIONAL["Traditional Broker Architecture (High Latency Bottleneck)"]
        P["Producer"] -->|"TCP"| B["Broker Daemon (RabbitMQ / Kafka)<br/>Disk Storage & Routing"]
        B -->|"TCP"| C["Consumer"]
    end

    subgraph BROKERLESS["ZeroMQ Brokerless Architecture (Zero Hop, Microsecond Latency)"]
        PUB["Publisher (simple)"] -->|"Direct TCP / IPC (In-Process Queue)"| SUB["Subscribers (subscriber / viewer)"]
    end
```

### Key Technical Concepts of ZeroMQ

| Concept | Explanation |
| :--- | :--- |
| **Brokerless Peer-to-Peer** | Sockets communicate directly with one another over network or local transports without an intermediate server or proxy process. |
| **Message-Oriented Framing** | Unlike raw BSD/TCP sockets that operate on continuous un-delimited byte streams (requiring custom packet headers or length prefixes), ZeroMQ transmits **atomic discrete messages**. A receiver receives the exact message buffer emitted by the sender. |
| **Transport Agnostic** | Endpoints are configured via uniform URI schemes: <br/>• `tcp://<host>:<port>`: Network TCP communication (containers, LAN, WAN).<br/>• `ipc://<path>`: Unix domain sockets for low-overhead inter-process communication.<br/>• `inproc://<name>`: Ultra-fast thread-to-thread memory pipelines sharing process memory. |
| **Asynchronous Background I/O** | Sockets delegate actual network transmission and packet multiplexing to background worker threads managed by a ZeroMQ context (`zmq::context_t`). Calling `send()` pushes the message into an in-memory lock-free queue and returns immediately. |
| **High-Water Mark (HWM) Backpressure** | Protects process memory against slow consumers. When a queue reaches its HWM threshold, ZeroMQ drops the oldest message (in PUB/SUB mode) or blocks (in PUSH/PULL mode) rather than exhausting system RAM. |
| **Publish / Subscribe Pattern (`PUB` / `SUB`)** | 1-to-many fan-out distribution. Publishers broadcast data without tracking subscriber connections. Subscribers register filter prefixes (or empty string `""` for promiscuous ingestion). |

---

## Library Architecture & Components

The `kinexon_zmq` library encapsulates the official modern C++ bindings (`cppzmq` / `<zmq.hpp>`) inside the `kinexon` namespace, providing two RAII abstractions:

```mermaid
flowchart TD
    subgraph PUB["kinexon::ZmqPublisher"]
        P1["Context: zmq::context_t (1 thread)"]
        P2["Socket: zmq::socket_t (PUB)"]
        P3["Options: sndhwm=1000, linger=0"]
        P4["API: Send(const ProtoMessage& msg)"]
        P1 --- P2 --- P3 --- P4
    end

    subgraph BUS["ZeroMQ Transport Layer"]
        ENDPOINT["Endpoint: tcp://*:5556 (or ipc://)"]
    end

    subgraph SUB["kinexon::ZmqSubscriber"]
        S1["Context: zmq::context_t (1 thread)"]
        S2["Socket: zmq::socket_t (SUB)"]
        S3["Options: subscribe='', linger=0"]
        S4["API: Recv(ProtoMessage& msg, flags)"]
        S1 --- S2 --- S3 --- S4
    end

    P2 -->|"Bind & Publish"| ENDPOINT
    ENDPOINT -->|"Connect & Subscribe"| S2
```

---

### 1. `kinexon::ZmqPublisher` ([`zmq_publisher.h`](zmq_publisher.h))

Manages the publisher lifecycle and serializes Protocol Buffers messages directly into ZeroMQ wire frames.

#### Implementation Highlights:
- **RAII Lifecycle**: Automatically initializes a dedicated ZeroMQ context (`ctx_(1)`) and `PUB` socket (`pub_(ctx_, zmq::socket_type::pub)`). Both are safely cleaned up and closed when the publisher goes out of scope.
- **High-Water Mark (`sndhwm = 1000`)**: Caps egress queue capacity at 1000 messages. If subscribers stall or disconnect, the publisher automatically drops stale telemetry packets, prioritizing real-time timeliness over obsolete historic buffering.
- **Zero Linger (`linger = 0`)**: Ensures that when the generator is terminated (via `Ctrl+C` or `SIGTERM`), socket resources and ports are released immediately. This prevents `EADDRINUSE` (Address already in use) errors when restarting the process rapidly.
- **Direct Protobuf Serialization**:
  ```cpp
  template <typename ProtoMessage>
  void Send(const ProtoMessage& msg) {
    zmq::message_t zmsg(msg.ByteSizeLong());
    msg.SerializeToArray(zmsg.data(), static_cast<int>(zmsg.size()));
    pub_.send(zmsg, zmq::send_flags::none);
  }
  ```
  Allocates the exact byte length upfront via `msg.ByteSizeLong()` and serializes directly into the `zmq::message_t` buffer with **zero intermediate heap string copies**.

---

### 2. `kinexon::ZmqSubscriber` ([`zmq_subscriber.h`](zmq_subscriber.h))

Manages the subscriber lifecycle and handles high-frequency telemetry ingestion.

#### Implementation Highlights:
- **Universal Subscription (`subscribe = ""`)**: By default, ZeroMQ subscribers filter out all incoming messages until a subscription topic is configured. `ZmqSubscriber` automatically applies an empty filter `""`, configuring the socket to receive 100% of telemetry packets.
- **Zero Linger (`linger = 0`)**: Immediate teardown upon process exit.
- **Polymorphic Deserialization & Robust Error Handling**:
  ```cpp
  template <typename ProtoMessage>
  bool Recv(ProtoMessage& msg, zmq::recv_flags flags = zmq::recv_flags::none) {
    zmq::message_t raw;
    zmq::recv_result_t res;
    try {
      res = sub_.recv(raw, flags);
    } catch (const zmq::error_t& e) {
      if (e.num() == EINTR) {
        return false;  // Interrupted by signal (e.g. Ctrl+C)
      }
      throw;
    }
    if (!res.has_value()) {
      return false;  // Non-blocking call with no message ready
    }
    return msg.ParseFromArray(raw.data(), static_cast<int>(raw.size()));
  }
  ```
- **Signal Safety (`EINTR`)**: When a POSIX interrupt occurs (e.g. user presses `Ctrl+C`), `sub_.recv(...)` throws `zmq::error_t` with `EINTR`. The wrapper catches this specific error and cleanly returns `false`, allowing outer event loops to terminate gracefully without crashing.
- **Non-Blocking Ingestion**: Passing `zmq::recv_flags::dontwait` enables GUI render loops (such as the pitch visualizer) to drain queues without blocking frame rendering.
- **Corrupted Wire Guard**: Validates wire payloads with `msg.ParseFromArray(...)`, returning `false` if corrupted or truncated bytes are encountered.

---

### 3. Socket Configuration Reference

| Socket Option | Value | Rationale |
| :--- | :--- | :--- |
| `zmq::sockopt::sndhwm` | `1000` | Limits outbound memory buffer to 1000 messages, protecting the generator from unbounded memory growth. |
| `zmq::sockopt::linger` | `0` | Eliminates linger delay on socket close, preventing port lock-up upon fast restarts. |
| `zmq::sockopt::subscribe` | `""` | Subscribes to all telemetry messages without topic prefix filtering. |
| `zmq::sockopt::rcvtimeo` | Optional | Can be configured via `RawSocket().set(zmq::sockopt::rcvtimeo, ms)` to set synchronous receive timeouts. |

---

## Unit & Integration Testing (`tests/zmq_test.cpp`)

The ZeroMQ library is validated by 10 dedicated tests in [`tests/zmq_test.cpp`](tests/zmq_test.cpp):

1. **`SocketBindingAndOptions`**: Asserts that `sndhwm == 1000` and `linger == 0` on the publisher.
2. **`SendTransmitsWithoutThrowing`**: Validates safe Protobuf serialization and transmission.
3. **`SocketConnectionAndOptions`**: Asserts `linger == 0` on the subscriber socket.
4. **`RecvNonBlockingReturnsFalseWhenQueueEmpty`**: Verifies that non-blocking receive (`dontwait`) returns `false` when no messages are queued.
5. **`RecvRejectsCorruptedPayload`**: Sends non-Protobuf raw garbage bytes and confirms `ParseFromArray` rejects them cleanly.
6. **`PublishSubscribeProtobufRoundtrip`**: Publishes a `Position` message over IPC and verifies bit-exact deserialization on the receiving end.
7. **`StreamingMultiplePacketsInOrder`**: Streams 10 consecutive packets and verifies FIFO ordering and numeric fidelity.
8. **`ZeroLingerEnablesImmediateRebinding`**: Verifies that destroying a publisher allows another publisher to immediately re-bind to the same endpoint without port collision.
9. **`RecvOnClosedSocketThrowsZmqError`**: Confirms that errors other than `EINTR` (here: receiving on a closed socket) are re-thrown as `zmq::error_t` rather than swallowed.
10. **`RawSocketReturnsValidReference`**: Verifies that `RawSocket()` returns a valid, open handle to the underlying socket.

---

## Error Handling for Callers

Constructors throw `zmq::error_t` when a socket cannot be bound or connected, for example when the port is already in use (`EADDRINUSE`) or the endpoint scheme is unsupported (`EPROTONOSUPPORT`). The generator, subscriber, and viewer entry points catch these and exit with code `1` and a readable message, so applications embedding the library should do the same.
