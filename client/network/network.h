#include "../version.h"
#include "api_manager.h"
#include <atomic>
#include <chrono>
#include <deque>
#include <fstream>
#include <json.hpp>
#include <mmsystem.h>
#include <mutex>
#include <memory>
#include <map>
#include <set>
#include <shellapi.h>
#include <thread>
#include <winhttp.h>
using J = nlohmann::json;
using S = std::string;
using namespace std::chrono;
long long now() {
  return duration_cast<milliseconds>(system_clock::now().time_since_epoch())
      .count();
}
S cfg(const char *section, const char *k, const char *def = "") {
  char buf[1024];
  constexpr char missing[] = "\x1f";
  GetPrivateProfileStringA(section,k,missing,buf,sizeof buf,
                           (root+"config.ini").c_str());
  if (strcmp(buf,missing)==0)
    GetPrivateProfileStringA(section,k,def,buf,sizeof buf,
                             (root+"config.defaults.ini").c_str());
  return buf;
}
bool flag(const char *section, const char *k) {
  return _stricmp(cfg(section, k, "true").c_str(), "false") != 0;
}
std::mutex gate;
std::deque<S> sounds;
std::atomic_bool reconnect{true}, closedSound{true}, visibleCAD{false},
    retrying{false};

HWAVEOUT stream = nullptr;
WAVEHDR header{};
void closeTone() {
  cadTone = false;
  if (stream) {
    waveOutReset(stream);
    cadTone = false;
    waveOutUnprepareHeader(stream, &header, sizeof header);
    waveOutClose(stream);
    stream = nullptr;
  }
}

std::deque<J> outgoing, incoming;
std::atomic_bool iriSupported{false}, iriEnabled{true}, iriFallback{false};
std::map<S,J> iriReplies;
std::set<S> iriAwaiting;
J iriDiagnostic=J::object(), iriTestResult=J::object();
inline J takeIriReply(const S &request) {
  std::lock_guard lock(gate);
  auto reply=iriReplies.extract(request);
  if (!reply.empty()) iriAwaiting.erase(request);
  return reply.empty() ? J{} : std::move(reply.mapped());
}
inline void discardIriReply(const S &request) {
  std::lock_guard lock(gate);
  iriReplies.erase(request);
  iriAwaiting.erase(request);
}
enum class Diagnostic { AudioInit, Resource, Playback, Recognition, AudioQueue, Connection, Sync, Internal, Count };
std::atomic_bool telemetrySupported{false}, radioStatusSupported{false};
std::atomic_uint diagnostics[static_cast<int>(Diagnostic::Count)]{};
void recordDiagnostic(Diagnostic event, unsigned count = 1) {
  auto &counter = diagnostics[static_cast<int>(event)];
  unsigned current = counter.load();
  while (!counter.compare_exchange_weak(current, std::min(999u, current + count))) {}
}
J takeDiagnostics() {
  const char *codes[] = {"audio_init", "audio_resource", "audio_play",
                         "recognition_config", "audio_queue", "connection",
                         "sync", "client_internal"};
  J events = J::array();
  for (int i = 0; i < static_cast<int>(Diagnostic::Count); ++i) {
    auto occurrences = diagnostics[i].exchange(0);
    if (occurrences)
      events.push_back({{"code", codes[i]}, {"severity", i == 4 || i == 5 ? "warning" : "error"},
                        {"occurrences", occurrences}});
  }
  return events;
}
std::atomic_bool sound{true}, alerts{true}, connectOn{true}, online{false};
std::atomic_int volume{65};
S nick, url;
std::atomic_int revision{0};
unsigned long long seq = 0;
bool development;
S cadAccess, cadFallbackAccess;
enum class CredentialState { Missing, Invalid, Member, Legacy, Development };
std::atomic<CredentialState> credentialState{CredentialState::Missing};
std::atomic_bool reloadCadAccess{false}, publicObserverSession{false};
const char *credentialLabel(CredentialState state) {
  switch (state) {
  case CredentialState::Member: return "Individual member pass";
  case CredentialState::Legacy: return "Existing access credential";
  case CredentialState::Development: return "Development credential";
  case CredentialState::Invalid: return "Invalid credential file";
  default: return "Public access (no credential)";
  }
}
cadapi::Manager *apiManager;
std::mutex wsMetricsLock, reconnectLock;
std::condition_variable reconnectWake;
std::atomic_bool stoppingNetwork{false};

void connectCad() {
  std::lock_guard lock(reconnectLock);
  reloadCadAccess = true;
  connectOn = true;
  reconnectWake.notify_one();
}
void stopCadNetwork() {
  stoppingNetwork = true;
  connectOn = false;
  reconnectWake.notify_all();
}
cadapi::Diagnostics wsMetrics;
S wsFailureCategory;
S sendOp(S op, J payload = J::object(), int version = -1) {
  std::unique_lock lock(gate,std::defer_lock);
  // WaterFX retries transiently rejected states from its next update.
  const bool waterState=op=="waterfx.sync"&&
    (payload["action"]=="state"||payload["action"]=="pulse");
  if(waterState){
    if(!lock.try_lock())return {};
  }else lock.lock();
  if (!online || outgoing.size() > 32)
    return {};
  const S request = std::to_string(++seq);
  if (op=="iriRadio") iriAwaiting.insert(request);
  outgoing.push_back({{"protocolVersion", 1},
                      {"event", op},
                      {"requestId", request},
                      {"revision", version < 0 ? revision.load() : version},
                      {"payload", payload}});
  return request;
}
bool push(J m) {
  std::lock_guard lock(gate);
  if (m["event"] == "waterfx.state" || m["event"] == "waterfx.remove") {
    const auto &player=m["payload"]["player"];
    for (auto it=incoming.rbegin(); it!=incoming.rend(); ++it) {
      if ((*it)["event"] == "waterfx.snapshot") break;
      if (((*it)["event"] == "waterfx.state" || (*it)["event"] == "waterfx.remove") &&
          (*it)["payload"]["player"] == player) {
        *it=std::move(m);
        return true;
      }
    }
  }
  if (incoming.size() >= 256)
    return false;
  incoming.push_back(std::move(m));
  return true;
}
void tone(S name) {
  if (!sound || (!visibleCAD && !closedSound))
    return;
  auto file = root + "Resources/Sounds/" + name + ".wav";
  // Separate waveOut stream. Scale samples locally without changing mixer
  // settings.

  static std::vector<short> samples;
  if (stream) {
    if (!(header.dwFlags & WHDR_DONE)) {
      if (name != "dispatch")
        return;
      waveOutReset(stream);
    }
    cadTone = false;
    waveOutUnprepareHeader(stream, &header, sizeof header);
    waveOutClose(stream);
    stream = nullptr;
  }
  if (volume <= 0)
    return;
  std::ifstream in(file, std::ios::binary);
  char head[44];
  if (!in.read(head, 44) || memcmp(head, "RIFF", 4) ||
      memcmp(head + 8, "WAVEfmt ", 8) || memcmp(head + 36, "data", 4))
    return;
  WAVEFORMATEX fmt{};
  memcpy(&fmt, head + 20, 16);
  DWORD bytes;
  memcpy(&bytes, head + 40, 4);
  if (fmt.wFormatTag != 1 || fmt.wBitsPerSample != 16 ||
      (fmt.nChannels != 1 && fmt.nChannels != 2) ||
      fmt.nBlockAlign != 2 * fmt.nChannels || !bytes || bytes > 2000000 ||
      bytes % fmt.nBlockAlign)
    return;
  samples.resize(bytes / 2);
  if (!in.read((char *)samples.data(), bytes))
    return;
  int gain = volume;
  for (auto &v : samples)
    v = short(v * gain / 100);
  if (waveOutOpen(&stream, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) !=
      MMSYSERR_NOERROR) {
    stream = nullptr;
    return;
  }
  header = {};
  header.lpData = (LPSTR)samples.data();
  header.dwBufferLength = bytes;
  if (waveOutPrepareHeader(stream, &header, sizeof header) ||
      waveOutWrite(stream, &header, sizeof header)) {
    cadTone = false;
    waveOutUnprepareHeader(stream, &header, sizeof header);
    waveOutClose(stream);
    stream = nullptr;
  } else {
    cadTone = name == "dispatch" || name == "additional_resources";
    if (debugLog)
      diagnostic(("Audio submitted " + name).c_str());
  }
}
using cadapi::Handle;
// Only a literal on-link IPv4 is allowed for unencrypted LAN/VPN testing.
#include "connection_log.h"
// 26/8 alone is not proof of a VPN. Verify the chosen Windows route.
bool testEndpoint(const std::wstring &host) {
  if (host == L"127.0.0.1") {
    netLog("LOCALHOST el servidor debe estar en este mismo equipo");
    return true;
  }
  IN_ADDR peer{};
  if (InetPtonW(AF_INET, host.c_str(), &peer) != 1)
    return netFail("IPv4 no valida",0,"Configuration");
  auto ip = ntohl(peer.s_addr);
  bool vpn = (ip >> 24) == 26;
  bool lan = (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8;
  if (!vpn && !lan)
    return netFail("destino fuera de LAN o VPN",0,"Configuration");
  DWORD route = 0;
  DWORD routeResult = GetBestInterface(peer.s_addr, &route);
  if (routeResult != NO_ERROR)
    return netFail("sin ruta al servidor", routeResult,"Network");
  netLog(vpn ? "Development route: Radmin interface" : "Development route: LAN interface");
  ULONG size = 16384;
  std::vector<BYTE> mem(size);
  for (int attempt = 0; attempt < 3; ++attempt) {
    auto list = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(mem.data());
    ULONG rc =
        GetAdaptersAddresses(AF_INET,
                             GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                                 GAA_FLAG_SKIP_DNS_SERVER,
                             nullptr, list, &size);
    if (rc == ERROR_BUFFER_OVERFLOW) {
      mem.resize(size);
      continue;
    }
    if (rc != NO_ERROR)
      return netFail("GetAdaptersAddresses", rc,"Network");
    for (auto a = list; a; a = a->Next) {
      if (a->OperStatus != IfOperStatusUp || route != a->IfIndex)
        continue;
      if (vpn &&
          (!a->FriendlyName || _wcsicmp(a->FriendlyName, L"Radmin VPN") ||
           !a->Description || !wcsstr(a->Description, L"Radmin VPN")))
        return netFail(
            "la ruta elegida no coincide con el adaptador Radmin VPN");
      for (auto u = a->FirstUnicastAddress; u; u = u->Next) {
        auto bits = u->OnLinkPrefixLength;
        if (!bits || bits > 32 || !u->Address.lpSockaddr ||
            u->Address.lpSockaddr->sa_family != AF_INET)
          continue;
        auto local =
            ntohl(reinterpret_cast<sockaddr_in *>(u->Address.lpSockaddr)
                      ->sin_addr.s_addr);
        char addr[INET_ADDRSTRLEN] = {};
        InetNtopA(
            AF_INET,
            &reinterpret_cast<sockaddr_in *>(u->Address.lpSockaddr)->sin_addr,
            addr, sizeof addr);
        if ((ip >> (32 - bits)) == (local >> (32 - bits)))
          return true;
      }
    }
    break;
  }
  return netFail("sin interfaz activa en la misma subred",0,"Configuration");
}
bool wsFailure(const char *stage, DWORD code = 0, const char *category = "Undetermined", DWORD http = 0) {
  recordDiagnostic(Diagnostic::Connection);
  {
    std::lock_guard lock(wsMetricsLock);
    ++wsMetrics.errors;
    wsMetrics.last.detail = stage;
    wsFailureCategory = transportCategory(code,category);
    wsMetrics.last.error = code;
  }
  return netFail(stage, code,category,http);
}
bool sharedAccessFormat(const S &token) {
  return token.size() == 64 &&
         token.find_first_not_of("0123456789abcdefABCDEF") == S::npos;
}
S installedAccessLine(const std::filesystem::path &path) {
  std::ifstream file(path,std::ios::binary);
  char line[256]{};
  if (!file.getline(line,sizeof line)) {
    const auto present = GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (present)
      cadlog::event(cadlog::Level::Warning,"Configuration","Credential file present but unreadable or too long");
    return {};
  }
  S value(line,static_cast<std::size_t>(file.gcount())-!file.eof());
  if (value.compare(0,3,"\xef\xbb\xbf")==0)
    value.erase(0,3);
  const auto first = value.find_first_not_of(" \t\r");
  if (first == S::npos)
    return {};
  return value.substr(first,value.find_last_not_of(" \t\r")-first+1);
}
S installedSharedAccess() {
  S token = installedAccessLine(std::filesystem::path(root)/"cad-access-token.txt");
  if (!token.empty() && !sharedAccessFormat(token))
    cadlog::event(cadlog::Level::Warning,"Configuration","Installed shared token has invalid format");
  return sharedAccessFormat(token) ? token : S{};
}
bool memberPassFormat(const S &pass) {
  return pass.rfind("mfc1.", 0) == 0 && pass.size() == 139 &&
      pass.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.")
          == S::npos;
}
std::filesystem::path userMemberPassPath() {
  wchar_t local[32768]{};
  const auto count = GetEnvironmentVariableW(L"LOCALAPPDATA", local, std::size(local));
  if (!count || count >= std::size(local))
    return {};
  return std::filesystem::path(local)/"LSFD CAD"/"member-pass.txt";
}
void loadCadCredentials();
bool session(const S &access, bool allowFallback) {
  const auto began = steady_clock::now();
  const auto elapsed = [&] { return duration_cast<milliseconds>(steady_clock::now()-began).count(); };
  netLog("Endpoint "+cadlog::origin(url));
  netLog(access.empty() ? "Credentials absent" : "Credentials present");
  {
    std::lock_guard lock(wsMetricsLock);
    ++wsMetrics.lastId;
    wsMetrics.lastRequest = std::time(nullptr);
    wsMetrics.last.status = 0;
    wsMetrics.last.latencyMs = 0;
    wsMetrics.last.error = 0;
    wsMetrics.last.detail.clear();
    wsFailureCategory.clear();
    wsMetrics.pending = 1;
  }
  bool tls = url.rfind("wss://", 0) == 0;
  if (!tls && url.rfind("ws://", 0) != 0)
    return wsFailure("esquema ServerURL invalido",0,"Configuration");
  S u = (tls ? "https://" : "http://") + url.substr(tls ? 6 : 5);
  std::wstring wide(u.begin(), u.end());
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof parts;
  parts.dwHostNameLength = parts.dwUrlPathLength = DWORD(-1);
  if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts))
    return wsFailure("WinHttpCrackUrl", GetLastError(),"Configuration");
  std::wstring host(parts.lpszHostName, parts.dwHostNameLength),
      path(parts.lpszUrlPath, parts.dwUrlPathLength);
  if (!tls && !testEndpoint(host))
    return false;
  if (!path.empty() && path != L"/")
    netLog("Endpoint uses a non-root route; route text omitted");
  netLog(tls ? "TLS requested with normal Windows certificate validation" : "Development endpoint uses plaintext");
  Handle h{WinHttpOpen(L"LSFD/0.1", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr,
                       nullptr, 0)};
  if (!h)
    return wsFailure("WinHttpOpen", GetLastError());
  if (!WinHttpSetTimeouts(h, 4000, 4000, 4000, 35000))
    return wsFailure("timeouts WS", GetLastError());
  Handle c{WinHttpConnect(h, host.c_str(), parts.nPort, 0)};
  if (!c)
    return wsFailure("WinHttpConnect", GetLastError());
  Handle r{WinHttpOpenRequest(c, L"GET", path.empty() ? L"/" : path.c_str(),
                              nullptr, nullptr, nullptr,
                              tls ? WINHTTP_FLAG_SECURE : 0)};
  DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  if (!r)
    return wsFailure("WinHttpOpenRequest", GetLastError());
  if (!WinHttpSetOption(r, WINHTTP_OPTION_REDIRECT_POLICY, &redirects,
                        sizeof redirects))
    return wsFailure("politica de redireccion", GetLastError());
  DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
  if (!WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled))
    return wsFailure("politica WS", GetLastError());
  if (!WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0))
    return wsFailure("activar WebSocket", GetLastError());
  constexpr DWORD observed = WINHTTP_CALLBACK_STATUS_RESOLVING_NAME |
      WINHTTP_CALLBACK_STATUS_NAME_RESOLVED | WINHTTP_CALLBACK_STATUS_CONNECTING_TO_SERVER |
      WINHTTP_CALLBACK_STATUS_CONNECTED_TO_SERVER | WINHTTP_CALLBACK_STATUS_REQUEST_SENT |
      WINHTTP_CALLBACK_STATUS_SECURE_FAILURE;
  if (WinHttpSetStatusCallback(r,connectionStatus,observed,0) == WINHTTP_INVALID_STATUS_CALLBACK) {
    const auto error = GetLastError();
    cadlog::event(cadlog::Level::Warning,"MFC","WinHTTP phase notification unavailable"+
        cadlog::errorText(error,GetModuleHandleW(L"winhttp.dll")),"WinHTTP "+std::to_string(error));
  }
  if (!access.empty()) {
    const bool legacy = sharedAccessFormat(access);
    const bool member = url == cadapi::mfcSocket() && memberPassFormat(access);
    if (!tls || (!legacy && !member))
      return wsFailure("Credencial CAD invalida para el destino WSS",0,"Authentication");
    const auto header = L"Authorization: Bearer " +
                        std::wstring(access.begin(), access.end());
    if (!WinHttpAddRequestHeaders(r, header.c_str(), DWORD(-1), WINHTTP_ADDREQ_FLAG_ADD))
      return wsFailure("Attach credentials to upgrade", GetLastError(),"Authentication");
  }
  netLog("WebSocket upgrade requested");
  if (!WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0))
    return wsFailure("WinHttpSendRequest", GetLastError());
  if (!WinHttpReceiveResponse(r, nullptr))
    return wsFailure("WinHttpReceiveResponse", GetLastError());
  if (tls) netLog("HTTPS response received with Windows TLS validation enabled");
  DWORD statusCode = 0, bytes = sizeof statusCode;
  if (WinHttpQueryHeaders(r,
                          WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                          nullptr, &statusCode, &bytes, nullptr)) {
    {
      std::lock_guard lock(wsMetricsLock);
      wsMetrics.last.status = statusCode;
      wsMetrics.last.latencyMs = duration_cast<milliseconds>(steady_clock::now() - began).count();
    }
    netLog("HTTP " + std::to_string(statusCode)+" | elapsed "+std::to_string(elapsed())+" ms");
    if (statusCode == 401 && allowFallback && !cadFallbackAccess.empty() &&
        access != cadFallbackAccess) {
      cadlog::event(cadlog::Level::Warning,"MFC","Authentication rejected; configured fallback will be tried","HTTP 401");
      // Release the rejected request before issuing a fresh upgrade.
      WinHttpCloseHandle(r.h);
      r.h = nullptr;
      return session(cadFallbackAccess, false);
    }
    if ((statusCode == 401 || statusCode == 403) && !access.empty() &&
        url == cadapi::mfcSocket()) {
      cadlog::event(cadlog::Level::Warning,"MFC","Existing access rejected; trying public Observer connection");
      WinHttpCloseHandle(r.h);
      r.h = nullptr;
      return session({}, false);
    }
    if (statusCode != 101)
      return wsFailure("WebSocket upgrade rejected",0,
          statusCode == 401 || statusCode == 403 ? "Authentication" :
          statusCode == 429 || statusCode >= 500 ? "Server availability" : "HTTP upgrade",statusCode);
  } else {
    const auto error = GetLastError();
    cadlog::event(cadlog::Level::Warning,"MFC","HTTP status could not be read"+
        cadlog::errorText(error,GetModuleHandleW(L"winhttp.dll")),"WinHTTP "+std::to_string(error));
  }
  Handle socket{WinHttpWebSocketCompleteUpgrade(r, 0)};
  if (!socket)
    return wsFailure("WinHttpWebSocketCompleteUpgrade", GetLastError());
  netLog("WebSocket upgraded | elapsed "+std::to_string(elapsed())+" ms");
  netLog(access.empty() ? "Upgrade accepted without a credential" :
                           "Upgrade accepted with credentials");
  cadlog::logger().state("ONLINE");
  retrying = false;
  online = true;
  {
    std::lock_guard lock(wsMetricsLock);
    wsMetrics.pending = 0;
    wsMetrics.last.error = 0;
    wsMetrics.last.detail.clear();
    wsFailureCategory.clear();
  }
  {
    std::lock_guard lock(gate);
    incoming.clear();
    incoming.push_back({{"event", "connected"}});
  }
  tone("connection");
  S who;
  {
    std::lock_guard lock(gate);
    who = nick;
  }
  if (!who.empty() && (!access.empty() || url != cadapi::mfcSocket()))
    sendOp("hello", {{"name", who}});
  std::thread sender([&]() {
    auto batchAt = GetTickCount64() + 30000;
    while (online && connectOn) {
      J item;
      S effect;
      {
        std::lock_guard lock(gate);
        if (!sound || (!visibleCAD && !closedSound))
          sounds.clear();
        if (!sounds.empty() && (!stream || (header.dwFlags & WHDR_DONE))) {
          effect = std::move(sounds.front());
          sounds.pop_front();
        }
        if (!outgoing.empty()) {
          item = std::move(outgoing.front());
          outgoing.pop_front();
        }
      }
      if (stream && (!sound || (!visibleCAD && !closedSound) ||
                     (header.dwFlags & WHDR_DONE)))
        closeTone();
      if (!effect.empty())
        tone(effect);
      J batch;
      if (item.is_null() && telemetrySupported && GetTickCount64() >= batchAt) {
        batchAt = GetTickCount64() + 30000;
        batch = takeDiagnostics();
        if (!batch.empty()) {
          std::lock_guard lock(gate);
          item = {{"protocolVersion", 1}, {"event", "telemetry"},
                  {"requestId", std::to_string(++seq)}, {"revision", revision.load()},
                  {"payload", {{"version", CAD_VERSION_STRING}, {"events", batch}}}};
        }
      }
      if (item.is_null()) {
        Sleep(25);
        continue;
      }
      S body = item.dump(-1, ' ', false, J::error_handler_t::replace);
      if (DWORD err = WinHttpWebSocketSend(
              socket, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, body.data(),
              body.size())) {
        if (!batch.empty()) {
          int index = 0;
          for (const char *code : {"audio_init", "audio_resource", "audio_play", "recognition_config",
                                    "audio_queue", "connection", "sync", "client_internal"}) {
            for (const auto &event : batch)
              if (event["code"] == code)
                recordDiagnostic(static_cast<Diagnostic>(index), event["occurrences"].get<unsigned>());
            ++index;
          }
        }
        wsFailure("envio WS", err);
        online = false;
        break;
      }
    }
  });
  try {
    S buffer;
    bool sessionLogged = false, snapshotLogged = false;
    while (online && connectOn) {
      char block[16384];
      DWORD size = 0;
      WINHTTP_WEB_SOCKET_BUFFER_TYPE kind;
      DWORD err =
          WinHttpWebSocketReceive(socket, block, sizeof block, &size, &kind);
      if (err) {
        wsFailure("recepcion WS", err);
        break;
      }
      if (kind == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) {
        USHORT code = 0;
        DWORD len = 0;
        char reason[128];
        DWORD closeResult = WinHttpWebSocketQueryCloseStatus(
            socket, &code, reason, sizeof reason, &len);
        if (closeResult)
          wsFailure("estado de cierre WS", closeResult);
        else
          netLog("WebSocket close "+std::to_string(code)+" | "+closeMeaning(code)+
                 (len ? " | peer supplied free text (omitted)" : " | no peer text"));
        break;
      }
      if (buffer.size() + size > 8000000) {
        wsFailure("mensaje demasiado grande",0,"Protocol");
        break;
      }
      if (kind != WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE &&
          kind != WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) {
        wsFailure("trama WS no textual",0,"Protocol");
        break;
      }
      buffer.append(block, size);
      if (kind == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE)
        continue;
      J m = J::parse(buffer, nullptr, false);
      buffer.clear();
      if (!m.is_object() || m.value("protocolVersion", 0) != 1 ||
          !m.contains("event") || !m["event"].is_string() ||
          !m.contains("timestamp") || !m["timestamp"].is_number_integer() ||
          !m.contains("revision") || !m["revision"].is_number_integer() ||
          !m.contains("payload") ||
          !(m["payload"].is_object() || m["payload"].is_array())) {
        wsFailure("protocolo o JSON incompatible",0,"Protocol");
        break;
      }
      if (m["event"] == "session" && m.contains("payload")) {
        auto &data = m["payload"];
        publicObserverSession = data.value("role", S{}) == "Observer";
        radioStatusSupported = data.value("radioStatus", false);
        iriSupported = data.value("iri", false);
        if (!sessionLogged) {
          netLog("MFC session received | protocolVersion=1 accepted");
          if (publicObserverSession) netLog("Public Observer session active");
          sessionLogged = true;
        }
      }
      if (m["event"] == "snapshot" && !snapshotLogged) {
        netLog("Initial CAD snapshot received | elapsed "+std::to_string(elapsed())+" ms");
        snapshotLogged = true;
      }
      if (m["event"] == "error")
        cadlog::event(cadlog::Level::Debug,"MFC","MFC rejected an application request; private payload omitted");
      if (m["event"] == "iriResult" || m["event"] == "iriStatus" || m["event"] == "iriTest") {
        std::lock_guard lock(gate);
        const auto &payload=m["payload"];
        for (auto key : {"health","provider","model","last","processed","errors","queued","live",
                         "queries","dailyUsed","dailyLimit","tokens","cacheHits","fallbacks",
                         "modelFallbacks","latencyMs"})
          if (payload.contains(key)) iriDiagnostic[key]=payload[key];
        if (m["event"] == "iriTest")
          iriTestResult=payload;
        const auto request=m.value("requestId",S{});
        if (m["event"] == "iriResult" && iriAwaiting.count(request))
          iriReplies.insert_or_assign(request,payload);
        continue;
      }
      if (!push(std::move(m))) {
        wsFailure("cola WS llena");
        break;
      }
      std::lock_guard lock(wsMetricsLock);
      wsMetrics.lastValid = std::time(nullptr);
    }
  } catch (...) {
    wsFailure("procesar respuesta",0,"Protocol");
  }
  publicObserverSession = false;
  netLog("WebSocket disconnected");
  radioStatusSupported = false;
  iriSupported = false;
  online = false;
  sender.join();
  {
    std::lock_guard lock(gate);
    incoming.clear();
    incoming.push_back({{"event", "lost"}});
    outgoing.clear();
    iriReplies.clear();
    iriAwaiting.clear();
    iriDiagnostic.clear();
    iriTestResult.clear();
    sounds.clear();
  }
  closeTone();
  return true;
}
void network() {

  unsigned long long tries = 0;
  netLog(S("LSFD CAD " CAD_VERSION_LABEL " INICIO config.ini ") +
         (connectOn ? "autoconexion activa" : "autoconexion desactivada"));
  int delay = 1;
  while (!stoppingNetwork) {
    if (!connectOn) {
      cadlog::logger().state("OFFLINE");
      std::unique_lock lock(reconnectLock);
      reconnectWake.wait_for(lock, 500ms, [] { return connectOn || stoppingNetwork; });
      continue;
    }
    if (reloadCadAccess.exchange(false)) {
      loadCadCredentials();
      delay = 1;
    }
    try {
      cadlog::logger().state("CONNECTING",true);
      netLog("Connection attempt " + std::to_string(++tries));
      if (session(cadAccess, !development))
        delay = 1;
    } catch (...) {
      wsFailure("excepcion de conexion");
      online = false;
    }
    bool authBlocked;
    {
      std::lock_guard lock(wsMetricsLock);
      wsMetrics.pending = 0;
      authBlocked = wsMetrics.last.status == 401 || wsMetrics.last.status == 403 ||
                    wsMetrics.last.detail == "Credencial CAD invalida para el destino WSS";
    }
    if (authBlocked) {
      std::lock_guard lock(reconnectLock);
      if (!reloadCadAccess) connectOn = false;
      retrying = false;
      netLog("Authorization required; automatic reconnect paused");
      continue;
    }
    retrying = reconnect.load();
    if (!reconnect) {
      connectOn = false;
      continue;
    }
    if (connectOn) {
      cadlog::logger().state("RECONNECTING");
      netLog("Reconnection wait " + std::to_string(delay) + " s");
    } else
      cadlog::logger().state("OFFLINE");
    std::unique_lock lock(reconnectLock);
    reconnectWake.wait_for(lock, seconds(delay), [] { return stoppingNetwork || reloadCadAccess; });
    delay = std::min(30, delay * 2);
  }
  cadlog::logger().state("OFFLINE");
}
void loadCadCredentials() {
  cadFallbackAccess.clear();
  const S oldUrl = cfg("Connection", "ServerURL");
  cadAccess = development ? cfg("Development", "AccessToken")
                          : cfg("Connection", "AccessToken");
  if (!development && !sharedAccessFormat(cadAccess)) cadAccess.clear();
  if (!development && !oldUrl.empty() && oldUrl != cadapi::mfcSocket() &&
      oldUrl != cadapi::mfcSocket().substr(0, cadapi::mfcSocket().size() - 1))
    cadAccess.clear();
  auto state = cadAccess.empty() ? CredentialState::Missing :
      development ? CredentialState::Development : CredentialState::Legacy;
  const char *source = cadAccess.empty() ? "none" : "existing configuration";
  if (!development) {
    const auto userPass = userMemberPassPath();
    const auto legacyPass = std::filesystem::path(root)/"member-pass.txt";
    const bool userPassPresent = !userPass.empty() &&
        GetFileAttributesW(userPass.c_str()) != INVALID_FILE_ATTRIBUTES;
    const auto &passPath = userPassPresent ? userPass : legacyPass;
    const bool passPresent = GetFileAttributesW(passPath.c_str()) != INVALID_FILE_ATTRIBUTES;
    S pass = passPresent ? installedAccessLine(passPath) : S{};
    if (userPassPresent) {
      // The member explicitly installed this pass. Surface any rejection of it.
      cadAccess = memberPassFormat(pass) ? std::move(pass) : S{};
      state = cadAccess.empty() ? CredentialState::Invalid : CredentialState::Member;
      source = "LocalAppData member pass";
    } else {
      S packaged = installedSharedAccess();
      if (!packaged.empty()) {
        cadAccess = std::move(packaged);
        state = CredentialState::Legacy;
        source = "existing token file";
      }
      if (memberPassFormat(pass)) {
        cadFallbackAccess = std::move(cadAccess);
        cadAccess = std::move(pass);
        state = CredentialState::Member;
        source = "existing modloader member pass";
      } else if (passPresent && cadAccess.empty()) {
        state = CredentialState::Invalid;
        source = "existing modloader member pass";
      }
    }
  }
  credentialState = state;
  netLog(S("Credential source: ")+source+" | "+credentialLabel(state));
}
void configureCadAccess() {
  development = cfg("Connection", "Profile", "production") == "development";
  netLog(development ? "Configuration profile: development" : "Configuration profile: production");
  url = development ? cfg("Development", "ServerURL",
                           cfg("Connection", "ServerURL", cadapi::devSocket).c_str())
                    : cadapi::mfcSocket();
  loadCadCredentials();
}
void initNet() {
  configureCadAccess();
  iriEnabled=flag("IRI","Enabled");
  // The game owns the module for its process lifetime (DX9 hooks and workers).
  auto manager = std::make_unique<cadapi::Manager>();
  cadapi::Service mfcService{"MFC API", cadapi::mfc};
  mfcService.endpoints.emplace("health", cadapi::Endpoint{L"GET", L"/health",
                                                        cadapi::Auth::none, std::chrono::seconds{0}, true, cadapi::productionHealth});
  manager->add("mfc", std::move(mfcService));
  manager->start();
  reconnect = flag("Connection", "Reconnect");
  closedSound = flag("Notifications", "WhenClosed");
  connectOn = flag("Connection", "AutoConnect");
  sound = flag("Notifications", "SoundEnabled");
  alerts = flag("Notifications", "Enabled");
  volume = std::clamp(
      int(100 * atof(cfg("Notifications", "Volume", "0.65").c_str()) + .5), 0,
      100);
  nick = cfg("Identity", "CharacterName");
  if (nick.empty() && flag("Identity", "AutoDetectSampNickname") &&
      GetModuleHandleA("samp.dll")) {
    int n = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int k = 1; k + 1 < n; k++)
      if (!wcscmp(args[k], L"-n")) {
        char name[128] = {};
        if (WideCharToMultiByte(CP_UTF8, 0, args[k + 1], -1, name, sizeof name,
                                nullptr, nullptr))
          nick = name;
        break;
      }
    if (args)
      LocalFree(args);
  }
  std::thread(network).detach();
  apiManager = manager.release();
}
