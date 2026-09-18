// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Reusable ZeroMQ RAII publisher encapsulation for telemetry broadcasting.

#ifndef KINEXON_LIB_ZMQ_PUBLISHER_H_
#define KINEXON_LIB_ZMQ_PUBLISHER_H_

#include <string>

#include <zmq.hpp>

namespace kinexon {

/// \brief RAII wrapper managing ZeroMQ context and PUB socket lifecycle.
class ZmqPublisher {
 public:
  explicit ZmqPublisher(const std::string& endpoint = "tcp://*:5556")
      : ctx_(1), pub_(ctx_, zmq::socket_type::pub) {
    pub_.set(zmq::sockopt::sndhwm, 1000);
    pub_.set(zmq::sockopt::linger, 0);
    pub_.bind(endpoint);
  }

  /// \brief Directly serializes and transmits a Protobuf message with zero manual buffering.
  template <typename ProtoMessage>
  void Send(const ProtoMessage& msg) {
    zmq::message_t zmsg(msg.ByteSizeLong());
    msg.SerializeToArray(zmsg.data(), static_cast<int>(zmsg.size()));
    pub_.send(zmsg, zmq::send_flags::none);
  }

  zmq::socket_t& RawSocket() { return pub_; }

 private:
  zmq::context_t ctx_;
  zmq::socket_t pub_;
};

}  // namespace kinexon

#endif  // KINEXON_LIB_ZMQ_PUBLISHER_H_
