#include <cassert>
#include <cstdio>

#include "stable_input.h"

int main() {
  StableInput ignoresChatter(false, 5000);
  ignoresChatter.update(true, 0);
  ignoresChatter.update(false, 4000);
  ignoresChatter.update(true, 4500);
  ignoresChatter.update(true, 9000);
  assert(!ignoresChatter.value());

  StableInput acceptsHeldChange(false, 5000);
  acceptsHeldChange.update(true, 1000);
  acceptsHeldChange.update(true, 5999);
  assert(!acceptsHeldChange.value());
  acceptsHeldChange.update(true, 6000);
  assert(acceptsHeldChange.value());

  StableInput survivesMillisRollover(false, 5000);
  survivesMillisRollover.update(true, 0xFFFFFFFFUL - 1000);
  survivesMillisRollover.update(true, 4000);
  assert(survivesMillisRollover.value());

  std::puts("ok");
  return 0;
}
