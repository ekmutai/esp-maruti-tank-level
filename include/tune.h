#pragma once

#include <stddef.h>

struct Note {
  unsigned int hz;
  unsigned long ms;
};

struct Tune {
  const Note* notes;
  size_t noteCount;
  unsigned int repeats;
};

const Note SILENCE{0, 0};

inline const Note& noteAt(const Tune& tune, unsigned long elapsedMs) {
  unsigned long lengthMs = 0;
  for (size_t i = 0; i < tune.noteCount; i++) lengthMs += tune.notes[i].ms;
  if (lengthMs == 0 || elapsedMs >= lengthMs * tune.repeats) return SILENCE;

  unsigned long offsetMs = elapsedMs % lengthMs;
  for (size_t i = 0; i < tune.noteCount; i++) {
    if (offsetMs < tune.notes[i].ms) return tune.notes[i];
    offsetMs -= tune.notes[i].ms;
  }
  return SILENCE;
}
