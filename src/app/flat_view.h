#pragma once
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// How the flat ship's own player sees the world: straight from above and from so far away that nothing gets smaller, with everybody lying on
// their back. Then north is up and one sees them from the front, as in a game that has two dimensions. Where they stand stays exact, and only this picture knows about it.
namespace flat {
constexpr float kTall = 15.5f;                 // metres from the top of the picture to its bottom
constexpr float kEye = 1000;                   // how far up the camera is
glm::vec3 laid(glm::vec3 world);               // where a place above the ground is drawn
void lay(FrameScene&);                         // turns a finished picture of the world, without its interface, into the flat one
Page page(const ArenaDef&);
void redraw(Renderer&, const ArenaDef&, const std::vector<Wall>& walls, const Wall& around);      // a wall has fallen, or stands again: walls is what there is now
}
}
