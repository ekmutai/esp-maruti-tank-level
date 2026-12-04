#pragma once

class StableInput {
 public:
  StableInput(bool initial, unsigned long holdMs)
      : stable_(initial), candidate_(initial), holdMs_(holdMs) {}

  void update(bool raw, unsigned long nowMs) {
    if (raw != candidate_) {
      candidate_ = raw;
      candidateSinceMs_ = nowMs;
    }
    if (candidate_ != stable_ && nowMs - candidateSinceMs_ >= holdMs_) {
      stable_ = candidate_;
    }
  }

  bool value() const { return stable_; }

 private:
  bool stable_;
  bool candidate_;
  unsigned long candidateSinceMs_ = 0;
  unsigned long holdMs_;
};
