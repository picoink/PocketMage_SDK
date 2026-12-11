#pragma once
#include "pm_fold.h"
#include <functional>
#include <string>
#include <string_view>
namespace fold {
class SerialInput {
public:
  using Sink = std::function<void(int)>;
  using TextSink = std::function<void(std::string_view)>;
  explicit SerialInput(Sink sink, TextSink text = {})
      : sink_(std::move(sink)), text_(std::move(text)) {
  }
  void byte(unsigned char c, uint64_t now_ms);
  void poll(uint64_t now_ms);

private:
  void finishFrame();
  std::string frame_;
  bool framed_ = false, invalidFrame_ = false;
  Sink sink_;
  TextSink text_;
  std::string pending_;
  std::string escape_;
  bool previous_cr_ = false, discard_csi_ = false;
  uint64_t last_ = 0;
};
} // namespace fold
