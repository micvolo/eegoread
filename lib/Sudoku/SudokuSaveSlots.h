#pragma once

#include <cstdint>

// Only consider a slot after its payload has passed decoding/readback checks.
class SudokuSaveSlots {
 public:
  int target() const { return active_ == 0 ? 1 : 0; }
  int active() const { return active_; }
  uint32_t nextRevision() const { return revision_ + 1; }
  bool consider(int slot, uint32_t revision) {
    if (slot < 0 || slot > 1) return false;
    const uint32_t delta = revision - revision_;
    if (active_ >= 0 && (delta == 0 || delta >= 0x80000000u)) return false;
    active_ = slot;
    revision_ = revision;
    return true;
  }

 private:
  int active_ = -1;
  uint32_t revision_ = 0;
};
