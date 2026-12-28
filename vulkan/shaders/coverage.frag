#version 460
#define RASTER
#include "types.glsl"
#include "math.glsl"
#include "sight.glsl"

layout(location = 0) flat in uint mark;
layout(location = 0) out uint covering;

void main() {
    if (filtered) {
        Ray r = sight(floor(gl_FragCoord.xy) + v.jitter);
        Crossing c = crossing(mark, r);
        if (!isInside(c) || !stops(tagOf(mark), c.at, r.along, canopyFace | (throughShaft(r.from, r.along) ? 0 : shaftFace))) discard;
    }
    covering = mark;
}
