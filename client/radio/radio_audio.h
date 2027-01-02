#pragma once
// Private channel only. Never change BASS global volume, device settings or
// streams owned by other mods.
#include "radio_chat.h"
#include "radio_sequence.h"
#include "recognition.h"
#include "../waterfx/audio.h"
#include <filesystem>
#include <memory>
#include <random>
#include "../waterfx/resources.h"
namespace portable {
namespace fs = std::filesystem;
struct Options {
  bool ambient = true, chat = true, allChat = true, allChannels = true,
       record = false, start = true, end = true, collapsed = true,
       expand = true, debug = false, rawChat = false;
  int tail = 54, variant = 0, bed = 36, voice = 90, fx = 50;
};
Options options;
std::mutex mutex;
std::vector<S> installed;
std::deque<S> sounds, manualTests;
std::atomic<float> pumpGain{},pumpSpeed{},hydraulicGain{},speakerPan{},speakerGain{};
std::atomic_int apparatusClick{}, apparatusVolume{40};
std::atomic_bool apparatusWarning{};
std::atomic_int mdtVolume{35};
S queuedMdtSound;
void mdtSound(const char *name) {
  std::lock_guard lock(mutex);
  if (queuedMdtSound.empty() || (std::strcmp(name,"button") &&
                                 std::strcmp(name,"tab")))
    queuedMdtSound=name;
}
S report, playing, lastCapture, lastError;
std::atomic_int queued{0}, audioStage{0};
S tailName(int n) {
  return "RX_End/rx_end_" + S(n < 10 ? "0" : "") + std::to_string(n);
}
void trace(const Options &o, const S &line) {
  if (o.debug && o.record)
    std::ofstream(root + "LSFD_Radio_Debug.log", std::ios::app)
        << now() << " " << line << "\n";
}
void fault(const Options &o, S line) {
  trace(o, "ERROR " + line);
  std::lock_guard lock(mutex);
  lastError = line;
}
std::atomic_bool badDictionary{false};
const char *units[] = {"METRO", "E11",   "E211", "T11",  "FR11", "RA11",
                       "RA211", "RA611", "RA811", "BC2",  "LF11", "TF11"};
void effect(S name) {
  std::lock_guard lock(mutex);
  if (sounds.size() < 10)
    sounds.push_back(name);
  else
    recordDiagnostic(Diagnostic::AudioQueue);
}
void test(S line) {
  std::lock_guard lock(mutex);
  if (manualTests.size() < 12)
    manualTests.push_back(line);
}

struct Channel {
  S name, freq, folder;
  int slot = 0;
};
Channel channels[7];
enum Link { Off, Silent, Connecting, Playing, Retry, Unavailable };
std::atomic_int desired{-1}, active{-1}, status{Off}, gain{40};
std::atomic_bool duck{true}, rx{false}, voicePlaying{false};
struct Bass {
  HMODULE dll = nullptr;
  bool ownDevice = false, privateLibrary = false;
  BOOL(WINAPI *freeDevice)() = nullptr;
  ~Bass() {
    if (ownDevice && privateLibrary && freeDevice)
      freeDevice();
    if (dll)
      FreeLibrary(dll);
  }
  DWORD(WINAPI *version)() = nullptr;
  BOOL(WINAPI *init)(int, DWORD, DWORD, HWND, const GUID *) = nullptr;
  DWORD(WINAPI *deviceId)() = nullptr;
  unsigned long long(WINAPI *length)(DWORD, DWORD) = nullptr;
  double(WINAPI *seconds)(DWORD, unsigned long long) = nullptr;
  unsigned long long(WINAPI *bytes)(DWORD, double) = nullptr;
  BOOL(WINAPI *seek)(DWORD, unsigned long long, DWORD) = nullptr;
  DWORD(WINAPI *create)(BOOL, const void *, unsigned long long,
                        unsigned long long, DWORD) = nullptr;
  BOOL(WINAPI *release)(DWORD) = nullptr;
  BOOL(WINAPI *play)(DWORD, BOOL) = nullptr;
  DWORD(WINAPI *state)(DWORD) = nullptr;
  DWORD(WINAPI *level)(DWORD) = nullptr;
  BOOL(WINAPI *volume)(DWORD, DWORD, float) = nullptr;
  int(WINAPI *error)() = nullptr;
  bool load() {
    if (!dll) {
      wchar_t path[MAX_PATH];
      DWORD pathLength = GetModuleFileNameW(nullptr, path, MAX_PATH);
      if (!pathLength || pathLength >= MAX_PATH)
        return false;
      std::wstring file(path);
      file.resize(file.find_last_of(L"\\") + 1);
      file += L"bass.dll";
      const auto bundled = (waterfx::dataDirectory.empty()?fs::path(root):waterfx::dataDirectory) /
                           "lib" / "lsfd_bass.dll";
      constexpr DWORD search = LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32;
      dll = LoadLibraryExW(bundled.c_str(), nullptr, search);
      privateLibrary = dll != nullptr;
      if (!dll)
        dll = LoadLibraryExW(file.c_str(), nullptr, search);
      if (!dll)
        return false;
    }
#define APX_FN(field, name)                                                    \
  field =                                                                      \
      reinterpret_cast<decltype(field)>(GetProcAddress(dll, "BASS_" #name));   \
  if (!field)                                                                  \
  return false
    APX_FN(error, ErrorGetCode);
    APX_FN(version, GetVersion);
    APX_FN(init, Init);
    APX_FN(freeDevice, Free);
    APX_FN(deviceId, GetDevice);
    APX_FN(create, StreamCreateFile);
    APX_FN(length, ChannelGetLength);
    APX_FN(seconds, ChannelBytes2Seconds);
    APX_FN(bytes, ChannelSeconds2Bytes);
    APX_FN(seek, ChannelSetPosition);
    APX_FN(release, StreamFree);
    APX_FN(play, ChannelPlay);
    APX_FN(state, ChannelIsActive);
    APX_FN(level, ChannelGetLevel);
    APX_FN(volume, ChannelSetAttribute);
#undef APX_FN
    if (HIWORD(version()) != 0x204)
      return false;
    ownDevice = init(-1, 44100, 0, nullptr, nullptr) != FALSE;
    const DWORD selected = deviceId();
    return selected != DWORD(-1) && selected != 0;
  }
};

struct CaptureStats {
  std::atomic_ullong received{0}, headers{0}, parsed{0}, intents{0},
      handedOff{0}, dropped{0};
  S latest, reason;
} captureStats;
ic::Inbox captureInbox;
std::atomic_bool audioAcceptsChat{false};

void captureLog(bool enabled, unsigned long long seq, const S &tag,
                const S &value) {
  if (!enabled)
    return;
  static std::mutex fileMutex;
  std::lock_guard guard(fileMutex);
  const auto folder = fs::path(root) / "logs";
  const auto path = folder / "radio_capture_debug.log";
  std::error_code ec;
  fs::create_directories(folder, ec);
  const auto size = fs::file_size(path, ec);
  if (!ec && size >= 1024 * 1024) {
    auto previous = path;
    previous += ".1";
    fs::remove(previous, ec);
    if (!ec)
      fs::rename(path, previous, ec);
    if (ec)
      return;
  }
  std::ofstream(path, std::ios::app) << '[' << tag << "] #" << seq << ' '
      << J(value).dump(-1, ' ', false, J::error_handler_t::replace) << '\n';
}

void captureDrop(const Options &o, unsigned long long seq, const S &reason) {
  ++captureStats.dropped;
  captureLog(o.rawChat, seq, "DROP", reason);
  std::lock_guard lock(mutex);
  captureStats.reason = reason;
}

S chatUtf8(const S &raw, S &encoding) {
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.c_str(), -1,
                          nullptr, 0)) {
    encoding = "UTF-8";
    if (std::all_of(raw.begin(), raw.end(), [](unsigned char c) { return c < 128; }))
      encoding = "ASCII";
    return raw;
  }
  encoding = "Windows-1252";
  const int size = MultiByteToWideChar(1252, 0, raw.data(), int(raw.size()),
                                       nullptr, 0);
  std::wstring wide(size, L'\0');
  if (size)
    MultiByteToWideChar(1252, 0, raw.data(), int(raw.size()), wide.data(), size);
  const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), size,
                                        nullptr, 0, nullptr, nullptr);
  S utf(bytes, '\0');
  if (bytes)
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, utf.data(), bytes, nullptr, nullptr);
  return utf;
}

void receiveChat(const ic::Entry &entry, const Options &o, ic::Engine *engine) {
  const auto seq = ++captureStats.received;
  const S prefixBytes = ic::field(entry.prefix), textBytes = ic::field(entry.text);
  S prefixEncoding, textEncoding, encoding;
  const S prefix = chatUtf8(prefixBytes, prefixEncoding);
  const S text = chatUtf8(textBytes, textEncoding);
  const S raw = chatUtf8(ic::assemble(prefixBytes, textBytes), encoding);
  const bool redacted = ic::sensitive(raw) || ic::sensitive(prefix) || ic::sensitive(text);
  captureLog(o.rawChat, seq, "CHAT_CAPTURE",
             "Entry received type=" + std::to_string(entry.type) +
             " stamp=" + std::to_string(entry.stamp) +
             " color=" + std::to_string(entry.color) +
             " prefixColor=" + std::to_string(entry.prefixColor) +
             " prefixBytes=" + std::to_string(prefixBytes.size()) +
             " textBytes=" + std::to_string(textBytes.size()) +
             " encoding=" + prefixEncoding + "/" + textEncoding + "/" + encoding);
  captureLog(o.rawChat, seq, "CHAT_RAW_PREFIX", redacted ? "[REDACTED]" : prefix);
  captureLog(o.rawChat, seq, "CHAT_RAW_TEXT", redacted ? "[REDACTED]" : text);
  captureLog(o.rawChat, seq, "CHAT_RECONSTRUCTED", redacted ? "[REDACTED]" : raw);
  {
    std::lock_guard lock(mutex);
    captureStats.latest = redacted ? "[REDACTED]" : raw;
  }
  if (!redacted && engine && engine->radioEntry(raw)) {
    const auto report = engine->radioLine(raw);
    if (report.channel && !report.character.empty() && !report.payload.empty() &&
        report.channel == desired.load() + 1) {
      if (radioStatusSupported && !engine->statusIntent(report.payload).first.empty())
        sendOp("radioStatus", {{"channel", report.channel}, {"slot", report.slot},
                               {"character", report.character}, {"text", report.payload}});
    }
  }
  if (redacted)
    captureDrop(o, seq, "sensitive entry");
  else if (!audioAcceptsChat)
    captureDrop(o, seq, "recognition/audio worker unavailable");
  else if (!captureInbox.add({raw, "chat", entry.color, seq})) {
    recordDiagnostic(Diagnostic::AudioQueue);
    captureDrop(o, seq, "capture queue full");
  }
}

std::unique_ptr<ic::Engine> loadRadioEngine() {
  const auto folder = fs::path(root) / "Resources" / "Radio" / "Config";
  auto load = [&](const char *name) {
    std::ifstream input(folder / name);
    return J::parse(input);
  };
  return std::make_unique<ic::Engine>(load("radio_units.json"),
                                     load("radio_recognition.json"),
                                     load("radio_channels.json"));
}

void captureChat() {
  std::unique_ptr<ic::Engine> engine;
  if (!qa) {
    try {
      engine = loadRadioEngine();
    } catch (const std::exception &) {
      // Playback reports dictionary errors through the existing diagnostics.
    }
  }
  ic::History history;
  BYTE *previous = nullptr;
  S lastState;
  bool logging = false;
  while (!radioExit) {
    Sleep(12);
    Options o;
    {
      std::lock_guard lock(mutex);
      o = options;
    }
    SampFocus samp;
    BYTE *chat = nullptr;
    ic::Visible view{}, confirmed{};
    S state;
    if (!samp.identify() || qa)
      state = "SA-MP DL-R1 unavailable or incompatible";
    else if (!SampFocus::read(samp.base + 0x2aca10, chat) || !chat ||
             !SampFocus::read(chat + 0x132, view))
      state = "CChat buffer unavailable";
    else if (!SampFocus::read(chat + 0x132, confirmed) ||
             !std::equal(view.begin(), view.end(), confirmed.begin(), ic::sameEntry))
      continue; // The game is shifting the buffer. Retry on the next poll.
    else
      state = "CChat buffer ready";

    if (state != lastState || (o.rawChat && !logging)) {
      captureLog(o.rawChat, 0, "CAPTURE_STATE", state);
      lastState = state;
      std::lock_guard lock(mutex);
      captureStats.reason = state;
    }
    logging = o.rawChat;
    if (state != "CChat buffer ready" || chat != previous)
      history.baseline = false;
    previous = chat;
    if (state != "CChat buffer ready")
      continue;

    auto entries = history.capture(view);
    if (history.discontinuity)
      captureLog(o.rawChat, 0, "CAPTURE_STATE", "No snapshot overlap; baseline reset");
    for (const auto &entry : entries)
      receiveChat(entry, o, engine.get());
  }
}
struct Clock {
  std::vector<fs::path> files;
  int file = -1;
  double position = 0, duration = 0;
  ULONGLONG at = 0;
};
struct Packet {
  int tacticalChannel = 0;
  std::deque<fs::path> clips;
  bool urgent = false;
  S description;
};
void runAudio() {
  fs::path base = fs::path(root) / "Resources" / "Radio";
  std::unique_ptr<ic::Engine> engine;
  try {
    engine = loadRadioEngine();
  } catch (const std::exception &err) {
    Options snapshot;
    {
      std::lock_guard lock(mutex);
      snapshot = options;
    }
    fault(snapshot, S("JSON / regex: ") + err.what());
    badDictionary = true;
    recordDiagnostic(Diagnostic::Recognition);
  }
  std::mt19937 rng(std::random_device{}());
  using Paths = std::vector<fs::path>;
  std::map<S, Paths> bank;
  std::map<S, int> previous;
  std::vector<S> voices;
  std::error_code ec;
  static const std::regex suffix("_[0-9]+$");
  S lastTacticalVoice;
  for (auto &v : fs::directory_iterator(base / "Voices", ec)) {
    if (!v.is_directory())
      continue;
    S voice = v.path().filename().u8string();
    bool validVoice = false;
    for (auto &f : fs::recursive_directory_iterator(v.path(), ec)) {
      if (f.path().extension() != ".mp3" || !f.is_regular_file() ||
          f.file_size() < 128)
        continue;
      S dir = f.path()
                  .parent_path()
                  .lexically_relative(base / "Voices")
                  .generic_u8string();
      S key = dir + "/" +
              std::regex_replace(f.path().stem().u8string(), suffix, "");
      bank[key].push_back(f.path());
      if (key == voice + "/Fragments/id_E11" ||
          key == voice + "/Units/E11/responding" ||
          key == voice + "/Fragments/responding")
        validVoice = true;
    }
    if (validVoice)
      voices.push_back(voice);
  }
  Clock clocks[7];
  auto scan = [&](fs::path path, Paths &files) {
    for (auto &f : fs::directory_iterator(path, ec)) {
      S ext = f.path().extension().string();
      if (f.is_regular_file() && !_stricmp(ext.c_str(), ".mp3"))
        files.push_back(f.path());
    }
  };
  auto common = base / "Recordings";
  for (int j = 0; j < 7; j++) {
    scan(common / channels[j].folder, clocks[j].files);
    if (clocks[j].files.empty())
      scan(common, clocks[j].files);
  }
  Bass api;
  if (!api.load()) {
    Options currentOptions;
    {
      std::lock_guard lock(mutex);
      currentOptions = options;
    }
    fault(currentOptions,
          api.dll
              ? "BASS 2.4 init " + std::to_string(api.error ? api.error() : -1)
              : "bass.dll / Win32 " + std::to_string(GetLastError()));
    status = Unavailable;
    recordDiagnostic(Diagnostic::AudioInit);
    return;
  }
  // Reject voice folders whose reference clip cannot be decoded by this BASS
  // build.
  voices.erase(std::remove_if(voices.begin(), voices.end(),
                              [&](const S &name) {
                                for (auto suffix : {"/Fragments/id_E11", "/Units/E11/responding",
                                                    "/Fragments/responding"}) {
                                  auto it = bank.find(name + suffix);
                                  if (it == bank.end())
                                    continue;
                                  for (auto &path : it->second) {
                                    DWORD h = api.create(false, path.c_str(), 0,
                                                         0, 0x80000000u);
                                    if (h) {
                                      api.release(h);
                                      return false;
                                    }
                                  }
                                }
                                return true;
                              }),
               voices.end());
  {
    std::lock_guard lock(mutex);
    installed = voices;
  }
  waterfx::WaterLoop<Bass> water(api);
  std::map<S,std::unique_ptr<waterfx::WaterLoop<Bass>>> remoteWater;
  const auto waterPath=waterfx::resourceDirectory/"water-flow.wav";
  ULONGLONG nextWaterError=0;
  DWORD motors[2]{},clickFx=0,speakerFx=0; float levels[2]{};
  DWORD bed = 0, voice = 0, fx = 0, mdtFx = 0;
  auto close = [&](DWORD &h) {
    if (h)
      api.release(h);
    h = 0;
  };
  auto open = [&](const fs::path &p) {
    return api.create(false, p.c_str(), 0, 0, 0x80000000u);
  };
  auto choose = [&](int n, int prev) { return radio_sequence::variant(rng, n, prev); };
  auto pick = [&](S key) -> fs::path {
    auto it = bank.find(key);
    if (it == bank.end())
      return {};
    int idx = choose(int(it->second.size()),
                     previous.count(key) ? previous[key] : -1);
    previous[key] = idx;
    return it->second[idx];
  };
  struct CaptureReceiver {
    CaptureReceiver() { audioAcceptsChat = true; }
    ~CaptureReceiver() { audioAcceptsChat = false; }
  } captureReceiver;
  struct PlaybackVisibility {
    ~PlaybackVisibility() { radioActivation.playback(false); }
  } playbackVisibility;
  struct PendingRadio { ic::Message message; S request; ULONGLONG deadline; };
  std::deque<PendingRadio> pendingRadio;
  std::deque<Packet> queue;
  Packet current;
  int lastTail = -1;
  bool tail = false, fxTail = false, logging = false;
  int last = -1;
  float envelope = 1, dispatch = 1;
  bool tone = false;
  ULONGLONG gap = 0, retry = 0, signal = 0;
  auto soundFile = [&](S k) { return base / "Effects" / (k + ".wav"); };
  while (!radioExit) {
    Sleep(12);
    const auto cue=waterfx::readSound();
    const auto waterError=[&](int error){
      if(GetTickCount64()<nextWaterError)return;
      nextWaterError=GetTickCount64()+5000;
      cadlog::event(cadlog::Level::Warning,"WaterFX","Audio "+waterPath.u8string()+
        ": BASS "+std::to_string(error));
    };
    const auto waterNow=GetTickCount64();
    water.tick(waterPath.c_str(),cue,waterNow,waterError);
    const auto remoteCues=waterfx::readRemoteSound();
    for(auto it=remoteWater.begin();it!=remoteWater.end();){
      const auto found=std::find_if(remoteCues.begin(),remoteCues.end(),[&](const auto &entry){
        return entry.session==it->first&&entry.cue.active&&waterNow-entry.cue.time<=750;
      });
      if(found==remoteCues.end())it=remoteWater.erase(it);
      else ++it;
    }
    for(const auto &entry:remoteCues){
      if(!entry.cue.active||waterNow-entry.cue.time>750)continue;
      auto &source=remoteWater[entry.session];
      if(!source)source=std::make_unique<waterfx::WaterLoop<Bass>>(api);
      source->tick(waterPath.c_str(),entry.cue,waterNow,waterError);
    }
    for(int i=0;i<2;++i){
      float target=i?hydraulicGain.load():pumpGain.load();
      levels[i]+=(target-levels[i])*.12f;
      auto &h=motors[i];
      if(levels[i]<.002f){close(h);continue;}
      if(!h){
        const auto apparatus = base.parent_path() / "Apparatus";
        auto path = !i ? apparatus / "Sounds" / "pump.wav" : apparatus / "hydraulic.wav";
        if (!i && !std::filesystem::exists(path))
          path = apparatus / "pump.wav";
        h=api.create(false,path.c_str(),0,0,0x80000004u);
        if(h){api.volume(h,2,0);api.play(h,false);}
      }
      if(h){
        api.volume(h,2,levels[i]);
        if(!i)api.volume(h,1,15000.f+14000.f*pumpSpeed.load());
      }
    }
    bool warn=apparatusWarning.exchange(false);
    const int action = apparatusClick.exchange(0);
    if (clickFx && !api.state(clickFx)) close(clickFx);
    if ((warn || action) && apparatusVolume>0 && (!clickFx || warn)) {
      static const char *effects[]{"button.wav","button.wav","select.wav","tab.wav",
                                  "navigation.wav","power_on.wav","power_off.wav"};
      close(clickFx);
      clickFx = open(base.parent_path()/"MDT"/"Audio"/(warn?"error.wav":effects[action]));
      if (clickFx) {
        api.volume(clickFx,2,apparatusVolume*.0045f);
        if (!api.play(clickFx,false)) close(clickFx);
      }
    }
    int id = desired.load();
    auto t = GetTickCount64();
    Options o;
    S sound, mdtEffect;
    std::vector<ic::Message> lines;
    {
      std::lock_guard lock(mutex);
      o = options;
      mdtEffect.swap(queuedMdtSound);
      if (!fx && !voice && current.clips.empty() && queue.empty() && !sounds.empty()) {
        sound = sounds.front();
        sounds.pop_front();
      }
      while (!manualTests.empty()) {
        lines.push_back({manualTests.front(), "manual"});
        manualTests.pop_front();
      }
    }
    if (o.debug && o.record && !logging)
      trace(o, "BASS ready, voices=" + std::to_string(voices.size()) +
                   " dictionary=" + std::to_string(engine != nullptr));
    logging = o.debug && o.record;
    if (last != id) {
      trace(o, "channel=" + std::to_string(id + 1));
      queued = 0;
      audioStage = 0;
      if (last >= 0) {
        std::lock_guard lock(mutex);
        report.clear();
        playing.clear();
      }
      close(bed);
      if (id < 0 || current.tacticalChannel) {
        close(voice); close(speakerFx);
        current = {};
      }
      queue.erase(std::remove_if(queue.begin(), queue.end(),
                                 [&](const Packet &p) { return id < 0 || (p.tacticalChannel && p.tacticalChannel != id + 1); }),
                  queue.end());
      rx = false;
      signal = gap = retry = 0;
      last = id;
      active = id;
      status = id < 0 ? Off : Silent;
    }
    if (mdtFx && (!api.state(mdtFx) || voice || fx || !sound.empty()))
      close(mdtFx);
    if (!mdtFx && !voice && !fx && sound.empty() && !mdtEffect.empty() &&
        current.clips.empty() && queue.empty() && mdtVolume>0) {
      mdtFx=open(base.parent_path() / "MDT" / "Audio" / (mdtEffect+".wav"));
      if (mdtFx) {
        api.volume(mdtFx,2,mdtVolume*.01f);
        if (!api.play(mdtFx,false))
          close(mdtFx);
      }
    }
    float master = gain * .01f;
    dispatch += ((cadTone && duck ? .22f : 1.f) - dispatch) * .15f;
    master *= dispatch;
    if (!sound.empty()) {
      close(fx);
      fxTail = sound.rfind("RX_End/", 0) == 0;
      fx = open(soundFile(sound));
      trace(o, "FX " + sound);
      if (!fx)
        fault(o, sound + " BASS " + std::to_string(api.error()));
      if (fx) {
        api.volume(fx, 2, master * (fxTail ? o.tail : o.fx) * .01f);
        if (!api.play(fx, false)) {
          recordDiagnostic(Diagnostic::Playback);
          fault(o, "FX play " + std::to_string(api.error()));
          close(fx);
        }
      }
    }
    if (fx) {
      api.volume(fx, 2, master * (fxTail ? o.tail : o.fx) * .01f);
      if (!api.state(fx))
        close(fx);
    }
    for (auto &msg : captureInbox.drain()) {
      if (engine)
        lines.push_back(std::move(msg));
      else
        captureDrop(o, msg.sequence, "recognition dictionary unavailable");
    }
    if (!engine) lines.clear();
    for (auto &msg : lines) {
      S request;
      if (msg.origin != "manual" && iriEnabled && iriSupported && online && o.chat &&
          pendingRadio.size()<24 && engine->radioEntry(msg.raw)) {
        const auto entry=engine->radioLine(msg.raw);
        if (id>=0 && entry.channel==id+1 && !entry.character.empty() &&
            !entry.payload.empty() && !ic::sensitive(msg.raw))
          request=sendOp("iriRadio",{{"channel",entry.channel},{"slot",entry.slot},
                       {"character",entry.character},{"text",entry.payload}});
      }
      pendingRadio.push_back({std::move(msg),request,t+4600});
    }
    while (!pendingRadio.empty()) {
      auto &pending=pendingRadio.front();
      J interpreted;
      if (!pending.request.empty()) {
        interpreted=takeIriReply(pending.request);
        if (interpreted.is_null() && online && iriEnabled && t<pending.deadline && pendingRadio.size()<25)
          break;
      }
      auto msg=std::move(pending.message);
      const bool requested=!pending.request.empty();
      if (requested) discardIriReply(pending.request);
      pendingRadio.pop_front();
      bool semantic=false;
      Packet semanticPacket;
      if (requested && iriEnabled && interpreted.is_object() &&
          interpreted.contains("fallback") && interpreted["fallback"]==false) {
        const auto clips=interpreted.find("clips");
        const auto channel=interpreted.find("channel");
        if (clips!=interpreted.end() && clips->is_array() && clips->size()<=10 &&
            channel!=interpreted.end() && *channel==id+1) {
          semantic=true;
          const S voice=interpreted.value("voice",S{});
          if (!clips->empty() && (id>=4 ? (voice!="am_eric" && voice!="am_liam")
                                       : voice!="am_onyx"))
            semantic=false;
          for (const auto &clip:*clips) {
            if (!semantic || !clip.is_string() ||
                clip.get_ref<const S &>().rfind(voice+"/Fragments/",0)!=0) {
              semantic=false;
              break;
            }
            auto file=pick(clip.get<S>());
            if (file.empty()) { semantic=false; break; }
            semanticPacket.clips.push_back(std::move(file));
          }
          semanticPacket.tacticalChannel=id>=4 ? id+1 : 0;
        }
      }
      if (msg.origin!="manual") iriFallback=!semantic;
      if (semantic) {
        if (id>=0 && o.chat && !semanticPacket.clips.empty() && queue.size()<64) {
          semanticPacket.description="IRI";
          if (o.start) semanticPacket.clips.push_front(soundFile("rx_start"));
          if (o.end) semanticPacket.clips.emplace_back("$tail");
          queue.push_back(std::move(semanticPacket));
          ++captureStats.handedOff;
        }
        continue;
      }
      bool manual = msg.origin == "manual";
      auto entry = engine->radioLine(msg.raw);
      int route = entry.channel;
      S line = manual ? msg.raw : entry.payload;
      if (!manual && !route)
        line.clear();
      bool preview = manual && line.rfind("@preview ", 0) == 0;
      bool onyx = manual && line == "@onyx";
      if (onyx) {
        preview = true;
        line = "@preview E11";
      }
      auto mark = [&](const S &tag, const S &value) {
        if (!manual)
          captureLog(o.rawChat, msg.sequence, tag, value);
      };
      auto drop = [&](const S &reason) {
        if (!manual)
          captureDrop(o, msg.sequence, reason);
      };
      if (!manual) {
        if (!entry.slot) {
          drop("parser: no valid [CH:, S:] header");
          continue;
        }
        ++captureStats.headers;
        mark("RADIO_HEADER", "Matched CH and S");
        mark("RADIO_CHANNEL", route ? channels[route - 1].name : "unknown");
        mark("RADIO_SLOT", std::to_string(entry.slot));
        mark("RADIO_CHARACTER", entry.character);
        mark("RADIO_MESSAGE", entry.payload);
        if (!route || entry.character.empty() || line.empty()) {
          drop(!route ? "parser: unknown CH" : entry.character.empty()
               ? "parser: missing character or colon" : "parser: empty message");
          continue;
        }
        ++captureStats.parsed;
      }
      S summary = msg.origin + " | " + msg.raw + "\nCH=" +
                  (route ? channels[route - 1].name : S("unknown")) + " S=" + std::to_string(entry.slot) +
                  " character=" + entry.character + " tuned=" +
                  std::to_string(id + 1) + "\npayload=" + line + "\n";
      auto publish = [&](S detail) {
        trace(o, detail);
        std::lock_guard lock(mutex);
        lastCapture = detail;
      };
      if (line.empty()) {
        publish(summary + "DROP parser: unknown channel or empty payload");
        continue;
      }
      const auto statusIntent = engine->statusIntent(line);
      if (!statusIntent.first.empty())
        summary += "Local status: " + statusIntent.first + " " + statusIntent.second + "\n";
      auto r = engine->parse(preview ? line.substr(9) + " respondiendo" : line,
                             id + 1, o.allChannels, route);
      if (preview && line.substr(9) == "METRO") {
        r.from = "METRO";
        r.to = "E11";
        r.events = {"radio_check"};
        r.score = 100;
        r.channel = id + 1;
        r.reason.clear();
      }
      summary += r.normalized + "\naliases=" + r.aliases + "\n" + r.keywords + "\n" + r.from + " > " +
                 r.to + " / CH " + std::to_string(r.channel) + " / " +
                 std::to_string(r.score) + "%\n";
      for (auto &k : r.events)
        summary += k + " ";
      if (r.events.empty()) {
        drop("recognition: " + r.reason);
        publish(summary + "DROP " + r.reason);
        continue;
      }
      S intentions;
      for (const auto &event : r.events)
        intentions += event + " ";
      mark("RADIO_INTENT", intentions);
      if (!manual)
        ++captureStats.intents;
      if (id < 0 || (!manual && !o.chat)) {
        drop(id < 0 ? "playback paused" : "recognition playback disabled");
        continue;
      }
      S v = "am_onyx";
      if (r.tactical) {
        std::vector<S> choices;
        for (S candidate : {"am_eric", "am_liam"}) {
          if (std::find(voices.begin(), voices.end(), candidate) == voices.end())
            continue;
          auto prefix = candidate + "/Fragments/";
          if (bank.count(prefix + "id_" + r.from) &&
              (r.to.empty() || bank.count(prefix + "id_" + r.to)) &&
              std::all_of(r.events.begin(), r.events.end(),
                          [&](const S &k) { return bank.count(prefix + k); }))
            choices.push_back(candidate);
        }
        if (choices.empty()) {
          drop("audio: tactical voice unavailable");
          publish(summary + "DROP tactical voice unavailable");
          continue;
        }
        v = radio_sequence::voice(rng, choices, lastTacticalVoice);
        lastTacticalVoice = v;
      }
      summary += " / " + v;
      trace(o, "MATCH " + summary);
      Packet p;
      p.urgent = r.urgent;
      p.tacticalChannel = r.tactical ? r.channel : 0;
      S dir = v +
              (r.from == "METRO" ? "/Metro/" + (r.to.empty() ? "General" : r.to)
                                 : "/Units/" + r.from) +
              "/";
      bool modular = r.tactical || (!r.to.empty() &&
                      r.to != "METRO" && r.from != "METRO");
      auto fragments = modular ? radio_sequence::fragments(r.from, r.to, r.events)
                               : r.events;
      for (auto &k : fragments) {
        auto file = !modular && p.clips.empty() ? pick(dir + k) : fs::path{};
        if (file.empty()) {
          file = pick(v + "/Fragments/" + k);
          if (file.empty()) {
            summary += " missing " + k;
            p.clips.clear();
            break;
          }
          if (!modular && p.clips.empty()) {
            auto intro = pick(v + "/Fragments/id_" + r.from);
            if (!intro.empty())
              p.clips.push_back(intro);
          }
        }
        p.clips.push_back(file);
      }
      if (p.clips.empty()) {
        recordDiagnostic(Diagnostic::Resource);
        drop("audio: missing file");
        publish(summary + " DROP missing file");
        continue;
      }
      bool missing = false;
      for (auto &clip : p.clips) {
        std::error_code ec;
        bool exists = fs::is_regular_file(clip, ec);
        auto path = clip.lexically_relative(base).generic_u8string();
        trace(o, (exists ? "FILE OK " : "FILE MISSING ") + path);
        if (!exists) {
          missing = true;
          fault(o, "Missing " + path);
          break;
        }
      }
      if (missing) {
        recordDiagnostic(Diagnostic::Resource);
        drop("audio: missing file");
        publish(summary + " DROP missing file");
        continue;
      }
      summary += "\nFILE OK " +
                 p.clips.front().lexically_relative(base).generic_u8string();
      p.description = summary;
      publish(summary + " OK");
      if (o.start)
        p.clips.push_front(soundFile("rx_start"));
      if (o.end)
        p.clips.emplace_back("$tail");
      if (queue.size() >= 64) {
        recordDiagnostic(Diagnostic::AudioQueue);
        if (!p.urgent || queue.back().urgent) {
          drop("audio: queue full");
          continue;
        }
        queue.pop_back();
      }
      if (p.urgent)
        queue.insert(std::find_if(queue.begin(), queue.end(),
                                  [](auto &q) { return !q.urgent; }),
                     p);
      else
        queue.push_back(p);
      if (!manual)
        ++captureStats.handedOff;
      mark("AUDIO_QUEUED", v + " clips=" + std::to_string(p.clips.size()));
    }
    if (id < 0) {
      voicePlaying = false;
      radioActivation.playback(false);
      continue;
    }
    if (voice && !api.state(voice)) {
      trace(o, "segment finished");
      close(voice); close(speakerFx);
      gap = t;
    }
    if (!fx && !voice && current.clips.empty() && !queue.empty()) {
      current = std::move(queue.front());
      queue.pop_front();
      gap = t + 85;
    }
    const int tuned = desired.load();
    if (current.tacticalChannel && current.tacticalChannel != tuned + 1) {
      if (!current.clips.empty())
        trace(o, "DROP queued tactical channel mismatch");
      current.clips.clear();
    }
    if (!voice && !current.clips.empty() && t >= gap) {
      auto f = current.clips.front();
      current.clips.pop_front();
      tail = f == "$tail";
      if (tail) {
        lastTail = o.variant ? o.variant - 1 : choose(10, lastTail);
        f = soundFile(tailName(lastTail + 1));
      }
      tone = f.extension() == ".wav";
      voice = open(f);
      if (!voice) {
        recordDiagnostic(Diagnostic::Playback);
        fault(o, f.generic_u8string() + " BASS open " +
                     std::to_string(api.error()));
        if (!tone)
          current.clips.clear();
      }
      trace(o, "OPEN " + f.lexically_relative(base).generic_u8string() +
                   " handle=" + std::to_string(voice));
      if (voice) {
#ifdef RADIO_TEST
        printf("PLAY %s envelope %.3f queue %d\n",
               f.filename().string().c_str(), envelope, int(queue.size()));
#endif
        api.volume(voice, 2,
                   master *
                       (tail   ? o.tail
                        : tone ? o.fx
                               : o.voice) *
                       .01f);
        // Only split an already authorized local clip. Never fetch or infer again.
        if(speakerGain.load()>.002f){
          speakerFx=open(f);
          if(speakerFx){
            api.volume(speakerFx,2,0);
            if(!api.play(speakerFx,false))close(speakerFx);
          }
        }
        if (!api.play(voice, false)) {
          recordDiagnostic(Diagnostic::Playback);
          fault(o, "BASS play " + std::to_string(api.error()));
          close(voice); close(speakerFx);
        } else if (!tone && !tail) {
          std::lock_guard lock(mutex);
          report = current.description;
          playing = f.lexically_relative(base).generic_u8string();
        }
      }
    }
    if(voice && speakerFx && speakerGain.load()<=.002f)close(speakerFx);
    if(voice){
      const float volume=master*(tail?o.tail:tone?o.fx:o.voice)*.01f;
      const float share=speakerFx?.72f*speakerGain.load():0.f;
      api.volume(voice,2,volume*(1-share));
      if(speakerFx){
        api.volume(speakerFx,2,volume*share);
        api.volume(speakerFx,3,speakerPan.load());
      }
    }
    if (voice && !tone && !tail && api.state(voice)==1)
      radioActivation.playback(true);
    if (!voice && current.clips.empty() && queue.empty())
      radioActivation.playback(false);
    queued = int(queue.size());
    int stage = voice                   ? (tail   ? 3
                                           : tone ? 1
                                                  : 2)
                : current.clips.empty() ? 0
                                        : 4;
    voicePlaying = (voice && !tail && !tone) || !current.clips.empty();
    if (audioStage.exchange(stage) != stage)
      trace(o, "stage=" + std::to_string(stage) +
                   " queue=" + std::to_string(queued.load()) +
                   " master=" + std::to_string(master));
    bool talking = voice || fx || cadTone || !current.clips.empty();
    envelope += ((talking ? 0.f : 1.f) - envelope) * (talking ? .42f : .055f);
    auto &c = clocks[id];
    if (!o.ambient)
      close(bed);
    if (bed && !api.state(bed)) {
      close(bed);
      c.duration = 0;
    }
    if (!bed && o.ambient && !c.files.empty() && t >= retry) {
      double pos = c.position + (t - c.at) * .001;
      bool fresh = c.duration <= 0 || pos >= c.duration;
      double carry = c.duration > 0 ? pos - c.duration : 0;
      if (fresh)
        c.file = choose(int(c.files.size()), c.file);
      bed = open(c.files[c.file]);
      if (bed) {
        c.duration = api.seconds(bed, api.length(bed, 0));
        if (fresh)
          pos = c.duration * (rng() % 8500) * .0001;
        if (c.duration > 0 && carry > 0)
          pos = fmod(pos + carry, c.duration);
        if (c.duration <= 0 || !api.seek(bed, api.bytes(bed, pos), 0))
          pos = 0;
        c.at = t;
        c.position = pos;
        api.volume(bed, 2, 0);
        if (!api.play(bed, false)) {
          fault(o, "Recording play " + std::to_string(api.error()));
          close(bed);
        }
#ifdef RADIO_TEST
        printf("Disk ch=%d offset=%.2f length=%.2f\n", id + 1, pos, c.duration);
#endif
      }
      if (!bed) {
        fault(o, "Recording unavailable " +
                     c.files[c.file].filename().generic_u8string());
        retry = t + 1500;
        c.duration = 0;
      }
    }
    if (bed)
      api.volume(bed, 2,
                 master * o.bed * .01f * (envelope < .01f ? 0.f : envelope));
    if (bed && o.bed && envelope > .05f) {
      DWORD lvl = api.level(bed);
      if (lvl != DWORD(-1) && std::max(LOWORD(lvl), HIWORD(lvl)) > 160)
        signal = t + 140;
    }
    rx = master > 0 && (talking || (bed && t < signal));
    status = bed || talking ? Playing : Silent;
  }
  for(auto &motor:motors)close(motor);
  close(clickFx);
  voicePlaying = false;
  close(bed);
  close(voice); close(speakerFx);
  close(fx);
  close(mdtFx);
}
void listen() {
  while (!radioExit) {
    try {
      runAudio();
    } catch (const std::exception &err) {
      {
        std::lock_guard lock(mutex);
        lastError = err.what();
      }
      status = Unavailable;
      rx = false;
      voicePlaying = false;
      recordDiagnostic(Diagnostic::Internal);
    }
    for (int i = 0; i < 50 && !radioExit; ++i)
      Sleep(100);
  }
}
} // namespace portable
