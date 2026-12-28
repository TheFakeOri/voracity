#pragma once
#include "gltf.h"
namespace vor {
// Finds the pieces that a wall, a crate or a statue falls into: whatever isn't joined to the rest of the mesh, such as single stones and planks. What is
// `brittle` is cut up where a piece would be too large. Fills ModelInfo::chunks and ModelData::shards; how the model looks while it is whole doesn't change.
void shatter(ModelData&, bool brittle);
}
