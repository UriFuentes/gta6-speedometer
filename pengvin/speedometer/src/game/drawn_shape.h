#pragma once
#include <cstdint>

#include "core/shape_path.h"

// Shape widgets that paint any drawing, for the phone app. Each has its own copy of the shape
// vtable, so no other widget is affected, and says when the game has destroyed it.

// After gaugeRenderInit(), whose game functions this uses. False if the vtable cannot be copied or
// is not the expected one.
bool drawnShapeInit(std::uintptr_t shapeVtable, std::uintptr_t expectedRender,
                    std::uintptr_t expectedDestroy);
// Takes over a fresh shape widget. Its id, never used twice, or 0 if that failed.
std::uint64_t drawnShapeAdopt(std::uintptr_t widget);
// What to paint from the next repaint on.
void drawnShapeSet(std::uintptr_t widget, Drawing drawing);
// Whether the widget with this id still exists.
bool drawnShapeAlive(std::uintptr_t widget, std::uint64_t id);
