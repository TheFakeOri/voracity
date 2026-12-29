#pragma once
#include <functional>
#include <string>
#include "input.h"
namespace vor {
// One line of text that somebody writes with the keyboard. The game's letters are plain, so it takes nothing else.
class TextField {
public:
  enum class Did { Nothing, Changed, Refused };         // Refused: a letter that the game can't draw
  void start(const std::string& text, size_t most) { text_ = text.substr(0, most), most_ = most, cursor_ = text_.size(); }
  Did update(const InputLayer&, const std::function<std::string()>& paste);
  void set(const std::string& text) { start(text, most_); }
  const std::string& text() const { return text_; }
  size_t cursor() const { return cursor_; }             // it stands before this letter
  size_t most() const { return most_; }
private:
  bool add(char32_t);
  std::string text_;
  size_t cursor_ = 0, most_ = 0;
};
}
