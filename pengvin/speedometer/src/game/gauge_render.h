#pragma once
#include <cstdint>

#include "core/gauge.h"
#include "game/win64.h"

// Paints the gauge inside a game shape widget. The widget gets its own copy of the shape
// vtable with the render entry replaced, so no other widget is affected.

struct RenderFns {
  void (PG_WIN64 *widgetRender)(void* widget, void* node);
  std::uint8_t (PG_WIN64 *nodeValid)(void* node);
  void (PG_WIN64 *reserveBytes)(void* vec, std::uint64_t capacity);
  void (PG_WIN64 *growFills)(void* vec, void* same, std::uint64_t count);
  void (PG_WIN64 *growStrokes)(void* vec, void* same, std::uint64_t count);
  void (PG_WIN64 *setNodePath)(void* node, void* path);
  std::uintptr_t shapeAllocator = 0;  // address of the allocator pointer
  std::uintptr_t pathVtable = 0;
};

// Before the first widget is adopted. False if the vtable cannot be copied or is not the
// expected one.
bool gaugeRenderInit(const RenderFns& fns, std::uintptr_t shapeVtable,
                     std::uintptr_t expectedRender);

// Makes a fresh shape widget paint the gauge.
bool gaugeRenderAdopt(std::uintptr_t widget);

// What to paint from the next repaint on. Any thread.
void gaugeRenderSet(const gauge::Look& look);

// Times the game asked for a repaint and got one. Any thread.
std::uint32_t gaugeRenderCount();

// A path object holding the drawing, made from the game's own allocations; null if that
// failed. The node takes ownership.
void* makeGamePath(const Drawing& drawing);
