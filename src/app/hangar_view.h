#pragma once
#include "content.h"
#include "ui.h"
namespace vor {
// What the player of a ship sees while it is out of the world: three upgrades to choose from, then the map. The rules are in sim/hangar.cpp.
namespace hangar_view {
int cardAt(glm::vec2 pointerNdc, float aspect, const Fighter&);                             // 1..3, 0 = none
void draw(Ui&, const Content&, const World&, const Fighter&, float time);
void fitted(Ui&, const Content&, const World&, const Fighter&, glm::vec2 right, float size); // what is built in, a row of small pictures that ends at `right`
}
}
