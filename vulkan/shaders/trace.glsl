layout(set = 0, binding = 2) uniform accelerationStructureEXT still;
layout(set = 0, binding = 3) uniform accelerationStructureEXT moving;

rayQueryEXT query;

struct Hit { float distance; uint face, sampling; };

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

bool strikes(bool part, vec3 from, vec3 along, float limit, uint skip, uint ending) {
    uint plain = part ? v.movingPlain : v.plain;
    if (part) rayQueryInitializeEXT(query, moving, ending, 0xff, from, 0.0, along, limit);
    else rayQueryInitializeEXT(query, still, ending, 0xff, from, 0.0, along, limit);
    while (rayQueryProceedEXT(query)) {
        if (rayQueryGetIntersectionTypeEXT(query, false) != gl_RayQueryCandidateIntersectionTriangleEXT) continue;
        uint index = plain * uint(rayQueryGetIntersectionGeometryIndexEXT(query, false)) + uint(rayQueryGetIntersectionPrimitiveIndexEXT(query, false));
        if (stops(tagOf(part, index), rayQueryGetIntersectionBarycentricsEXT(query, false), along, skip)) rayQueryConfirmIntersectionEXT(query);
    }
    return rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionTriangleEXT;
}

uint uppermost(Overlays list, uvec2 tag, vec3 p, vec3 along, uint skip) {
    if ((tag.y & covered) == 0) return tag.x & faceMask;
    vec3 n = v.skins.at[tag.x & faceMask].normal;
    float slack = abs(dot(along, n)) * sharedPlane;
    for (uint k = tag.y & overlayMask;; ++k) {
        Overlay over = list.at[k];
        vec3 away = p - over.corner;
        float x = dot(away, over.across), y = dot(away, over.up);
        if ((over.tag & (skip | leafFace)) == 0 && x >= 0 && y >= 0 && x <= 1 && y <= 1 && (over.quad != 0 || x + y <= 1) && abs(dot(away, n)) < slack) return over.tag & faceMask;
        if (over.next == nothing) return tag.x & faceMask;
    }
}

void approach(bool part, vec3 from, vec3 along, float limit, uint skip, inout Hit hit) {
    if (!strikes(part, from, along, limit, skip, gl_RayFlagsNoneEXT)) return;
    float far = rayQueryGetIntersectionTEXT(query, true);
    uint index = (part ? v.movingPlain : v.plain) * uint(rayQueryGetIntersectionGeometryIndexEXT(query, true)) + uint(rayQueryGetIntersectionPrimitiveIndexEXT(query, true));
    uvec2 tag = tagOf(part, index);
    hit = Hit(far, uppermost(part ? v.movingOverlays : v.overlays, tag, from + along * far, along, skip), (tag.y >> 15) & samplingMask);
}

Hit nearest(vec3 from, vec3 along, float limit, uint skip) {
    Hit hit = Hit(limit, nothing, 0);
    approach(false, from, along, limit, skip, hit);
    if (has(moves)) approach(true, from, along, hit.distance + sharedPlane, skip, hit);
    return hit;
}

bool blocked(vec3 from, vec3 along, float limit, uint skip) {
    if (strikes(false, from, along, limit, skip, gl_RayFlagsTerminateOnFirstHitEXT)) return true;
    return has(moves) && strikes(true, from, along, limit, skip, gl_RayFlagsTerminateOnFirstHitEXT);
}
