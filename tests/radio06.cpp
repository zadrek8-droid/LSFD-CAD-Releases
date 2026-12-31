#include <fstream>
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <json.hpp>
using S = std::string;
using J = nlohmann::json;
#include "../client/radio/radio_chat.h"
#include "../client/radio/radio_hover.h"
#include "../client/radio/radio_sequence.h"
#include "../client/cad/dispatch_radio.h"

void check(bool ok, const S &message) {
  if (!ok)
    throw std::runtime_error(message);
}

int main(int argc, char **argv) {
  auto load = [](S name) {
    std::ifstream file("shared/radio/radio_" + name + ".json");
    return J::parse(file);
  };
  auto config = load("recognition");
  config["chat"].push_back({{"pattern", "^TEST-FIXTURE (.+)$"}, {"channel", 6}});
  auto units = load("units");
  ic::Engine engine(units, config, load("channels"));
  if (argc == 2) {
    std::ifstream input(argv[1]);
    for (const auto &row : J::parse(input)) {
      const auto start = std::chrono::steady_clock::now();
      auto result = engine.parse(row.at("text"), row.at("tuned"), false, row.at("source"));
      const auto ms = std::chrono::duration<double, std::milli>(
          std::chrono::steady_clock::now() - start).count();
      std::cout << J({{"events", result.events}, {"reason", result.reason},
                      {"from", result.from}, {"to", result.to}, {"ms", ms},
                      {"tactical", result.tactical}}).dump() << '\n';
    }
    return 0;
  }
  using portable::HudMotion;
  using portable::HudState;
  HudMotion hud;
  check(hud.position(10) == 0 && hud.target == HudState::Hidden, "hidden at boot");
  check(hud.update(10, true, true) == 0 && hud.target == HudState::Collapsed,
        "wake targets collapsed even with pointer already over radio");
  const float halfway = hud.update(10.16, true, true);
  check(halfway > .49f && halfway < .51f && hud.target == HudState::Collapsed,
        "slide in at half duration");
  const portable::Box box{10, 20, 60, 400};
  auto presented = box;
  presented.y = HudMotion::top(box, 500, halfway);
  check(HudMotion::hit(presented, 500, 30, 480) &&
        !HudMotion::hit(presented, 500, 30, 300) &&
        !HudMotion::hit(presented, 500, 30, 500), "animated hit box");
  check(hud.update(10.33, true, true) == 1 && hud.target == HudState::Expanded,
        "hover expands after reaching collapsed");
  check(hud.update(10.66, true, true) == 2, "pressed control holds expansion");
  check(hud.update(10.67, true, false) == 2 && hud.target == HudState::Collapsed,
        "release begins collapse from current position");
  check(hud.update(11, true, false) == 1, "release leaves radio collapsed");
  portable::RadioActivation activation;
  check(!activation.visible(false) && activation.visible(true), "manual hold at boot");
  activation.playback(true);
  check(activation.visible(true) && activation.visible(false), "manual release preserves playback");
  activation.playback(false);
  check(!activation.visible(false), "queue completion hides automatic radio");
  HudMotion reversal;
  reversal.aim(HudState::Expanded, 8);
  reversal.aim(HudState::Hidden, 9);
  const float movingDown = reversal.position(9.12);
  check(movingDown > 1 && movingDown < 2, "release slides down from expanded");
  check(reversal.update(9.12, true, true) == movingDown &&
        reversal.target == HudState::Collapsed &&
        reversal.update(9.45, true, false) == 1, "repress reverses continuously to collapsed");
  check(hud.update(40, false, false) == 1 && hud.target == HudState::Hidden &&
        hud.update(40.33, false, false) == 0, "idle hides smoothly");
  check(hud.update(41, true, false) == 0 && hud.update(41.33, true, false) == 1 &&
        hud.update(42, true, false) == 1, "selected traffic wakes without restart");
  check(ic::Engine::radioEntry("**{FFFFFF}[CH: TAC 14, S: 2] Pat Smith: E11 disponible"), "radio prefix");
  check(!ic::Engine::radioEntry("Other player: [CH: TAC 14, S: 2] Pat Smith: E11 disponible"),
        "embedded radio marker in chat");
  check(hud.hover(true, true, 30, 490) && hud.hover(true, false, 30, 490),
        "a stationary pointer does not start a collapse cycle");
  check(!hud.hover(true, false, 30, 480) && !hud.hover(true, true, 30, 480) &&
        hud.hover(true, true, 30, 470), "collapse does not steal hover as it slides");
  ic::Inbox inbox;
  const S repeated = "**[CH: TAC 14, S: 2] Pat Smith: Truck 11 ventilacion completada";
  check(inbox.drain().empty(), "no startup replay");
  for (int n = 0; n < 140; ++n)
    inbox.add({repeated, "chat"});
  auto batch = inbox.drain();
  check(batch.size() == 140 && inbox.drain().empty(), "exactly one drain per entry");
  for (int n = 0; n < 256; ++n)
    check(inbox.add({repeated, "chat"}), "capture queue capacity");
  check(!inbox.add({repeated, "chat"}) && inbox.drain().size() == 256,
        "capture overflow is bounded");
  check(engine.statusIntent("Engine 11 disponible") == std::make_pair(S("E11"), S("AVI")),
        "available");
  check(engine.statusIntent("E11 en ronda m\xc3\xb3vil") == std::make_pair(S("E11"), S("AVI")),
        "mobile patrol");
  check(engine.statusIntent("Engine 211 en camino") == std::make_pair(S("E211"), S("RAD")),
        "responding");
  check(engine.statusIntent("Rescue 11 trasladando al hospital") ==
        std::make_pair(S("RA11"), S("TRN")), "transporting");
  for (const S text : {"Engine 11 disponible?", "Engine 11 no esta disponible?",
                       "Engine 11 dirijase al lugar", "Avise cuando E11 este en retorno",
                       "Engine 11 y Truck 11 en escena", "Truck 11 estaba en escena"})
    check(engine.statusIntent(text).first.empty(), text);
  check(engine.statusIntent("Engine 11 no esta disponible") ==
        std::make_pair(S("E11"), S("OOS")), "explicit unavailability");
  for (const auto &[text, unit, status] : std::vector<std::tuple<S, S, S>>{
           {"Truck 11 asignacion confirmada", "T11", "DSP"},
           {"Fast Response 11 ya en escena", "FR11", "ONS"},
           {"Rescue 811 ya en hospital", "RA811", "HSP"},
           {"Battalion Chief 2 nuevamente en cuartel", "BC2", "QTR"},
           {"Ambulance 211 inoperativa", "RA211", "OOS"},
       })
    check(engine.statusIntent(text) == std::make_pair(unit, status), text);
  for (const S text : {"E11 regresando a estacion", "RA11 arribando al hospital",
                       "E11 no en escena", "Se solicita E11 en escena",
                       "E11 disponible, T11 en escena", "E11 disponible y en escena"})
    check(engine.statusIntent(text).first.empty(), text);
  check(dispatch_radio::oneLine("  Metro\r\n a\t Engine 11  ") == "Metro a Engine 11",
        "single line sanitization");
  for (const auto &message : batch) {
    auto entry = engine.radioLine(message.raw);
    check(engine.parse(entry.payload, 6, false, entry.channel).events ==
          std::vector<S>{"vent_complete"}, "TAC 14 slot 2");
    check(engine.parse(entry.payload, 5, false, entry.channel).events.empty(),
          "switch to TAC 12");
  }
  for (S payload : {"todavia no termina la ventilacion", "preparando ventilacion"})
    check(engine.parse("Truck 11 " + payload, 6, false, 6).events.empty(), payload);
  check(engine.parse("Truck 11 solicita ventilacion", 6, false, 6).events ==
        std::vector<S>{"vent_requested"}, "ventilation request");
  check(engine.parse("Truck 11 ventilando", 6, false, 6).events ==
        std::vector<S>{"ventilation"}, "ventilation underway");
  check(engine.parse("Metro, Engine 211 y Truck 11 en escena").to.empty(),
        "multi-unit report is not a direct address");
  for (const auto &ch : load("channels").at("channels").get<std::vector<J>>()) {
    const int channel = ch.at("id");
    for (int slot = 1; slot <= 7; ++slot) {
      S raw = "**{FFFFFF}[CH: " + ch.at("name").get<S>() + ", S: " +
              std::to_string(slot) + "] Disponible Engine 11: Engine-211 disponible";
      auto entry = engine.radioLine(raw);
      auto result = engine.parse(entry.payload, channel, false, entry.channel);
      check(entry.channel == channel && entry.slot == slot &&
            entry.character == "Disponible Engine 11" && result.from == "E211" &&
            result.events == std::vector<S>{"available"}, raw);
    }
  }
  for (S phrase : {"no esta disponible", "esta disponible?", "available",
                   "solicita confirmar disponibilidad", "."}) {
    auto result = engine.parse("Engine 211 " + phrase, 1, false, 1);
    check(std::find(result.events.begin(), result.events.end(), "available") ==
          result.events.end(), phrase);
  }
  for (S address : {"Battalion 2, Engine 211", "Battalion 2 de Engine 211",
                    "Engine 211 para Battalion 2", "Battalion 2, aqui Engine 211",
                    "BC2 de E211"}) {
    auto result = engine.parse(address + ", me copias?", 6, false, 6);
    check(result.from == "E211" && result.to == "BC2" &&
          result.events == std::vector<S>{"do_you_copy_tactical"}, address + " " + result.from + " > " + result.to + " " + result.reason + " " + result.keywords);
  }
  for (S report : {"Engine 211 fuego bajo control", "Engine 211 incendio controlado",
                   "Engine 211 tenemos el fuego controlado", "Fuego controlado por Engine 211",
                   "Engine 211 conseguimos controlar el incendio",
                   "Metro, Engine 211 informa que el incendio esta bajo control"}) {
    auto result = engine.parse(report, 6, false, 6);
    check(result.from == "E211" && result.tactical &&
          result.events == std::vector<S>{"fire_under_control"}, report + " " + result.keywords);
  }
  for (S report : {"Truck 11, recibido", "Engine 11, entendido", "Engine 211, afirmativo"}) {
    auto result = engine.parse(report, 6, false, 6);
    check(result.events == std::vector<S>{"copy_tactical"}, report);
  }
  for (S report : {"Truck 11 escala", "Engine 211 fuego", "Engine 211 agua",
                   "Truck 11 solicitamos que la ventilacion quede terminada",
                   "Engine 211 no tenemos el incendio controlado",
                   "Engine 211 tenemos el incendio controlado?",
                   "T11 operaciones suspendidas y operaciones reanudadas"})
    check(engine.parse(report, 6, false, 6).events.empty(), report);
  const std::vector<std::pair<S, S>> addedTactical{
      {"BC2 de E211, me recibes bien?", "do_you_copy_tactical"},
      {"Engine 211 para Truck 11, adelante", "go_ahead_tactical"},
      {"E211 prosigue", "go_ahead_tactical"},
      {"Battalion 2 aguarda", "standby_tactical"},
      {"Truck 11, espera", "standby_tactical"},
      {"T11, la escalera aerea la estamos extendiendo", "aerial_deploying"},
      {"Desplegando la escala, Truck 11", "aerial_deploying"},
      {"BC2 pendiente de autorizacion", "pending_clearance"},
  };
  for (int tac : {5, 6, 7})
    for (const auto &[report, event] : addedTactical) {
      auto result = engine.parse(report, tac, false, tac);
      check(result.tactical && result.events == std::vector<S>{event}, report);
      check(engine.parse(report, tac == 5 ? 6 : 5, false, tac).events.empty(),
            "new tactical clip rejected on a different TAC");
    }
  for (const auto &[unit, aliases] : units.items()) {
    S fullName = std::regex_replace(aliases.at(1).get<S>(), ic::R(R"(\\s\*)"), " ");
    for (const S &alias : {unit, fullName}) {
      auto result = engine.parse(alias + " me copias?", 6, false, 6);
      check(result.from == unit &&
            result.events == std::vector<S>{"do_you_copy_tactical"},
            alias + " tactical identification");
    }
  }
  for (S report : {"Truck 11 escalera desplegada", "T11 solicitamos desplegar la escalera",
                   "T11 no estamos desplegando la escalera", "BC2 no aguarda",
                   "BC2 aguarda?", "E211 no me copias?"})
    check(engine.parse(report, 6, false, 6).events.empty(), report);
  check(engine.parse("T11 esperamos en zona de espera", 6, false, 6).events ==
        std::vector<S>{"staging"}, "staging does not become a stand-by order");
  for (int source : {1, 2}) {
    check(engine.parse("BC2 de E211, me recibes?", 6, false, source).events ==
          std::vector<S>{"do_you_copy"}, "dispatch reception check");
    check(engine.parse("Engine 211 para Truck 11, adelante", 6, false, source).events ==
          std::vector<S>{"go_ahead"}, "dispatch go-ahead");
    check(engine.parse("Rescue 611 trasladando", 6, false, source).events ==
          std::vector<S>{"transporting"}, "dispatch transport");
    check(engine.parse("Truck 11 recibido", 6, false, source).events ==
          std::vector<S>{"roger"}, "dispatch acknowledgment");
  }
  for (S unit : {"RA611", "RA-611", "RA 611", "Rescue611", "Rescue 611", "Ambulancia 611"}) {
    auto result = engine.parse(unit + " repostando", 7);
    check(result.from == "RA611" && result.events == std::vector<S>{"refueling"}, unit);
  }
  auto direct = engine.parse("BC2, RA-611, me copias?");
  check(direct.from == "RA611" && direct.to == "BC2" &&
        direct.events == std::vector<S>{"do_you_copy"}, "recipient first " + direct.reason);
  auto explicitCall = engine.parse("Rescue611 de T11, recibido");
  check(explicitCall.from == "T11" && explicitCall.to == "RA611" &&
        !explicitCall.events.empty(), "explicit sender");
  auto request = engine.parse("BC2 de RA611, necesitamos otra ambulancia");
  check(request.events == std::vector<S>{"request_rescue"}, "Spanish request " + request.reason);
  for (S line : {"RA611 en el hangar?", "RA611 no estamos en escena", "TAC 14",
                 "DISPATCH RA611", "E11 ready for calls", "RA611 loud clear",
                 "BC2 staffing company", "T11 staging", "T11 fire knocked down",
                 "E211 police responding", "RA611 GSW"})
    check(engine.parse(line).events.empty(), line);
  auto general = engine.parse("RA611 libre por radio", 7, false, 1);
  check(!general.tactical && general.events == std::vector<S>{"available_radio"}, "general routing");
  S tactical = "BC2 de E11, agua sobre el fuego";
  check(engine.parse(tactical, 6, true).reason == "tactical source unverified", "unknown source");
  check(engine.parse(tactical, 6, true, 1).events.empty(), "dispatch source");
  check(engine.parse(tactical, 5, true, 6).reason == "tactical channel mismatch", "other TAC");
  check(engine.parse("TAC 14 " + tactical, 6, true).events.empty(), "channel mentioned in content");
  int route = 0;
  S extracted = engine.filter("TEST-FIXTURE " + tactical, 0, 6, false, false, nullptr, &route);
  auto result = engine.parse(extracted, 6, true, route);
  check(result.tactical && result.channel == 6 && result.from == "E11" &&
        result.to == "BC2" && result.events == std::vector<S>{"water_on_fire"}, "verified tactical");
  auto reply = engine.parse("E11 de T11, recibido", 6, false, 6);
  check(reply.tactical && reply.events == std::vector<S>{"copy_tactical"}, "tactical reply");
  config["chat"][0]["channel"] = 8;
  try {
    ic::Engine invalid(units, config);
    check(false, "invalid channel accepted");
  } catch (const std::invalid_argument &) {
  }
  using namespace dispatch_radio;
  check(classify("Fire", "", "/r", "/r2") == "/r", "fire command");
  check(classify("EMS", "", "/r", "/r2") == "/r2", "EMS command");
  check(classify("Rescue", "", "/r", "/r2") == "/r", "rescue primary channel");
  check(classify("Fire", "manual", "/r", "/r2").empty(), "manual override");
  check(classify("Fire", "r2", "/r", "/r2") == "/r2", "manual mapping");
  check(command("r2 /other").empty(), "invalid command");
  SendWindow window;
  check(window.permits("/r fire", 1000), "initial send");
  window.sent("/r fire", 1000);
  check(!window.permits("/r fire", 2000) && !window.permits("/r2 med", 1500) &&
        window.permits("/r2 med", 1800) && window.permits("/r fire", 4500),
        "duplicate and throttle window");
  check(radio_sequence::fragments("RA611", "BC2", {"copy_tactical"}) ==
        std::vector<S>{"id_BC2", "id_RA611", "copy_tactical"}, "fragment order");
  std::mt19937 rng(19);
  int previous = -1;
  std::set<int> chosen;
  for (int i = 0; i < 200; ++i) {
    const int next = radio_sequence::variant(rng, 10, previous);
    check(next >= 0 && next < 10 && next != previous, "variant repetition");
    chosen.insert(next);
    previous = next;
  }
  check(chosen.size() == 10, "variant coverage");
  int repeats = 0;
  S voice = "am_eric";
  for (int i = 0; i < 200; ++i) {
    S next = radio_sequence::voice(rng, {"am_eric", "am_liam"}, voice);
    check(next == "am_eric" || next == "am_liam", "unexpected tactical voice");
    repeats += next == voice;
    voice = next;
  }
  check(repeats > 0 && repeats < 95, "tactical voice randomization");
  std::cout << "PASS RA611, recognition, routing, dispatch controls and randomized audio sequencing\n";
}
