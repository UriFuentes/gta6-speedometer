#include "game/safe_mem.h"

#include <pengvin_mod.hpp>

bool safeRead(void* dst, std::uintptr_t src, std::size_t n) {
  if (!pengvin::host || !pengvin::host->memory.read) return false;
  return pengvin::host->memory.read(src, static_cast<std::uint8_t*>(dst), n);
}

bool safeWrite(std::uintptr_t dst, const void* src, std::size_t n) {
  if (!pengvin::host || !pengvin::host->memory.write) return false;
  return pengvin::host->memory.write(dst, static_cast<const std::uint8_t*>(src), n);
}
