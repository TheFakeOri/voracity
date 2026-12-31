#pragma once
#include "content.h"
#include "ui.h"
namespace vor {
// The script that somebody with a court writes for an opponent: a card for each thing the other one can do, of which one is forbidden. The rules are in sim/court.cpp.
namespace court_view {
int cardAt(glm::vec2 pointerNdc, float aspect, const World&, const Fighter&);               // the Slot on the card under the pointer, 0 = none
void draw(Ui&, const Content&, const World&, const Fighter&, float time, glm::vec2 pointer, const std::string& whom);      // pointer: in pixels, negative = busy elsewhere
}
}
