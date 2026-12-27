#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <cstdint>
#include <ctime>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <windows.h>
#include <winhttp.h>
#include <json.hpp>

namespace cadapi {
using Json = nlohmann::json;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
inline constexpr auto mfc = "https://mfc-api-sarp.donath.us";
inline constexpr auto wsPath = "/";
inline std::string mfcSocket() { return "wss:" + std::string(mfc).substr(6) + wsPath; }
inline constexpr auto devSocket = "ws://127.0.0.1:3000/";

struct Handle {
  HINTERNET h;
  ~Handle() { if (h) WinHttpCloseHandle(h); }
  operator HINTERNET() const { return h; }
};

enum class Auth { none, bearer };
struct Endpoint {
  std::wstring method, path;
  Auth auth = Auth::none;
  std::chrono::seconds ttl{0};
  bool retry = false;
  bool (*validate)(const Json &) = nullptr;
};
struct Service {
  std::string name, base;
  std::map<std::string, Endpoint> endpoints;
  std::string bearer;
  int connectMs = 4000, responseMs = 4000;
  unsigned retries = 1;
  std::chrono::milliseconds interval{1000};
};
inline bool productionHealth(const Json &json) {
  return json.is_object() && json.contains("ok") && json["ok"] == true &&
         json.contains("protocolVersion") && json["protocolVersion"] == 1;
}
inline std::string transportError(DWORD code) {
  switch (code) {
    case 0: return {};
    case ERROR_WINHTTP_TIMEOUT: return " (timeout)";
    case ERROR_WINHTTP_NAME_NOT_RESOLVED: return " (DNS)";
    case ERROR_WINHTTP_SECURE_FAILURE: return " (TLS certificate)";
    case ERROR_WINHTTP_CANNOT_CONNECT: return " (connection failed)";
    case ERROR_WINHTTP_CONNECTION_ERROR: return " (connection lost)";
    default: return " (" + std::to_string(code) + ")";
  }
}
struct Response {
  DWORD status = 0, error = 0;
  long long latencyMs = 0;
  Json body;
  std::chrono::seconds retryAfter{0};
  std::string detail;
  bool valid = false;
};
struct Diagnostics {
  unsigned pending = 0, errors = 0;
  std::uint64_t lastId = 0;
  Response last;
  std::time_t lastRequest = 0, lastValid = 0;
};
struct Request {
  std::map<std::string, std::string> query, headers;
  Json body;
};
struct Ticket {
  std::uint64_t id = 0;
  std::atomic_bool cancelled{false}, done{false};
  Response result;
};

inline std::wstring utf8(const std::string &value) {
  if (value.empty()) return {};
  const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                        value.data(), int(value.size()), nullptr, 0);
  if (!length) throw std::invalid_argument("invalid UTF-8");
  std::wstring wide(length, L'\0');
  MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                      int(value.size()), wide.data(), length);
  return wide;
}
inline std::wstring escape(const std::string &value) {
  constexpr wchar_t hex[] = L"0123456789ABCDEF";
  std::wstring result;
  for (unsigned char ch : value) {
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
        (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~')
      result += ch;
    else {
      result += L'%';
      result += hex[ch >> 4];
      result += hex[ch & 15];
    }
  }
  return result;
}
inline std::chrono::seconds retryAfter(HINTERNET request) {
  wchar_t value[128]{};
  DWORD bytes = sizeof value;
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_CUSTOM, L"Retry-After",
                           value, &bytes, nullptr)) return 0s;
  wchar_t *end = nullptr;
  auto seconds = wcstoll(value, &end, 10);
  if (end != value && !*end && seconds >= 0)
    return std::chrono::seconds((std::min)(seconds, 31536000LL));
  SYSTEMTIME utc{};
  FILETIME file{};
  if (!WinHttpTimeToSystemTime(value, &utc) || !SystemTimeToFileTime(&utc, &file))
    return 0s;
  ULARGE_INTEGER ticks{};
  ticks.LowPart = file.dwLowDateTime;
  ticks.HighPart = file.dwHighDateTime;
  constexpr auto unixEpoch = 11644473600LL;
  auto delta = static_cast<long long>(ticks.QuadPart / 10000000) - unixEpoch -
               static_cast<long long>(std::time(nullptr));
  return std::chrono::seconds((std::clamp)(delta, 0LL, 31536000LL));
}

inline Response exchange(const Service &service, const Endpoint &endpoint,
                         const Request &input, const Ticket &ticket) {
  Response result;
  const auto start = Clock::now();
  auto fail = [&](const char *detail, DWORD error = 0) {
    result.detail = detail;
    result.error = error;
    result.latencyMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    return result;
  };
  auto target = utf8(service.base) + endpoint.path;
  bool first = true;
  for (const auto &[name, value] : input.query) {
    target += first ? L"?" : L"&";
    target += escape(name) + L"=" + escape(value);
    first = false;
  }
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof parts;
  parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength =
      parts.dwUserNameLength = parts.dwPasswordLength = DWORD(-1);
  if (!WinHttpCrackUrl(target.c_str(), 0, 0, &parts))
    return fail("Invalid URL", GetLastError());
  const bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
  if ((!secure && parts.nScheme != INTERNET_SCHEME_HTTP) ||
      parts.dwUserNameLength || parts.dwPasswordLength)
    return fail("Invalid URL authority");
  if (endpoint.auth == Auth::bearer && (!secure || service.bearer.empty() ||
      service.bearer.find_first_of("\r\n") != std::string::npos))
    return fail("Bearer unavailable");
  const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
  std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
  if (parts.dwExtraInfoLength)
    path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
  Handle session{WinHttpOpen(L"LSFD CAD", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0)};
  if (!session) return fail("WinHTTP session", GetLastError());
  if (!WinHttpSetTimeouts(session, service.connectMs, service.connectMs,
                          service.responseMs, service.responseMs))
    return fail("Timeout configuration", GetLastError());
  Handle connection{WinHttpConnect(session, host.c_str(), parts.nPort, 0)};
  if (!connection) return fail("WinHTTP connect", GetLastError());
  Handle request{WinHttpOpenRequest(connection, endpoint.method.c_str(), path.c_str(),
                                    nullptr, nullptr, nullptr,
                                    secure ? WINHTTP_FLAG_SECURE : 0)};
  if (!request) return fail("WinHTTP request", GetLastError());
  DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
  if (!WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof redirects) ||
      !WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled))
    return fail("Request policy", GetLastError());
  std::wstring headers = L"Accept: application/json\r\nX-Request-ID: " +
                         std::to_wstring(ticket.id) + L"\r\n";
  if (endpoint.auth == Auth::bearer)
    headers += L"Authorization: Bearer " + utf8(service.bearer) + L"\r\n";
  for (const auto &[name, value] : input.headers) {
    if (name.empty() || name.find_first_not_of(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos ||
        value.find_first_of("\r\n") != std::string::npos)
      return fail("Invalid header");
    auto key = utf8(name);
    for (auto &ch : key) if (ch >= L'A' && ch <= L'Z') ch += L'a' - L'A';
    if (key == L"authorization" || key == L"proxy-authorization" ||
        key == L"cookie" || key == L"host" || key == L"content-length" ||
        key == L"transfer-encoding" || key == L"x-request-id" || key == L"content-type")
      return fail("Reserved header");
    headers += utf8(name) + L": " + utf8(value) + L"\r\n";
  }
  auto body = input.body.is_null() ? std::string{} : input.body.dump();
  if (body.size() > 1024 * 1024) return fail("Request too large");
  if (!body.empty()) headers += L"Content-Type: application/json\r\n";
  if (ticket.cancelled) return fail("Cancelled");
  if (!WinHttpSendRequest(request, headers.c_str(), DWORD(-1), body.data(),
                         DWORD(body.size()), DWORD(body.size()), 0) ||
      !WinHttpReceiveResponse(request, nullptr))
    return fail("Transport error", GetLastError());
  DWORD bytes = sizeof result.status;
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           nullptr, &result.status, &bytes, nullptr))
    return fail("Invalid HTTP status", GetLastError());
  result.retryAfter = retryAfter(request);
  if (result.status < 200 || result.status >= 300)
    return fail("HTTP error");
  std::string data;
  for (;;) {
    if (ticket.cancelled) return fail("Cancelled");
    if (Clock::now() - start > std::chrono::milliseconds(
        static_cast<long long>(service.connectMs) * 2 + service.responseMs))
      return fail("Response deadline", ERROR_WINHTTP_TIMEOUT);
    char buffer[8192];
    DWORD read = 0;
    if (!WinHttpReadData(request, buffer, sizeof buffer, &read))
      return fail("Response read", GetLastError());
    if (!read) break;
    if (data.size() + read > 1024 * 1024) return fail("Response too large");
    data.append(buffer, read);
  }
  if (!data.empty()) {
    result.body = Json::parse(data, nullptr, false);
    if (result.body.is_discarded()) return fail("Malformed JSON");
  }
  result.valid = !data.empty() || endpoint.method == L"HEAD" || result.status == 204;
  if (result.valid && endpoint.validate && !endpoint.validate(result.body)) {
    result.valid = false;
    return fail("Unexpected JSON structure");
  }
  return fail(result.valid ? "" : "Empty JSON response");
}

class Manager {
  struct State {
    Service service;
    Diagnostics diagnostics;
    Clock::time_point next{};
    std::map<std::string, std::pair<Clock::time_point, Response>> cache;
  };
  struct Job {
    State *state;
    std::string endpoint;
    Request request;
    std::shared_ptr<Ticket> ticket;
    unsigned attempts = 0;
  };
  std::mutex mutex;
  std::condition_variable wake;
  std::map<std::string, State> services;
  std::deque<Job> queue;
  std::vector<std::thread> workers;
  std::vector<std::shared_ptr<Ticket>> active;
  std::uint64_t sequence = 0;
  bool stopping = false;

  void finish(Job &job, Response response, bool attempted = true) {
    auto &d = job.state->diagnostics;
    --d.pending;
    if (attempted && !job.ticket->cancelled) {
      d.lastId = job.ticket->id;
      d.lastRequest = std::time(nullptr);
      d.last = response;
      d.last.body = nullptr;
      if (response.valid) d.lastValid = d.lastRequest;
      else ++d.errors;
    }
    if (job.ticket->cancelled) {
      response = {};
      response.detail = "Cancelled";
    }
    job.ticket->result = std::move(response);
    job.ticket->done = true;
  }

  void run() {
    std::unique_lock lock(mutex);
    while (!stopping) {
      auto next = Clock::time_point::max();
      auto it = queue.begin();
      for (; it != queue.end(); ++it) {
        if (it->ticket->cancelled || it->state->next <= Clock::now()) break;
        next = (std::min)(next, it->state->next);
      }
      if (it == queue.end()) {
        if (next == Clock::time_point::max()) wake.wait(lock);
        else wake.wait_until(lock, next);
        continue;
      }
      Job job = std::move(*it);
      queue.erase(it);
      if (job.ticket->cancelled) {
        finish(job, {}, false);
        continue;
      }
      auto &state = *job.state;
      const auto &endpoint = state.service.endpoints.at(job.endpoint);
      const bool read = endpoint.method == L"GET" || endpoint.method == L"HEAD";
      const bool cacheable = read && endpoint.auth == Auth::none &&
          endpoint.ttl.count() > 0 && job.request.query.empty() &&
          job.request.headers.empty() && job.request.body.is_null();
      auto cached = state.cache.find(job.endpoint);
      if (cacheable && cached != state.cache.end() && cached->second.first > Clock::now()) {
        finish(job, cached->second.second, false);
        continue;
      }
      state.next = Clock::now() + state.service.interval;
      active.push_back(job.ticket);
      lock.unlock();
      Response response;
      try {
        response = exchange(state.service, endpoint, job.request, *job.ticket);
      } catch (const std::exception &) {
        response.detail = "Invalid request encoding or JSON";
      }
      lock.lock();
      active.erase(std::find(active.begin(), active.end(), job.ticket));
      if (response.status == 429 || response.status == 503)
        state.next = (std::max)(state.next, Clock::now() + response.retryAfter);
      bool transient = response.status == 429 ||
                       (response.status >= 500 && response.status < 600) ||
                       response.error == ERROR_WINHTTP_TIMEOUT ||
                       response.error == ERROR_WINHTTP_CANNOT_CONNECT ||
                       response.error == ERROR_WINHTTP_CONNECTION_ERROR;
      if (transient && read && endpoint.retry && job.attempts < state.service.retries &&
          response.retryAfter <= 10s && !stopping && !job.ticket->cancelled) {
        ++job.attempts;
        state.next = (std::max)(state.next, Clock::now() + 1s);
        queue.push_back(std::move(job));
        wake.notify_all();
        continue;
      }
      if (cacheable && response.valid && !job.ticket->cancelled)
        state.cache[job.endpoint] = {Clock::now() + endpoint.ttl, response};
      finish(job, std::move(response));
    }
  }

public:
  void add(std::string id, Service service) {
    std::lock_guard lock(mutex);
    services.emplace(std::move(id), State{std::move(service)});
  }
  void start() {
    for (int i = 0; i < 2; ++i) workers.emplace_back([this] { run(); });
  }
  ~Manager() { stop(); }
  void stop() {
    {
      std::lock_guard lock(mutex);
      stopping = true;
      for (auto &ticket : active) ticket->cancelled = true;
      for (auto &job : queue) {
        job.ticket->cancelled = true;
        finish(job, {}, false);
      }
      queue.clear();
    }
    wake.notify_all();
    for (auto &worker : workers) if (worker.joinable()) worker.join();
  }
  std::shared_ptr<Ticket> submit(const std::string &id, const std::string &endpoint,
                                 Request request = {}) {
    std::lock_guard lock(mutex);
    auto it = services.find(id);
    if (stopping || it == services.end() || !it->second.service.endpoints.count(endpoint) ||
        queue.size() + active.size() >= 32) return {};
    auto ticket = std::make_shared<Ticket>();
    ticket->id = ++sequence;
    auto &state = it->second;
    ++state.diagnostics.pending;
    queue.push_back({&state, endpoint, std::move(request), ticket});
    wake.notify_one();
    return ticket;
  }
  void cancel(const std::shared_ptr<Ticket> &ticket) {
    if (ticket) {
      std::lock_guard lock(mutex);
      ticket->cancelled = true;
      wake.notify_all();
    }
  }
  Diagnostics diagnostics(const std::string &id) {
    std::lock_guard lock(mutex);
    return services.at(id).diagnostics;
  }
};
}
