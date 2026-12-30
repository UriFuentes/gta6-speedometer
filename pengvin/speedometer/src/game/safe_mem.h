#pragma once
#include <cstddef>
#include <cstdint>
#include <type_traits>

// Fault-guarded copies: false (and nothing useful in dst) instead of a crash on a bad address.
// Backed by PengVIn's host memory API (pengvin_mod.h, memory.read / memory.write).
bool safeRead(void* dst, std::uintptr_t src, std::size_t n);
bool safeWrite(std::uintptr_t dst, const void* src, std::size_t n);

template <class T>
bool readAt(std::uintptr_t addr, T& out) {
  static_assert(std::is_trivially_copyable_v<T>);
  if (addr < 0x10000) return false;
  return safeRead(&out, addr, sizeof(T));
}

template <class T>
bool writeAt(std::uintptr_t addr, const T& v) {
  static_assert(std::is_trivially_copyable_v<T>);
  if (addr < 0x10000) return false;
  return safeWrite(addr, &v, sizeof(T));
}
