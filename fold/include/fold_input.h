#pragma once
#include "pm_fold.h"
#include <functional>
#include <string>
namespace fold {
class SerialInput {
public:
  using Sink = std::function<void(int)>;
  explicit SerialInput(Sink sink) : sink_(std::move(sink)) {
  }
  void byte(unsigned char c, uint64_t now_ms);
  void poll(uint64_t now_ms);

private:
  Sink sink_;
  std::string escape_;
  bool previous_cr_ = false, discard_csi_ = false;
  uint64_t last_ = 0;
};
} // namespace fold
