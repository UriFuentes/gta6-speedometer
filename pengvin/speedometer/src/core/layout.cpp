#include "core/layout.h"

Placement toBottomRight(const Placement& o, const Margins& m, bool outer) {
  Placement p = o;
  p.hAlign = kAlignRight;
  p.left = o.right;
  p.right = o.left;
  if (m.right >= 0) {
    p.left = 0;
    p.right = outer ? static_cast<float>(m.right) : 0.0f;
  }
  if (m.bottom >= 0) p.bottom = outer ? static_cast<float>(m.bottom) : 0.0f;
  return p;
}
