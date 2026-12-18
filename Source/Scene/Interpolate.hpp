#pragma once
#include "Scene/Frame.hpp"

namespace scene {

// The frame `t` of the way from `from` to `to` (0 to 1), for a display faster than the logic: a pass of `to` that
// matches the one at its place in `from` (same target, topology, material and vertex count, or the same mesh) has its
// positions, coordinates, depths and colours and its mesh's matrices taken between the two. A pass that does not
// match, or whose vertices jump further than motion would carry them, is drawn as in `to`; so is the whole frame when
// the two differ in size or pass count. Everything else (glyph caches, texture set, scissors) is `to`'s.
Frame interpolate(const Frame& from, const Frame& to, float t);

}
