// Circular phrase navigation. Pure C++ (host-testable).
#pragma once
#include <stdint.h>

namespace nc {

class PhraseNavigator {
 public:
  void setCount(uint8_t count) {
    count_ = count;
    if (count_ == 0 || index_ >= count_) index_ = 0;
  }
  void next() {
    if (count_ == 0) return;
    index_ = (uint8_t)((index_ + 1) % count_);  // after the last phrase, wrap to the first
  }
  uint8_t index() const { return index_; }
  uint8_t count() const { return count_; }

 private:
  uint8_t count_ = 0;
  uint8_t index_ = 0;
};

}  // namespace nc
