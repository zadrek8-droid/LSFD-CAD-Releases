#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "../client/diagnostics/log.h"
#include <cassert>
#include <fstream>
#include <iterator>

static std::string contents(const std::filesystem::path &path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
}

int main() {
  const std::string secret(64,'a');
  const auto clean = cadlog::sanitize(
      "wss://alice:sharedpass@example.test/private?token=querySecret "
      "AccessToken="+secret+" PIN=1234\nAuthorization: Bearer opaque\n"
      "Set-Cookie: auth=cookieSecret\nmember-pass=mfc1.sensitive "
      "C:\\Users\\RealName\\Demo\\LSFD_CAD.asi");
  for (const auto &needle : {secret,std::string("alice"),std::string("sharedpass"),
         std::string("querySecret"),std::string("1234"),std::string("opaque"),std::string("cookieSecret"),
         std::string("mfc1.sensitive"),std::string("RealName"),std::string("/private")})
    assert(clean.find(needle) == std::string::npos);
  assert(clean.find("wss://example.test") != std::string::npos);
  assert(clean.find("LSFD_CAD.asi") != std::string::npos);
  assert(clean.find('\n') == std::string::npos);
  assert(cadlog::origin("wss://user:password@example.test:443/token?q=x") == "wss://example.test:443");
  const auto work = std::filesystem::temp_directory_path()/
      ("lsfd-log-fixture-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  const auto dir = work/"logs";
  std::filesystem::create_directories(work);
  {
    cadlog::Log first;
    assert(first.start(work/"nonexistent"/"asi",dir));
    first.state("CONNECTING",true);
    first.write(cadlog::Level::Debug,"MFC","Disabled debug sample");
    first.write(cadlog::Level::Error,"MFC","DNS | unable to resolve Authorization: Bearer opaque","WinHTTP 12007");
    auto record = first.snapshot();
    assert(record.state == "CONNECTING" && !record.attempt.empty());
    assert(record.error.find("opaque") == std::string::npos && record.code == "WinHTTP 12007");
    first.enableDebug(true);
    first.write(cadlog::Level::Debug,"MFC","Debug sample");
    const auto text = contents(dir/"LSFD_CAD.log");
    assert(text.find("fallback") != std::string::npos);
    assert(text.find("[ERROR] [MFC] DNS") != std::string::npos);
    assert(text.find("[DEBUG] [MFC] Debug sample") != std::string::npos);
    assert(text.find("Disabled debug") == std::string::npos && text.find("opaque") == std::string::npos);
  }
  {
    cadlog::Log next;
    assert(next.start(dir));
    assert(contents(dir/"LSFD_CAD.previous.log").find("WinHTTP 12007") != std::string::npos);
    const std::string sample(8000,'x');
    for (int i = 0; i < 670; ++i)
      next.write(cadlog::Level::Info,"Fixture",sample);
    next.write(cadlog::Level::Fatal,"Startup","Synthetic fatal");
    assert(std::filesystem::file_size(dir/"LSFD_CAD.log") <= cadlog::limit);
    assert(contents(dir/"LSFD_CAD.log").find("Synthetic fatal") != std::string::npos);
    assert(contents(dir/"LSFD_CAD.previous.log").find("WinHTTP 12007") != std::string::npos);
  }
  std::filesystem::remove(dir/"LSFD_CAD.log");
  std::filesystem::remove(dir/"LSFD_CAD.previous.log");
  std::filesystem::remove(dir);
  std::filesystem::remove(work);
  puts("Diagnostic redaction, fallback, flush, rotation and size cap passed");
}
