#pragma once
#include "gltf.h"
namespace vor {
// Adds simpler versions of every part, for when it is small in the picture: more indices into the same vertices. See Primitive::simpler.
void simplify(ModelData&, const Each&);
}
