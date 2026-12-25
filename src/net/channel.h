#pragma once
#include <deque>
#include <map>
#include "wire.h"
// One end of a connection over a link that loses, repeats and reorders datagrams.
//   reliable   arrives once and in order, whatever its size: sent in pieces, and again until the other side has them
//   quick      arrives at most once, or never: for what the next message repeats anyway
// The channel only fills and reads datagrams. Whoever owns it puts them on the wire.
namespace vor::net {
class Channel {
public:
  static constexpr size_t kDatagram = 1200;       // fits the usual internet packet
  static constexpr size_t kQuick = 1100;          // the longest quick message
  static constexpr size_t kLongest = 1 << 20;     // the longest reliable message that is accepted

  Channel();
  void reliable(const Bytes&);
  void quick(const Bytes&);
  bool receive(const uint8_t* data, size_t size, double now);   // false if it is broken, or not from the channel we have heard until now
  bool next(Bytes& message);
  void flush(double now, std::vector<Bytes>& datagrams);        // what has to go out now

  double lastHeard() const { return heard_; }                   // -1 = never
  float roundTrip() const { return roundTrip_; }                // seconds
  bool idle() const { return waiting_.empty(); }                // everything reliable has arrived
private:
  uint32_t tag_, theirs_ = 0;                     // tell this conversation from an earlier one with the same player
  struct Piece { uint32_t id; Bytes data; bool last; double sent = -1; };
  uint32_t nextId_ = 0, expected_ = 0;
  std::deque<Piece> waiting_;
  std::vector<Bytes> quick_;
  std::map<uint32_t, std::pair<Bytes, bool>> early_;            // came before an older piece did
  Bytes partial_;
  std::deque<Bytes> ready_;
  bool owesAnswer_ = false;
  double sent_ = -1, heard_ = -1;
  uint32_t stamp_ = 0;                            // the other side's clock on its latest datagram
  bool measured_ = false;
  float roundTrip_ = .1f;
};
}
