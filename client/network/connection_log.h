#pragma once
// Called by the network threads. Never log URL credentials, headers or message
// content.
bool logConnections = false;
void netLog(S event) {
  if (!logConnections)
    return;
  static std::mutex writer;
  std::lock_guard lock(writer);
  S file = root + "LSFD_Conexiones.log";
  WIN32_FILE_ATTRIBUTE_DATA attr{};
  if (GetFileAttributesExA(file.c_str(), GetFileExInfoStandard, &attr) &&
      (attr.nFileSizeHigh || attr.nFileSizeLow >= 2 * 1024 * 1024))
    MoveFileExA(file.c_str(), (file + ".1").c_str(), MOVEFILE_REPLACE_EXISTING);
  SYSTEMTIME t{};
  GetLocalTime(&t);
  char stamp[64];
  snprintf(stamp, sizeof stamp, "%04d-%02d-%02d %02d:%02d:%02d.%03d ", t.wYear,
           t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
  for (auto &c : event)
    if ((unsigned char)c < 32 || c == 127)
      c = ' ';
  std::ofstream(file, std::ios::app) << stamp << event.substr(0, 360) << "\n";
}
bool netFail(const char *stage, DWORD code = 0) {
  S line = S("FALLO ") + stage;
  if (code) {
    line += " codigo=" + std::to_string(code);
    switch (code) {
    case 12002:
      line += " tiempo agotado";
      break;
    case 12007:
      line += " nombre no resuelto";
      break;
    case 12029:
      line += " no se pudo conectar al destino";
      break;
    case 12030:
      line += " conexion interrumpida";
      break;
    case 12175:
      line += " error TLS";
      break;
    case 995:
      line += " operacion cancelada";
      break;
    default:
      break;
    }
  }
  netLog(line);
  return false;
}
S logId(const J &payload, const char *key) {
  auto it = payload.find(key);
  if (it == payload.end() || !it->is_string())
    return "-";
  S v = it->get<S>();
  return v.size() == 8 && v.find_first_not_of("0123456789abcdef") == S::npos
             ? v
             : "-";
}
