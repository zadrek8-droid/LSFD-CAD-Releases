#pragma once
#include <map>
#include <regex>
#include <set>
namespace ic {
using R = std::regex;
using It = std::sregex_iterator;
struct Result {
  S from, to;
  std::vector<S> events;
  bool urgent = false, tactical = false;
  S reason, normalized, keywords, aliases;
  int channel = 0, score = 0;
};
inline S clean(S line) {
  static const R color("\\{[a-fA-F0-9]{6}(?:[a-fA-F0-9]{2})?\\}");
  return std::regex_replace(line, color, "");
}
struct RadioLine {
  S character, payload;
  int channel = 0, slot = 0;
};
inline S normalize(S s) {
  S o;
  for (size_t i = 0; i < s.size(); i++) {
    unsigned char c = s[i];
    if ((c == 195 || c == 194) && i + 1 < s.size() &&
        (static_cast<unsigned char>(s[i + 1]) & 0xc0) == 0x80)
      c = 128 + (c - 194) * 64 + (s[++i] & 63);
    if (c == 191)
      c = '?';
    if (c >= 192)
      c |= 32;
    if (c >= 224 && c <= 229)
      c = 'a';
    if (c >= 232 && c <= 235)
      c = 'e';
    if (c >= 236 && c <= 239)
      c = 'i';
    if (c >= 242 && c <= 246)
      c = 'o';
    if (c >= 249 && c <= 252)
      c = 'u';
    if (c == 241)
      c = 'n';
    if (c < 128 && isalnum(c))
      o += char(tolower(c));
    else if (!o.empty() && o.back() != ' ')
      o += ' ';
  }
  if (!o.empty() && o.back() == ' ')
    o.pop_back();
  return o;
}
struct Engine {
  struct Rule {
    J data;
    R re;
    std::vector<R> concepts;
  };
  std::vector<Rule> rules, filters;
  std::vector<std::pair<S, R>> names;
  std::vector<std::pair<R, S>> aliases;
  R preNeg;
  R englishTerms;
  std::vector<std::pair<R, S>> unitAliases;
  R neg, ask, explicitAsk, exclude, uncertain, order;
  J settings, channels;
  static R rx(S s) { return R("\\b(?:" + s + ")\\b"); }
  R statusAmbiguous, statusNegated;
  std::vector<std::pair<S, R>> statusPatterns;

  std::pair<S, S> statusIntent(const S &raw) const {
    if (raw.find('?') != S::npos || raw.find("\xc2\xbf") != S::npos)
      return {};
    const S line = normalize(clean(raw));
    if (std::regex_search(line, statusAmbiguous))
      return {};
    S unit, statement;
    for (const auto &[id, pattern] : names) {
      for (It it(line.begin(), line.end(), pattern), end; it != end; ++it) {
        if (id == "METRO")
          continue;
        if (!unit.empty() && id != unit)
          return {};
        if (unit.empty() || it->position() == 0) {
          unit = id;
          statement = line;
          statement.replace(it->position(), it->length(), " ");
          statement = normalize(statement);
        }
      }
    }
    if (unit.empty())
      return {};
    const bool negated = std::regex_search(statement, statusNegated);
    S match;
    for (const auto &[code, pattern] : statusPatterns) {
      if ((!negated || code == "OOS") && std::regex_match(statement, pattern)) {
        if (!match.empty())
          return {};
        match = code;
      }
    }
    return match.empty() ? std::pair<S, S>{} : std::make_pair(unit, match);
  }

  Engine(J units, J cfg, J mapping = J::object())
      : settings(cfg), channels(mapping),
        englishTerms(cfg.value("englishTerms", "(?!)"), R::icase) {
    if (cfg.contains("statusReport")) {
      const auto &report = cfg.at("statusReport");
      statusAmbiguous = R(report.at("ambiguous").get<S>());
      statusNegated = R(report.at("negated").get<S>());
      for (const auto &[code, pattern] : report.at("patterns").items())
        statusPatterns.emplace_back(code, R(pattern.get<S>()));
    }
    for (auto &[k, v] : units.items())
      for (auto &p : v)
        names.emplace_back(k, rx(p));
    for (auto &[k, v] : cfg.at("aliases").items())
      aliases.emplace_back(rx(k), v.get<S>());
    for (auto &v : cfg.at("rules")) {
      S p = v.at("pattern");
      rules.push_back({v, rx(p)});
      if (v.contains("concepts"))
        for (auto &term : v.at("concepts"))
          rules.back().concepts.push_back(rx(term));
    }
    preNeg = rx(cfg.value("preNegation", "(?!)"));
    for (auto &[pattern, replacement] : settings.at("unitAliases").items())
      unitAliases.emplace_back(rx(pattern), replacement.get<S>());
    for (auto &f : cfg.at("chat")) {
      const int source = f.value("channel", 0);
      R pattern(f.at("pattern").get<S>(), R::icase);
      if (source < 0 || source > 7 || pattern.mark_count() != 1)
        throw std::invalid_argument("chat filter requires one capture and valid channel");
      filters.push_back({f, std::move(pattern)});
    }
    ask = rx(cfg.at("request"));
    explicitAsk = rx(cfg.at("explicit"));
    neg = rx(cfg.at("negations"));
    exclude = R(cfg.at("exclude").get<S>(), R::icase);
    uncertain = rx(cfg.at("uncertain"));
    order = rx(cfg.at("order"));
  }
  static bool has(const J &a, const S &k) {
    return std::find(a.begin(), a.end(), k) != a.end();
  }
  static bool radioEntry(const S &raw) {
    static const R marker(R"(^\s*(?:\*\*\s*)?\[\s*CH\s*:)", R::icase);
    return std::regex_search(clean(raw), marker);
  }
  RadioLine radioLine(const S &raw) const {
    static const R header(R"(\[\s*CH\s*:\s*([^,\]]+)\s*,\s*S\s*:\s*([1-7])\s*\])", R::icase);
    const S text = clean(raw);
    std::smatch match;
    if (!std::regex_search(text, match, header))
      return {};
    RadioLine line{{}, {}, 0, match[2].str()[0] - '0'};
    S body = match.suffix();
    const auto colon = body.find(':');
    const auto start = body.find_first_not_of(" \t\r\n");
    if (colon != S::npos && start < colon) {
      const auto end = body.find_last_not_of(" \t\r\n", colon - 1);
      line.character = body.substr(start, end - start + 1);
      auto payload = body.find_first_not_of(" \t\r\n", colon + 1);
      if (payload != S::npos)
        line.payload = body.substr(payload);
    }
    const S label = normalize(match[1]);
    if (channels.contains("channels"))
      for (const auto &entry : channels.at("channels"))
        if (normalize(entry.at("name")) == label)
          line.channel = entry.at("id");
    return line;
  }
  S filter(S raw, unsigned color, int channel, bool all = false,
           bool any = false, S *why = nullptr, int *route = nullptr) {
    auto reject = [&](S reason) -> S {
      if (why)
        *why = reason;
      return {};
    };
    auto radio = radioLine(raw);
    if (radio.slot) {
      if (route)
        *route = radio.channel;
      return radio.channel ? radio.payload : reject("unknown CH");
    }
    if (std::regex_search(raw, exclude))
      return reject("excluded");
    S payload;
    int source = 0;
    bool matched = false;
    if (route)
      *route = 0;
    for (auto &f : filters) {
      auto &d = f.data;
      std::smatch m;
      if (d.contains("color") && d["color"] != color)
        continue;
      if (d.contains("prefix") && raw.rfind(d.at("prefix").get<S>(), 0) != 0)
        continue;
      if (std::regex_match(raw, m, f.re) && m.size() > 1) {
        int target = d.value("channel", 0);
        if (matched && (target != source || payload != m[1]))
          return reject("ambiguous chat format");
        payload = m[1];
        source = target;
        matched = true;
      }
    }
    if (matched) {
      if (route)
        *route = source;
      return payload;
    }
    if (all)
      return raw;
    return reject("IC filter");
  }
  Result parse(S raw, int channel = 1, bool any = false, int source = 0) {
    Result out;
    out.normalized = normalize(raw);
    auto reject = [&](S msg) {
      out.reason = msg;
      out.events.clear();
      return out;
    };
    if (std::regex_search(raw, exclude))
      return reject("excluded");
    bool question = raw.find('?') != S::npos || raw.find("\xc2\xbf") != S::npos;
    S s = out.normalized;
    if (s.empty())
      return reject("empty");
    const bool tacticalSource = source >= 5 && source <= 7;
    for (auto &[pat, value] : unitAliases)
      s = std::regex_replace(s, pat, value);
    std::map<int, std::pair<int, S>> found;
    for (auto &[name, re] : names)
      for (It i(s.begin(), s.end(), re), e; i != e; ++i) {
        auto &m = found[i->position()];
        if (i->length() > m.first)
          m = {int(i->length()), name};
      }
    if (found.empty())
      return reject("unit");
    std::map<int, std::pair<int, S>> unique;
    std::set<S> ids;
    int stop = -1;
    for (auto &[pos, v] : found) {
      if (pos < stop)
        continue;
      stop = pos + v.first;
      if (ids.insert(v.second).second)
        unique[pos] = v;
    }
    for (const auto &[pos, unit] : unique)
      out.aliases += s.substr(pos, unit.first) + " | ";
    auto a = unique.begin();
    out.from = a->second.second;
    if (unique.size() == 2) {
      auto b = std::next(a);
      S between = s.substr(a->first + a->second.first,
                           b->first - a->first - a->second.first);
      if (between == " de " || between == " aqui " || between == " ") {
        out.to = out.from;
        out.from = b->second.second;
      } else if (between == " para " || between == " a ") {
        out.to = b->second.second;
      } else {
        return reject("multiple units without address");
      }
      s.replace(a->first + a->second.first, between.size(), between.size(), ' ');
    } else if (unique.size() > 2) {
      return reject("multiple units without address");
    }
    for (auto &[pos, v] : found)
      s.replace(pos, v.first, v.first, ' ');
    s = normalize(s);
    // Channel labels and English operational terms must not trigger a voice
    // event. Keep unit names as aliases, then remove English-only vocabulary.
    s = normalize(std::regex_replace(s, englishTerms, " "));
    if (std::regex_search(s, preNeg))
      return reject("negation");
    static const R receptionQuestion = rx("(?:me )?(?:copias|recibes|escuchas)");
    static const R tacticalReceptionQuestion = rx(
        "(?:(?:me|nos) )?(?:copias|recibes|escuchas)(?: bien| claro| por radio)?");
    if (question && !std::regex_match(s, tacticalSource ? tacticalReceptionQuestion
                                                      : receptionQuestion))
      return reject("question");
    for (auto &[pat, replacement] : aliases)
      if (std::regex_search(s, pat))
        s = normalize(std::regex_replace(s, pat, replacement));
    if (s.empty())
      return reject("no content");
    bool request = std::regex_search(s, ask),
         explicitRequest = std::regex_search(s, explicitAsk);
    const bool ventilationRequest = request && std::regex_search(s, rx("ventilacion"));
    const bool ventilationPending = std::regex_search(s, rx("prepar(?:ando|amos) ventilacion|ventilacion en preparacion"));
    // In tactical reports "mando" is a noun, even though the shared
    // request vocabulary also recognizes it as a form of "mandar".
    static const R commandNoun = rx("mando");
    const bool tacticalRequest = tacticalSource && explicitRequest &&
        std::regex_search(std::regex_replace(s, commandNoun, " "), explicitAsk);
    const bool planned = tacticalSource && std::regex_search(
        s, rx("vamos a|voy a|hay que|por iniciar|a punto de|pendiente de iniciar"));
    struct Hit {
      int pos, len, priority;
      const J *r;
    };
    std::vector<Hit> hits;
    struct ConceptHit {
      int pos;
      const J *rule;
      S keywords;
    };
    std::vector<ConceptHit> contextual;
    bool restricted = false;
    for (auto &rule : rules) {
      auto &d = rule.data;
      const S event = d.at("event");
      const bool tacticalRule = d.value("category", "") == "FIRE_TAC";
      if (tacticalSource && d.value("rejectRequest", false) &&
          (tacticalRequest || planned))
        continue;
      if ((event == "available" || event == "available_radio") &&
          (request || std::regex_search(s, rx("confirmar|confirmacion|confirma"))))
        continue;
      if ((ventilationRequest || ventilationPending) && event == "vent_complete")
        continue;
      if (ventilationPending && (event == "vent_ready" || event == "vent_horizontal" ||
                                 event == "vent_vertical" || event == "vent_mechanical"))
        continue;
      if (ventilationRequest && event == "ventilation")
        continue;
      if (d.value("tacticalOnly", false) && !tacticalSource)
        continue;
      if (d.value("generalOnly", false) && tacticalSource)
        continue;
      if (d.value("requiresTacticalAddress", false) &&
          (!tacticalSource || out.to.empty() || out.to == "METRO" || out.from == "METRO"))
        continue;
      if (d.contains("excludeContext") && std::regex_search(s, rx(d.at("excludeContext"))))
        continue;
      if (tacticalSource && d.contains("excludeTacticalContext") &&
          std::regex_search(s, rx(d.at("excludeTacticalContext"))))
        continue;
      if (d.contains("requires") &&
          !(d["requires"] == "explicit" ? explicitRequest : request) &&
          (!d.contains("implicit") || !std::regex_search(s, rx(d["implicit"]))))
        continue;
      if (d.contains("units") && !has(d["units"], out.from)) {
        if (std::regex_search(s, rule.re))
          restricted = true;
        continue;
      }
      if (!rule.concepts.empty() && (!tacticalRule || tacticalSource)) {
        int first = int(s.size()), end = 0;
        bool matches = true;
        S evidence;
        for (auto &term : rule.concepts) {
          std::smatch m;
          if (!std::regex_search(s, m, term)) {
            matches = false;
            break;
          }
          evidence += m.str() + " + ";
          first = std::min(first, int(m.position()));
          end = std::max(end, int(m.position() + m.length()));
        }
        if (matches && end - first <= d.value("span", 54))
          contextual.push_back({first, &d, std::move(evidence)});
      }
      for (It i(s.begin(), s.end(), rule.re), e; i != e; ++i)
        if (i->length() &&
            (!d.contains("acronyms") ||
             !std::regex_match(i->str(), rx(d.at("acronyms"))) ||
             std::regex_search(s, rx(d.at("acronymContext")))))
          hits.push_back({int(i->position()), int(i->length()),
                          d.value("priority", 10), &d});
    }
    std::sort(hits.begin(), hits.end(), [](auto &a, auto &b) {
      return a.priority != b.priority ? a.priority > b.priority : a.len > b.len;
    });
    std::map<int, const J *> ordered;
    std::set<S> seen, skip;
    std::vector<bool> used(s.size());
    S remaining = s;
    bool specific = false;
    for (auto &h : hits) {
      if (std::find(used.begin() + h.pos, used.begin() + h.pos + h.len, true) !=
          used.begin() + h.pos + h.len)
        continue;
      auto &r = *h.r;
      S k = r.at("event");
      if (k.rfind("request_", 0) == 0 && k != "request_resources")
        specific = true;
      std::fill(used.begin() + h.pos, used.begin() + h.pos + h.len, true);
      remaining.replace(h.pos, h.len, h.len, ' ');
      if (seen.insert(k).second) {
        ordered[h.pos] = &r;
        out.keywords += s.substr(h.pos, h.len) + " | ";
      }
    }
    bool assisted = false;
    for (auto &[pos, rule, evidence] : contextual) {
      S k = rule->at("event");
      if (!seen.insert(k).second)
        continue;
      if (k.rfind("request_", 0) == 0)
        specific = true;
      out.keywords += "[" + k + ": " + evidence + "] ";
      if (rule->contains("consumedNegation")) {
        // Negative search reports have a matching clip. Other negative
        // terms still veto an assertion.
        std::smatch phrase;
        if (std::regex_search(remaining, phrase, rx(rule->at("consumedNegation"))))
          remaining.replace(phrase.position(), phrase.length(), phrase.length(), ' ');
      }
      assisted = true;
      while (ordered.count(pos))
        ++pos;
      ordered[pos] = rule;
    }
    if (std::regex_search(remaining, uncertain) || std::regex_search(remaining, order))
      return reject("uncertain/order");
    if (std::regex_search(remaining, neg))
      return reject("negation");
    if (specific)
      skip.insert("request_resources");
    for (auto &[k, v] : settings.at("suppress").items())
      if (seen.count(k))
        for (auto &x : v)
          skip.insert(x.get<S>());
    for (auto &group : settings.at("conflicts")) {
      int matches = 0;
      for (auto &k : group)
        if (seen.count(k.get<S>()) && !skip.count(k.get<S>()))
          matches++;
      if (matches > 1)
        return reject("conflict");
    }
    out.channel = source;
    for (auto &[pos, rule] : ordered) {
      auto &d = *rule;
      S k = d.at("event");
      if (!skip.count(k) && d.value("category", "") == "FIRE_TAC")
        out.tactical = true;
    }
    if (out.tactical) {
      if (!tacticalSource)
        return reject("tactical source unverified");
      if (source != channel)
        return reject("tactical channel mismatch");
    }
    for (auto &[pos, rule] : ordered) {
      auto &d = *rule;
      S k = d.at("event");
      if (skip.count(k) ||
          (out.tactical && d.value("category", "") != "FIRE_TAC"))
        continue;
      if (out.from == "METRO" && has(settings.at("metroBlocked"), k))
        return reject("sender context");
      out.events.push_back(d.value("audio", k));
      out.urgent |= d.value("urgent", false);
    }
    if (!out.channel)
      out.channel = channel;
    if (out.events.empty())
      return reject(restricted ? "unit context" : "no intent");
    out.score = assisted ? 85 : 100;
    if (out.score < settings.value("threshold", 70))
      return reject("confidence");
    return out;
  }
};
} // namespace ic
