#include "transport.h"
#include <cstdlib>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
namespace vor::net {
namespace {
#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket kNone = INVALID_SOCKET;
bool start() { static const bool ok = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }(); return ok; }
void shut(Socket s) { closesocket(s); }
bool unblock(Socket s) { u_long on = 1; return ioctlsocket(s, long(FIONBIO), &on) == 0; }
bool goneAway() { return WSAGetLastError() == WSAECONNRESET; }     // an earlier datagram found nobody: go on reading
#else
using Socket = int;
constexpr Socket kNone = -1;
bool start() { return true; }
void shut(Socket s) { ::close(s); }
bool unblock(Socket s) { return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0; }
bool goneAway() { return false; }
#endif
sockaddr_in native(const Address& a) {
  sockaddr_in s{};
  s.sin_family = AF_INET;
  s.sin_addr.s_addr = htonl(a.ip);
  s.sin_port = htons(a.port);
  return s;
}
class Udp : public Transport {
public:
  explicit Udp(Socket s) : socket_(s) {}
  ~Udp() override { shut(socket_); }
  void send(const Address& to, const Bytes& b) override {
    const sockaddr_in s = native(to);
    (void)sendto(socket_, reinterpret_cast<const char*>(b.data()), int(b.size()), 0, reinterpret_cast<const sockaddr*>(&s), sizeof s);
  }
  bool receive(Address& from, Bytes& b) override {
    b.resize(2048);
    sockaddr_in s{};
    for (int tries = 0; tries < 64; ++tries) {
      socklen_t n = sizeof s;
      const auto got = recvfrom(socket_, reinterpret_cast<char*>(b.data()), int(b.size()), 0, reinterpret_cast<sockaddr*>(&s), &n);
      if (got < 0 && goneAway()) continue;
      if (got < 0) return false;
      b.resize(size_t(got));
      from = {0, ntohl(s.sin_addr.s_addr), ntohs(s.sin_port)};
      return true;
    }
    return false;
  }
private:
  Socket socket_;
};
}

std::unique_ptr<Transport> openUdp(uint16_t port, std::string& error) {
  const Socket s = start() ? socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP) : kNone;
  if (s == kNone) { error = "This PC has no network."; return nullptr; }
  Address any;
  any.port = port;
  const sockaddr_in a = native(any);
  if (!unblock(s) || bind(s, reinterpret_cast<const sockaddr*>(&a), sizeof a) != 0) {
    shut(s);
    error = "Port " + std::to_string(port) + " is taken. Is another game being hosted on this PC?";
    return nullptr;
  }
  return std::make_unique<Udp>(s);
}

bool parseAddress(const std::string& text, Address& out) {
  if (!start()) return false;
  std::string host = text;
  long port = kPort;
  if (const size_t colon = text.rfind(':'); colon != std::string::npos) host = text.substr(0, colon), port = std::strtol(text.c_str() + colon + 1, nullptr, 10);
  if (host.empty() || port < 1 || port > 65535) return false;
  addrinfo want{}, *found = nullptr;
  want.ai_family = AF_INET;
  want.ai_socktype = SOCK_DGRAM;
  if (getaddrinfo(host.c_str(), nullptr, &want, &found) != 0 || !found) return false;
  out = {0, ntohl(reinterpret_cast<const sockaddr_in*>(found->ai_addr)->sin_addr.s_addr), uint16_t(port)};
  freeaddrinfo(found);
  return true;
}

std::string localAddress() {
  // The address that would be used to reach the internet. Nothing is sent.
  const Socket s = start() ? socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP) : kNone;
  if (s == kNone) return {};
  const sockaddr_in outside = native({0, 0x08080808, 53});
  sockaddr_in me{};
  socklen_t n = sizeof me;
  std::string text;
  char buffer[INET_ADDRSTRLEN]{};
  if (connect(s, reinterpret_cast<const sockaddr*>(&outside), sizeof outside) == 0 && getsockname(s, reinterpret_cast<sockaddr*>(&me), &n) == 0 && inet_ntop(AF_INET, &me.sin_addr, buffer, sizeof buffer)) text = buffer;
  shut(s);
  return text;
}
}
