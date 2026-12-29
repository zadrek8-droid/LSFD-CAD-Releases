#pragma once
#include "../diagnostics/log.h"

inline void netLog(const S &event) {
  cadlog::event(cadlog::Level::Info,"MFC",event);
}

inline const char *transportCategory(DWORD code, const char *fallback) {
  switch (code) {
  case ERROR_WINHTTP_NAME_NOT_RESOLVED: return "DNS";
  case ERROR_WINHTTP_CANNOT_CONNECT: return "TCP";
  case ERROR_WINHTTP_SECURE_FAILURE:
  case ERROR_WINHTTP_SECURE_CERT_DATE_INVALID:
  case ERROR_WINHTTP_SECURE_CERT_CN_INVALID:
  case ERROR_WINHTTP_SECURE_INVALID_CA:
  case ERROR_WINHTTP_SECURE_CERT_REV_FAILED:
  case ERROR_WINHTTP_SECURE_CERT_REVOKED:
  case ERROR_WINHTTP_SECURE_CERT_WRONG_USAGE:
  case ERROR_WINHTTP_SECURE_CHANNEL_ERROR:
    return "TLS";
  case ERROR_WINHTTP_TIMEOUT:
  case ERROR_WINHTTP_CONNECTION_ERROR:
    return "Network";
  case ERROR_WINHTTP_INVALID_SERVER_RESPONSE:
  case ERROR_WINHTTP_HEADER_NOT_FOUND:
    return "Protocol";
  case ERROR_WINHTTP_INVALID_URL:
  case ERROR_WINHTTP_UNRECOGNIZED_SCHEME:
    return "Configuration";
  default: return fallback;
  }
}

inline bool netFail(const char *stage,DWORD code = 0,
                    const char *category = "Undetermined",DWORD http = 0) {
  const S status = http ? "HTTP "+std::to_string(http) : code ?
      S(code >= 12000 && code < 12200 ? "WinHTTP " : "Win32 ")+std::to_string(code) : S{};
  cadlog::event(cadlog::Level::Error,"MFC",S(transportCategory(code,category))+
      " | "+stage+(code ? cadlog::errorText(code,GetModuleHandleW(L"winhttp.dll")) : ""),status);
  return false;
}

inline void CALLBACK connectionStatus(HINTERNET,DWORD_PTR,DWORD status,LPVOID detail,DWORD bytes) noexcept {
  const DWORD savedError = GetLastError();
  try {
    switch (status) {
    case WINHTTP_CALLBACK_STATUS_RESOLVING_NAME: netLog("DNS lookup started"); break;
    case WINHTTP_CALLBACK_STATUS_NAME_RESOLVED: netLog("DNS lookup completed"); break;
    case WINHTTP_CALLBACK_STATUS_CONNECTING_TO_SERVER: netLog("TCP connect started"); break;
    case WINHTTP_CALLBACK_STATUS_CONNECTED_TO_SERVER: netLog("TCP connected"); break;
    case WINHTTP_CALLBACK_STATUS_REQUEST_SENT: netLog("HTTP WebSocket request sent"); break;
    case WINHTTP_CALLBACK_STATUS_SECURE_FAILURE: {
      DWORD flags{};
      if (detail && bytes >= sizeof flags)
        std::memcpy(&flags,detail,sizeof flags);
      S reason = "TLS secure failure flags="+std::to_string(flags);
      for (const auto &flag : {
          std::pair<DWORD,const char *>{WINHTTP_CALLBACK_STATUS_FLAG_CERT_REV_FAILED," revocation check failed"},
          {WINHTTP_CALLBACK_STATUS_FLAG_INVALID_CERT," certificate invalid"},
          {WINHTTP_CALLBACK_STATUS_FLAG_CERT_REVOKED," certificate revoked"},
          {WINHTTP_CALLBACK_STATUS_FLAG_INVALID_CA," untrusted certification authority"},
          {WINHTTP_CALLBACK_STATUS_FLAG_CERT_CN_INVALID," certificate hostname mismatch"},
          {WINHTTP_CALLBACK_STATUS_FLAG_CERT_DATE_INVALID," certificate date invalid"},
          {WINHTTP_CALLBACK_STATUS_FLAG_SECURITY_CHANNEL_ERROR," security channel error"}})
        if (flags & flag.first) reason += flag.second;
      cadlog::event(cadlog::Level::Error,"MFC",reason,"TLS flags "+std::to_string(flags));
      break;
    }
    }
  } catch (...) {
    OutputDebugStringW(L"LSFD CAD: WinHTTP diagnostic callback failed.\n");
  }
  SetLastError(savedError);
}

inline const char *closeMeaning(unsigned code) {
  switch (code) {
  case 1000: return "normal closure";
  case 1001: return "peer going away";
  case 1002: return "protocol error";
  case 1003: return "unsupported data";
  case 1007: return "invalid payload";
  case 1008: return "policy violation";
  case 1009: return "message too large";
  case 1011: return "server internal error";
  case 1012: return "service restarting";
  case 1013: return "service temporarily unavailable";
  default: return "no standard explanation available";
  }
}
