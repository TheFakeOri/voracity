#pragma once
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// The edge of the safe area: a jaw that closes around the fight. composite.frag draws the line, the curtain over it and the dark behind it; here are its teeth.
namespace maw {
Maw edge(const World&);                        // for FrameScene::maw
// Teeth that break out of the ground where the edge passes and sink again behind it. Each has a place of its own in the world, so they never slide or crowd together.
void teeth(FrameScene&, ModelId fang, glm::vec2 around);     // for the edge in the scene
}
}
