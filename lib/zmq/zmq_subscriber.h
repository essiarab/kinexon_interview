// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Reusable ZeroMQ RAII subscriber encapsulation for telemetry stream ingestion.

#ifndef KINEXON_LIB_ZMQ_SUBSCRIBER_H_
#define KINEXON_LIB_ZMQ_SUBSCRIBER_H_

#include <cerrno>
#include <cstddef>
#include <limits>
#include <string>
#include <zmq.hpp>

namespace kinexon {

/// \brief RAII wrapper managing ZeroMQ context and SUB socket lifecycle.
class ZmqSubscriber {
 public:
  /// \brief Max allowable payload size (10 MB) to protect against DoS and integer overflow.
  static constexpr size_t kMaxMessageSizeBytes = static_cast<size_t>(10) * 1024 * 1024;

  explicit ZmqSubscriber(const std::string& endpoint = "tcp://localhost:5556")
      : ctx_(1), sub_(ctx_, zmq::socket_type::sub) {
    sub_.set(zmq::sockopt::linger, 0);
    sub_.connect(endpoint);
    sub_.set(zmq::sockopt::subscribe, "");
  }

  /// \brief Receives and deserializes the next incoming Protobuf message.
  template <typename ProtoMessage>
  bool Recv(ProtoMessage& msg, zmq::recv_flags flags = zmq::recv_flags::none) {
    zmq::message_t raw;
    zmq::recv_result_t res;
    try {
      res = sub_.recv(raw, flags);
    } catch (const zmq::error_t& e) {
      if (e.num() == EINTR) {
        return false;
      }
      throw;
    }
    if (!res.has_value()) {
      return false;
    }
    // Security: Validate payload size to prevent integer overflow when casting to int
    // and protect against memory exhaustion (DoS) from oversized network messages.
    if (raw.size() > kMaxMessageSizeBytes ||
        raw.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
      return false;
    }
    return msg.ParseFromArray(raw.data(), static_cast<int>(raw.size()));
  }

  zmq::socket_t& RawSocket() { return sub_; }

 private:
  zmq::context_t ctx_;
  zmq::socket_t sub_;
};

}  // namespace kinexon

#endif  // KINEXON_LIB_ZMQ_SUBSCRIBER_H_
