#include "game/gauge_render.h"

#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <utility>

#include "game/addresses.h"
#include "game/drawn_shape.h"
#include "game/safe_mem.h"

namespace {

constexpr std::size_t kSlots = 72;  // a little past the class's last entry
constexpr std::size_t kDestroySlot = 0, kRenderSlot = 31;
using Vtable = std::array<std::uintptr_t, kSlots + 1>;  // one entry of type information in front

RenderFns gFns{};
Vtable gVtable{};
std::mutex gLookMutex;
gauge::Look gLook;
std::atomic<std::uint32_t> gRepaints{0};

// The game's growable array.
struct Vec {
  std::uint8_t* data;
  std::uint64_t size;
  std::uint64_t capacity;
};

struct GameFill {
  std::uint32_t argb;
  std::uint32_t pad;
  void* gradient;
};
struct GameStroke {
  float width;
  float unit;
  std::uint32_t capsAndJoins;  // 0 = round
  float miter;
  std::uint32_t argb;
  std::uint32_t pad;
  void* gradient;
  void* dashes;
};
struct GamePath {
  std::uintptr_t vtable;
  std::int32_t refs;
  std::uint32_t pad0;
  std::uint32_t state;  // 5 = path closed
  std::uint32_t pad1;
  Vec fills;
  Vec strokes;
  Vec* commands;
  std::uint32_t pad2;
  float start[2];
  float last[2];
  std::uint32_t pad3;
  Vec commandStorage;
};
static_assert(sizeof(GameFill) == 0x10 && sizeof(GameStroke) == 0x28 && sizeof(GamePath) == 0x80);
static_assert(offsetof(GamePath, fills) == 0x18 && offsetof(GamePath, strokes) == 0x30 &&
              offsetof(GamePath, commands) == 0x48 && offsetof(GamePath, commandStorage) == 0x68);

// The part every shape widget has; whether the shape itself is to be painted now.
bool renderBase(void* widget, void* node) {
  gFns.widgetRender(widget, node);
  const auto* w = static_cast<const std::uint8_t*>(widget);
  std::uint32_t dirty = 0;
  std::memcpy(&dirty, w + widget::kDirty, sizeof dirty);
  return w[widget::kShown] == 1 && (dirty & widget::kDirtyShape) && gFns.nodeValid(node);
}

bool paint(void* node, const Drawing& drawing) {
  void* path = makeGamePath(drawing);
  if (!path) return false;
  gFns.setNodePath(node, nullptr);
  gFns.setNodePath(node, path);
  return true;
}

PG_WIN64 void renderGauge(void* widget, void* node) {
  if (!renderBase(widget, node)) return;
  gauge::Look look;
  {
    std::lock_guard lock(gLookMutex);
    look = gLook;
  }
  if (paint(node, gauge::draw(look))) gRepaints.fetch_add(1, std::memory_order_relaxed);
}

// ---- Shapes with any drawing ----

struct Drawn {
  std::uint64_t id = 0;
  std::shared_ptr<const Drawing> drawing;
};
using DestroyFn = void* (PG_WIN64 *)(void* widget, unsigned flags);
Vtable gDrawnVtable{};
DestroyFn gDestroyShape = nullptr;
std::mutex gDrawnMutex;
std::unordered_map<std::uintptr_t, Drawn> gDrawn;
std::uint64_t gLastId = 0;

PG_WIN64 void renderDrawn(void* widget, void* node) {
  if (!renderBase(widget, node)) return;
  std::shared_ptr<const Drawing> drawing;
  {
    std::lock_guard lock(gDrawnMutex);
    const auto it = gDrawn.find(reinterpret_cast<std::uintptr_t>(widget));
    if (it != gDrawn.end()) drawing = it->second.drawing;
  }
  if (drawing) paint(node, *drawing);
}

PG_WIN64 void* destroyDrawn(void* widget, unsigned flags) {
  {
    std::lock_guard lock(gDrawnMutex);
    gDrawn.erase(reinterpret_cast<std::uintptr_t>(widget));
  }
  return gDestroyShape(widget, flags);
}

bool copyVtable(Vtable& to, std::uintptr_t from, std::uintptr_t expectedRender) {
  return safeRead(to.data(), from - 8, sizeof to) &&
         to[1 + kRenderSlot] == expectedRender;
}

}  // namespace

bool gaugeRenderInit(const RenderFns& fns, std::uintptr_t shapeVtable,
                     std::uintptr_t expectedRender) {
  gFns = fns;
  if (!copyVtable(gVtable, shapeVtable, expectedRender)) return false;
  gVtable[1 + kRenderSlot] = reinterpret_cast<std::uintptr_t>(&renderGauge);
  return true;
}

bool gaugeRenderAdopt(std::uintptr_t widget) {
  return writeAt(widget, reinterpret_cast<std::uintptr_t>(gVtable.data() + 1));
}

void gaugeRenderSet(const gauge::Look& look) {
  std::lock_guard lock(gLookMutex);
  gLook = look;
}

bool drawnShapeInit(std::uintptr_t shapeVtable, std::uintptr_t expectedRender,
                    std::uintptr_t expectedDestroy) {
  if (!copyVtable(gDrawnVtable, shapeVtable, expectedRender) ||
      gDrawnVtable[1 + kDestroySlot] != expectedDestroy)
    return false;
  gDestroyShape = reinterpret_cast<DestroyFn>(expectedDestroy);
  gDrawnVtable[1 + kDestroySlot] = reinterpret_cast<std::uintptr_t>(&destroyDrawn);
  gDrawnVtable[1 + kRenderSlot] = reinterpret_cast<std::uintptr_t>(&renderDrawn);
  return true;
}

std::uint64_t drawnShapeAdopt(std::uintptr_t widget) {
  std::lock_guard lock(gDrawnMutex);
  if (!writeAt(widget, reinterpret_cast<std::uintptr_t>(gDrawnVtable.data() + 1))) return 0;
  gDrawn[widget] = {++gLastId, nullptr};
  return gLastId;
}

void drawnShapeSet(std::uintptr_t widget, Drawing drawing) {
  auto next = std::make_shared<const Drawing>(std::move(drawing));
  std::lock_guard lock(gDrawnMutex);
  if (const auto it = gDrawn.find(widget); it != gDrawn.end()) it->second.drawing = std::move(next);
}

bool drawnShapeAlive(std::uintptr_t widget, std::uint64_t id) {
  std::lock_guard lock(gDrawnMutex);
  const auto it = gDrawn.find(widget);
  return it != gDrawn.end() && it->second.id == id;
}

std::uint32_t gaugeRenderCount() { return gRepaints.load(std::memory_order_relaxed); }

void* makeGamePath(const Drawing& d) {
  std::uintptr_t allocator = 0, vtable = 0, alloc = 0;
  if (d.bytes.empty() || !readAt(gFns.shapeAllocator, allocator) || !readAt(allocator, vtable) ||
      !readAt(vtable + 0x50, alloc))
    return nullptr;
  auto* p = static_cast<GamePath*>(reinterpret_cast<void* (PG_WIN64 *)(std::uintptr_t, std::uint64_t, void*)>(
      alloc)(allocator, sizeof(GamePath), nullptr));
  if (!p) return nullptr;
  *p = GamePath{};
  p->vtable = gFns.pathVtable;
  p->refs = 1;
  p->commands = &p->commandStorage;

  if (!d.fills.empty()) gFns.growFills(&p->fills, &p->fills, d.fills.size());
  for (std::size_t i = 0; p->fills.data && i < d.fills.size(); ++i)
    reinterpret_cast<GameFill*>(p->fills.data)[i] = {d.fills[i], 0, nullptr};
  if (!d.strokes.empty()) gFns.growStrokes(&p->strokes, &p->strokes, d.strokes.size());
  for (std::size_t i = 0; p->strokes.data && i < d.strokes.size(); ++i)
    reinterpret_cast<GameStroke*>(p->strokes.data)[i] = {
        d.strokes[i].width, 0.05f, 0, 3.0f, d.strokes[i].argb, 0, nullptr, nullptr};
  gFns.reserveBytes(&p->commandStorage, d.bytes.size());
  if (p->commandStorage.data) {
    std::memcpy(p->commandStorage.data, d.bytes.data(), d.bytes.size());
    p->commandStorage.size = d.bytes.size();
  }
  p->state = 5;
  return p;
}
