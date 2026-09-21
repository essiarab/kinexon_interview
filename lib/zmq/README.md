# ZeroMQ Transport Library (`lib/zmq`)

Header-only RAII wrappers around `cppzmq` that send and receive Protocol Buffers messages over ZeroMQ PUB/SUB. Each wrapper owns its own `zmq::context_t` and socket. Design rationale: [DESIGN_SIMPLE.md §6](../../docs/DESIGN_SIMPLE.md#6-zeromq-transport-protocol--messaging-architecture-libzmq).

## API

| Class | Constructor | Methods |
| :--- | :--- | :--- |
| `ZmqPublisher` ([`zmq_publisher.h`](zmq_publisher.h)) | Binds a PUB socket (default `tcp://*:5556`) | `Send(msg)` serializes straight into a `zmq::message_t` |
| `ZmqSubscriber` ([`zmq_subscriber.h`](zmq_subscriber.h)) | Connects a SUB socket (default `tcp://localhost:5556`) | `Recv(msg, flags)` returns `false` on `EINTR`, when `dontwait` finds no message, or when the payload does not parse |

Both expose `RawSocket()` for extra options, for example `rcvtimeo`.

## Socket Options

| Option | Value | Why |
| :--- | :--- | :--- |
| `sndhwm` (publisher) | `1000` | Bounds memory; a slow subscriber loses old packets instead of growing the queue |
| `linger` (both) | `0` | Releases the port immediately on exit, so a restart can re-bind at once |
| `subscribe` (subscriber) | `""` | Receives every message; no topic filtering |

## Usage

```cpp
kinexon::ZmqPublisher pub("tcp://*:5556");
pub.Send(position);

kinexon::ZmqSubscriber sub("tcp://localhost:5556");
Position received;
while (sub.Recv(received, zmq::recv_flags::dontwait)) { /* ... */ }
```

## Errors

Constructors throw `zmq::error_t` when the socket cannot be bound or connected, for example `EADDRINUSE` or an unsupported endpoint scheme. `Recv` re-throws every error except `EINTR`. The generator, subscriber, and viewer catch these and exit with code `1` and a readable message.

## Tests

[`tests/zmq_test.cpp`](tests/zmq_test.cpp) covers the socket options, a Protobuf round-trip over IPC, in-order streaming, non-blocking receive, rejection of corrupted payloads, immediate re-binding, and error re-throwing.
