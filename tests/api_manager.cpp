#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <cassert>
#include "../client/network/api_manager.h"

using namespace std::chrono_literals;

cadapi::Response wait(const std::shared_ptr<cadapi::Ticket> &ticket) {
  assert(ticket);
  auto deadline = cadapi::Clock::now() + 12s;
  while (!ticket->done && cadapi::Clock::now() < deadline)
    std::this_thread::sleep_for(5ms);
  assert(ticket->done);
  return ticket->result;
}

int main(int argc, char **argv) {
  using namespace cadapi;
  assert(argc == 2);
  const auto base = std::string("http://127.0.0.1:") + argv[1];
  Service fixture{"Fixture", base};
  fixture.interval = 25ms;
  fixture.responseMs = 200;
  fixture.endpoints = {
    {"cache", {L"GET", L"/cache", Auth::none, 30s}},
    {"retry", {L"GET", L"/retry", Auth::none, 0s, true}},
    {"cancel", {L"GET", L"/slow"}},
    {"drop", {L"GET", L"/drop"}},
    {"malformed", {L"GET", L"/malformed"}},
    {"redirect", {L"GET", L"/redirect"}},
    {"bearer", {L"GET", L"/echo", Auth::bearer}},
    {"write", {L"POST", L"/echo", Auth::none, 0s, true}},
    {"writeError", {L"POST", L"/write-error", Auth::none, 0s, true}},
    {"writeCount", {L"GET", L"/write-count"}},
    {"replace", {L"PUT", L"/echo"}},
    {"update", {L"PATCH", L"/echo"}},
    {"remove", {L"DELETE", L"/echo"}},
    {"head", {L"HEAD", L"/echo"}},
    {"badRequest", {L"GET", L"/400"}},
    {"unauthorized", {L"GET", L"/401"}},
    {"forbidden", {L"GET", L"/403"}},
    {"missing", {L"GET", L"/404"}},
    {"conflict", {L"GET", L"/409"}},
  };
  fixture.bearer = "fixture-only";
  Manager manager;
  manager.add("mock", fixture);
  Service production{"Production", mfc};
  production.endpoints.emplace("health", Endpoint{L"GET", L"/health", Auth::none,
                                                   0s, false, productionHealth});
  manager.add("production", production);
  manager.start();
  auto first = wait(manager.submit("mock", "cache"));
  auto second = wait(manager.submit("mock", "cache"));
  assert(first.valid && first.body == second.body && first.body["count"] == 1);
  Request request;
  request.query["street"] = "A & B";
  request.headers["X-Test"] = "fixture";
  request.body = {{"value", 12}};
  for (const auto &[endpoint, method] : std::map<std::string, std::string>{
           {"write", "POST"}, {"replace", "PUT"}, {"update", "PATCH"}, {"remove", "DELETE"}}) {
    auto response = wait(manager.submit("mock", endpoint, request));
    assert(response.valid && response.body["method"] == method &&
           response.body["json"] == request.body && response.body["fixture"] == "fixture" &&
           response.body["query"] == "A & B" && response.body["requestId"].is_string());
  }
  assert(wait(manager.submit("mock", "head")).valid);
  assert(wait(manager.submit("mock", "bearer")).detail == "Bearer unavailable");
  assert(wait(manager.submit("mock", "redirect")).status == 302);
  assert(wait(manager.submit("mock", "malformed")).detail == "Malformed JSON");
  for (const auto &[endpoint, status] : std::map<std::string, DWORD>{
           {"badRequest", 400}, {"unauthorized", 401}, {"forbidden", 403},
           {"missing", 404}, {"conflict", 409}, {"writeError", 503}}) {
    assert(wait(manager.submit("mock", endpoint)).status == status);
  }
  assert(wait(manager.submit("mock", "writeCount")).body["count"] == 1);
  auto retryStart = Clock::now();
  assert(wait(manager.submit("mock", "retry")).body["attempt"] == 2);
  assert(Clock::now() - retryStart >= 1s);
  auto slow = manager.submit("mock", "cancel");
  auto dropped = manager.submit("mock", "drop");
  assert(wait(slow).error == ERROR_WINHTTP_TIMEOUT);
  assert(wait(dropped).error != 0);
  auto cancelled = manager.submit("mock", "cancel");
  manager.cancel(cancelled);
  assert(wait(cancelled).detail == "Cancelled");
  assert(!manager.submit("mock", "unregistered"));
  assert(manager.diagnostics("mock").pending == 0);
  auto health = wait(manager.submit("production", "health"));
  if (!health.valid) {
    std::fprintf(stderr, "Production health HTTP %lu WinHTTP %lu %s\n",
                 health.status, health.error, health.detail.c_str());
    return 1;
  }
  assert(health.status == 200);
  manager.stop();
  std::puts("WinHTTP API checks passed");
}
