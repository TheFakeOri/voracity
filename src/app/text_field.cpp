#include "text_field.h"
#include <GLFW/glfw3.h>
#include "builds.h"
namespace vor {
bool TextField::add(char32_t c) {
  if (c < 32 || c > 126) return false;
  if (text_.size() < most_) text_.insert(text_.begin() + std::ptrdiff_t(cursor_++), char(c));
  return true;
}
TextField::Did TextField::update(const InputLayer& in, const std::function<std::string()>& paste) {
  const std::string before = text_;
  bool refused = false;
  const bool control = in.keyDown(GLFW_KEY_LEFT_CONTROL) || in.keyDown(GLFW_KEY_RIGHT_CONTROL);
  const auto word = [&] {                               // where the one before the cursor begins
    size_t at = cursor_;
    while (at > 0 && text_[at - 1] == ' ') --at;
    while (at > 0 && text_[at - 1] != ' ') --at;
    return at;
  };
  for (const InputLayer::Stroke& s : in.strokes()) {
    if (s.key < 0) { refused |= !add(s.letter); continue; }
    if (s.key == GLFW_KEY_LEFT && cursor_ > 0) cursor_ = control ? word() : cursor_ - 1;
    else if (s.key == GLFW_KEY_RIGHT && cursor_ < text_.size()) cursor_ = control ? std::min(text_.find(' ', cursor_ + 1), text_.size()) : cursor_ + 1;
    else if (s.key == GLFW_KEY_HOME) cursor_ = 0;
    else if (s.key == GLFW_KEY_END) cursor_ = text_.size();
    else if (s.key == GLFW_KEY_BACKSPACE && cursor_ > 0) { const size_t from = control ? word() : cursor_ - 1; text_.erase(from, cursor_ - from), cursor_ = from; }
    else if (s.key == GLFW_KEY_DELETE && cursor_ < text_.size()) text_.erase(cursor_, 1);
    else if (s.key == GLFW_KEY_V && control && paste) for (const char c : plainWords(paste(), most_)) add(char32_t(c));
  }
  return refused ? Did::Refused : text_ != before ? Did::Changed : Did::Nothing;
}
}
