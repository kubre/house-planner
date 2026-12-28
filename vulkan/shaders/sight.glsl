struct Ray { vec3 from, along; };

Ray sight(vec2 at) {
    vec2 p = (at - v.eye.offset) / v.eye.scale;
    float sine = v.eye.sine, cosine = v.eye.cosine, rise = v.eye.rise, run = v.eye.run;
    if (has(fan)) {
        float along = run + p.y * rise;
        return Ray(v.eye.place, normalize(vec3(cosine * p.x + along * sine, sine * p.x - along * cosine, rise - p.y * run)));
    }
    float along = p.y * rise + 300 * run;
    return Ray(v.eye.place + vec3(p.x * cosine + along * sine, along * cosine - p.x * sine, 300 * rise - p.y * run), vec3(-run * sine, -run * cosine, -rise));
}

bool throughShaft(vec3 from, vec3 along) {
    if (v.shafts == 0 || along.z >= 0) return false;
    vec3 p = from + along * ((v.floor - from.z) / along.z);
    for (uint i = 0; i < v.shafts; ++i) {
        vec4 s = v.shaftRows.at[i];
        if (p.x > s.x && p.y > s.y && p.x < s.x + s.z && p.y < s.y + s.w) return true;
    }
    return false;
}

bool stops(uvec2 tag, vec2 at, vec3 along, uint skip) {
    if ((tag.x & skip) != 0) return false;
    if ((tag.x & tintedFace) != 0) return (skip & glassFace) == 0 || float(hash(floatBitsToUint(at.x + along.x), floatBitsToUint(at.y + along.y)) & 0xffff) >= 65536 * luminance(v.skins.at[tag.x & faceMask].tone);
    if ((tag.x & leafFace) == 0) return true;
    float slope = dot(v.skins.at[tag.x & faceMask].normal, along);
    if (slope * slope < 0.07) return false;
    if ((tag.y & secondHalf) != 0) at = 1 - at;
    uvec2 p = min(uvec2(at * 192), 191u);
    uint i = ((tag.y & 0xffffu) * 192 + p.y) * 192 + p.x;
    return ((v.patterns.at[i >> 2] >> (8 * (i & 3))) & 255) != 0;
}

uvec2 tagOf(bool part, uint index) { return part ? v.movingTags.at[index] : v.tags.at[index]; }
uvec2 tagOf(uint mark) { return tagOf((mark & movingMark) != 0, (mark & ~movingMark) - 1); }

struct Crossing { float distance; vec2 at; };

Crossing crossing(uint mark, Ray r) {
    bool part = (mark & movingMark) != 0;
    uint index = (mark & ~movingMark) - 1;
    Corners list = part ? v.movingCorners : v.corners;
    vec3 corner = list.at[3 * index].xyz, across = list.at[3 * index + 1].xyz - corner, up = list.at[3 * index + 2].xyz - corner;
    vec3 facing = cross(across, up), away = r.from - corner, turned = cross(away, r.along);
    float size = -1 / dot(facing, r.along);
    return Crossing(dot(facing, away) * size, vec2(dot(up, turned), -dot(across, turned)) * size);
}

bool isInside(Crossing c) { return c.at.x >= 0 && c.at.y >= 0 && c.at.x + c.at.y <= 1 && c.distance >= 0 && c.distance <= 5000; }
