#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <cassert>
#include <string>
std::string root = "build/api-tests/";
bool cadTone, debugLog;
void diagnostic(const char *) {}
#include "../client/network/network.h"

int main(int argc, char **argv) {
  assert(argc == 2 || argc == 3);
  WSADATA sockets{};
  assert(!WSAStartup(MAKEWORD(2, 2), &sockets));
  sound = false;
  if (argc == 3) {
    assert(std::string(argv[1]) == "--production");
    root = std::string(argv[2]) + "/";
    configureCadAccess();
    assert(!cadAccess.empty());
    assert(url == cadapi::mfcSocket());
    std::thread worker(network);
    int snapshots = 0;
    int initialRevision = -1;
    const auto deadline = steady_clock::now() + seconds(12);
    while (steady_clock::now() < deadline && snapshots < 2) {
      std::deque<J> messages;
      {
        std::lock_guard lock(gate);
        messages.swap(incoming);
      }
      for (const auto &message : messages) {
        if (message["event"] != "snapshot") continue;
        const auto &payload = message.at("payload");
        assert(payload.contains("calls") && payload.contains("units") && payload.contains("people"));
        const int receivedRevision = message.at("revision");
        if (!snapshots++) {
          initialRevision = receivedRevision;
          sendOp("resync");
        } else {
          assert(receivedRevision >= initialRevision);
        }
      }
      Sleep(10);
    }
    stopCadNetwork();
    worker.join();
    assert(snapshots >= 2 && wsMetrics.last.status == 101);
    WSACleanup();
    printf("Production WinHTTP 101, snapshot and resync, initial revision %d\n", initialRevision);
    return 0;
  }
  nick = "Fixture observer";
  url = std::string("ws://127.0.0.1:") + argv[1] + cadapi::wsPath;
  std::thread worker(network);
  int snapshots = 0;
  int losses = 0;
  const auto deadline = steady_clock::now() + seconds(10);
  while (steady_clock::now() < deadline && losses < 2) {
    {
      std::lock_guard lock(gate);
      while (!incoming.empty()) {
        auto message = std::move(incoming.front());
        incoming.pop_front();
        if (message["event"] == "snapshot") {
          ++snapshots;
          assert(message["revision"] == snapshots);
        }
        if (message["event"] == "lost") ++losses;
      }
    }
    Sleep(10);
  }
  stopCadNetwork();
  worker.join();
  assert(snapshots == 2 && losses == 2);
  assert(wsMetrics.lastId == 2 && wsMetrics.last.status == 101 &&
         wsMetrics.lastValid > 0 && wsMetrics.errors == 1);
  WSACleanup();
  puts("CAD WebSocket reconnect and snapshot checks passed");
}
