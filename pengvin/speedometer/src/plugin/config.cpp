#include "plugin/config.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <string>
#include <system_error>
#include <vector>

namespace {

constexpr const char* kSection = "Speedometer";

std::string lowerNoSpace(const std::string& in) {
  std::string s;
  for (unsigned char c : in)
    if (!std::isspace(c)) s += static_cast<char>(std::tolower(c));
  return s;
}

std::string trim(const std::string& in) {
  std::size_t a = 0, b = in.size();
  while (a < b && std::isspace(static_cast<unsigned char>(in[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(in[b - 1]))) --b;
  return in.substr(a, b - a);
}

struct Entry {
  std::string raw;
  bool header = false;
  std::string section;  // only for header lines
  std::string key;      // lower-case, spaces removed; empty for non key=value lines
  std::string value;
};

std::vector<Entry> parse(const std::filesystem::path& ini) {
  std::vector<Entry> out;
  std::ifstream f(ini, std::ios::binary);
  if (!f) return out;
  std::string line;
  std::string section;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    Entry e;
    e.raw = line;
    std::string t = trim(line);
    if (!t.empty() && t[0] != ';' && t[0] != '#') {
      if (t.front() == '[' && t.back() == ']') {
        section = lowerNoSpace(t.substr(1, t.size() - 2));
        e.header = true;
        e.section = section;
      } else {
        const auto eq = t.find('=');
        if (eq != std::string::npos) {
          e.key = lowerNoSpace(t.substr(0, eq));
          e.value = lowerNoSpace(t.substr(eq + 1));
        }
      }
    }
    out.push_back(std::move(e));
  }
  return out;
}

// `missing` (or "" if absent) — value lower-cased and without spaces.
std::string read(const std::filesystem::path& ini, const std::string& key,
                 const std::string& missing = "") {
  const std::string want = lowerNoSpace(key);
  for (const Entry& e : parse(ini))
    if (e.key == want) return e.value;
  return missing;
}

bool isOneOf(const std::string& s, std::initializer_list<const char*> words) {
  return std::any_of(words.begin(), words.end(), [&](const char* w) { return s == w; });
}

bool readSwitch(const std::filesystem::path& ini, const char* key, bool normal) {
  const std::string s = read(ini, key);
  if (isOneOf(s, {"1", "on", "yes", "true"})) return true;
  if (isOneOf(s, {"0", "off", "no", "false"})) return false;
  return normal;
}

int readInt(const std::filesystem::path& ini, const char* key, int normal) {
  const std::string s = read(ini, key);
  if (s.empty()) return normal;
  try {
    std::size_t used = 0;
    const int v = std::stoi(s, &used);
    return used == s.size() ? v : normal;
  } catch (...) {
    return normal;
  }
}

// Sets `key` in the [Speedometer] section: rewrites the line when present, else appends it
// after the section's last line (or at the end of the file).
void writeValue(const std::filesystem::path& ini, const std::string& key,
                const std::string& value) {
  std::vector<Entry> entries = parse(ini);
  const std::string want = lowerNoSpace(key);
  const std::string sec = lowerNoSpace(kSection);
  std::size_t secStart = entries.size();
  for (std::size_t i = 0; i < entries.size(); ++i)
    if (entries[i].header && entries[i].section == sec) {
      secStart = i;
      break;
    }
  const std::string line = key + "=" + value;
  if (secStart == entries.size()) {
    if (!entries.empty()) entries.push_back(Entry{"", false, "", "", ""});
    entries.push_back(Entry{"[" + std::string(kSection) + "]", true, sec, "", ""});
    entries.push_back(Entry{line, false, "", want, value});
  } else {
    std::size_t secEnd = secStart + 1;
    while (secEnd < entries.size() && !entries[secEnd].header) ++secEnd;
    std::size_t at = secEnd;
    for (std::size_t i = secStart + 1; i < secEnd; ++i)
      if (entries[i].key == want) {
        entries[i].raw = line;
        at = entries.size();
        break;
      }
    if (at != entries.size())
      entries.insert(entries.begin() + static_cast<std::ptrdiff_t>(secEnd),
                     Entry{line, false, "", want, value});
  }
  std::ofstream f(ini, std::ios::binary | std::ios::trunc);
  if (!f) return;
  for (const Entry& e : entries) f << e.raw << "\r\n";
}

void addMissing(const std::filesystem::path& ini, bool withUnits) {
  struct Key { const char* name; const char* value; };
  const Key keys[] = {{"Units", "mph"}, {"LimitPopup", "dynamic"}, {"Simple", "0"}, {"UpdateRate", "instant"}};
  for (const Key& k : keys) {
    if (!withUnits && std::string(k.name) == "Units") continue;
    if (read(ini, k.name, "?") == "?") writeValue(ini, k.name, k.value);
  }
}

}  // namespace

void writeDefaultConfig(const std::filesystem::path& ini, bool withUnits) {
  std::error_code ec;
  const bool exists = std::filesystem::exists(ini, ec);
  if (ec) return;
  if (exists) return addMissing(ini, withUnits);
  std::filesystem::create_directories(ini.parent_path(), ec);
  std::ofstream f(ini, std::ios::binary);
  f << "; Speedometer settings. Saving this file changes them while you play.\r\n"
       "[Speedometer]\r\n"
    << (withUnits ? "; mph or kmh\r\nUnits=mph\r\n" : "")
    << "; The speed limit sign: dynamic = slides out near the limit, always, or off.\r\n"
       "; The version without the sign ignores this.\r\n"
       "LimitPopup=dynamic\r\n"
       "; 1 = only the speed as text, without the ring and the sign.\r\n"
       "Simple=0\r\n"
       "; How often the speed changes: instant, 1s or 2s.\r\n"
       "UpdateRate=instant\r\n"
       "; Distance from the right and bottom edges of the minimap, in the game's own UI units\r\n"
       "; (0 to 4000). -1 is the normal place.\r\n"
       "MarginRight=-1\r\n"
       "MarginBottom=-1\r\n";
}

Settings loadConfig(const std::filesystem::path& ini) {
  auto margin = [&](const char* key) { return std::clamp(readInt(ini, key, -1), -1, 4000); };
  Settings s;
  s.margins = {margin("MarginRight"), margin("MarginBottom")};
  if (isOneOf(read(ini, "Units"), {"kmh", "km/h", "kph"})) s.units = Units::kmh;
  // Before 0.6.0 this was a switch, which is still understood.
  if (read(ini, "LimitPopup") == "always") s.limitShow = LimitShow::always;
  else if (!readSwitch(ini, "LimitPopup", true)) s.limitShow = LimitShow::off;
  s.simple = readSwitch(ini, "Simple", s.simple);
  const std::string rate = read(ini, "UpdateRate");
  if (isOneOf(rate, {"1s", "1"})) s.updateMs = 1000;
  if (isOneOf(rate, {"2s", "2"})) s.updateMs = 2000;
  return s;
}

void saveConfig(const std::filesystem::path& ini, const Settings& s) {
  writeValue(ini, "Units", s.units == Units::kmh ? "kmh" : "mph");
  writeValue(ini, "LimitPopup", s.limitShow == LimitShow::always ? "always"
                            : s.limitShow == LimitShow::off  ? "off"
                                                             : "dynamic");
  writeValue(ini, "Simple", s.simple ? "1" : "0");
  writeValue(ini, "UpdateRate", !s.updateMs ? "instant" : s.updateMs == 1000 ? "1s" : "2s");
}
