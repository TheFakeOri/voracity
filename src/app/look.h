#pragma once
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// Sun, sky and air of an arena. `covered`: the picture for its ground was loaded.
inline Environment placeLight(const ArenaDef& a, bool covered) {
  const LookDef& l = a.look;
  Environment e;
  e.sunDir = l.sunDir; e.sunColor = l.sunColor;
  e.iblIntensity = l.ambient; e.skyTint = l.skyTint; e.exposure = l.exposure;
  e.canopy = l.canopy; e.stage = a.half;
  e.fogDensity = l.fogDensity; e.fogColor = l.fogColor;
  e.mist = l.mist; e.shafts = l.shafts; e.lake = l.lake;
  e.cover = covered; e.coverHalf = l.coverHalf;
  return e;
}
}
