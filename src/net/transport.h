#pragma once
#include <memory>
#include <string>
#include "wire.h"
// Carries datagrams to another player: through Steam, or straight over the local network.
namespace vor::net {
struct Address {
  uint64_t steam = 0;                             // a Steam account, or else
  uint32_t ip = 0;                                // an IPv4 address
  uint16_t port = 0;
  bool operator==(const Address&) const = default;
};
class Transport {
public:
  virtual ~Transport() = default;
  virtual void send(const Address&, const Bytes&) = 0;
  virtual bool receive(Address& from, Bytes&) = 0;                 // false when nothing is waiting
  virtual void close(const Address&) {}                            // nothing more will be said to them
};
constexpr uint16_t kPort = 27965;
std::unique_ptr<Transport> openUdp(uint16_t port, std::string& error);    // port 0 = any free one
bool parseAddress(const std::string& text, Address&);              // "192.168.1.20", "name:27965"
std::string localAddress();                                        // of this PC in its network, "" if unknown
}
