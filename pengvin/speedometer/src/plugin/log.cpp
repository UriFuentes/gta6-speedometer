#include "plugin/log.h"

#include <pengvin_mod.hpp>

#include <string>

// One line to the host's mod log (.pengvin/logs/<mod id>.log). Thread-safe in the host;
// never throws (a string allocation failure is the only risk, and the callers catch).
void logLine(std::string_view line) {
  if (!pengvin::host) return;
  std::string s(line);
  pengvin::log(s.c_str());
}
