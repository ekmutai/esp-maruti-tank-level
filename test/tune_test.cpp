#include <cassert>
#include <cstdio>

#include "tune.h"

int main() {
  const Note notes[] = {{800, 200}, {0, 100}, {500, 300}};
  const Tune twice{notes, 3, 2};

  assert(noteAt(twice, 0).hz == 800);
  assert(noteAt(twice, 199).hz == 800);
  assert(noteAt(twice, 200).hz == 0);
  assert(noteAt(twice, 300).hz == 500);
  assert(noteAt(twice, 599).hz == 500);

  assert(noteAt(twice, 600).hz == 800);
  assert(noteAt(twice, 1199).hz == 500);

  assert(&noteAt(twice, 1200) == &SILENCE);
  assert(&noteAt(Tune{notes, 0, 3}, 0) == &SILENCE);

  std::puts("ok");
  return 0;
}
