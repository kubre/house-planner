struct Hit { distance: f32, face: u32, sampling: u32 }
struct Strike { distance: f32, index: u32 }

const stackSize = 32u;

var<private> waiting: array<u32, stackSize>;
var<private> entries: array<f32, stackSize>;

fn strike(part: bool, start: vec3f, along: vec3f, limit: f32, skip: u32, ends: bool) -> Strike {
    let nodes = select(v.structures.x, v.structures.z, part);
    let triangles = select(v.structures.y, v.structures.w, part);
    let plain = select(v.plain, v.movingPlain, part);
    let inverse = 1 / select(along, vec3f(1e-20), abs(along) < vec3f(1e-20));
    var found = Strike(limit, nothing);
    var depth = 0u;
    var node = nodes;
    loop {
        let first = bitcast<u32>(bvh[node].w);
        let count = bitcast<u32>(bvh[node + 1].w);
        if (count == 0) {
            let near = nodes + 2 * first;
            let lowA = (bvh[near].xyz - start) * inverse;
            let highA = (bvh[near + 1].xyz - start) * inverse;
            let lowB = (bvh[near + 2].xyz - start) * inverse;
            let highB = (bvh[near + 3].xyz - start) * inverse;
            let enterA = max(most3(min(lowA, highA)), 0.0);
            let enterB = max(most3(min(lowB, highB)), 0.0);
            let endA = max(lowA, highA);
            let endB = max(lowB, highB);
            let hitsA = enterA <= min(min(endA.x, min(endA.y, endA.z)) * 1.000001, found.distance);
            let hitsB = enterB <= min(min(endB.x, min(endB.y, endB.z)) * 1.000001, found.distance);
            if (hitsA && hitsB) {
                let swaps = enterB < enterA;
                waiting[depth] = select(near + 2, near, swaps);
                entries[depth] = select(enterB, enterA, swaps);
                depth++;
                node = select(near, near + 2, swaps);
                continue;
            }
            if (hitsA || hitsB) {
                node = select(near + 2, near, hitsA);
                continue;
            }
        } else {
            for (var k = first; k < first + count; k++) {
                let at = triangles + 3 * k;
                let corner = bvh[at];
                let across = bvh[at + 1].xyz;
                let up = bvh[at + 2].xyz;
                let turned = cross(along, up);
                let size = 1 / dot(across, turned);
                let away = start - corner.xyz;
                let x = dot(away, turned) * size;
                let lifted = cross(away, across);
                let y = dot(along, lifted) * size;
                let distance = dot(up, lifted) * size;
                if (!(x >= 0 && y >= 0 && x + y <= 1 && distance > 0 && distance < found.distance)) { continue; }
                let index = bitcast<u32>(corner.w);
                if (index >= plain && !stops(tagOf(part, index), vec2f(x, y), along, skip)) { continue; }
                found = Strike(distance, index);
                if (ends) { return found; }
            }
        }
        while (depth > 0 && entries[depth - 1] > found.distance) { depth--; }
        if (depth == 0) { break; }
        depth--;
        node = waiting[depth];
    }
    return found;
}

fn uppermost(part: bool, tag: vec2u, p: vec3f, along: vec3f, skip: u32) -> u32 {
    if ((tag.y & covered) == 0) { return tag.x & faceMask; }
    let list = select(v.overlays, v.movingOverlays, part);
    let n = skinAt(tag.x & faceMask).normal;
    let slack = abs(dot(along, n)) * sharedPlane;
    for (var k = tag.y & overlayMask; ; k++) {
        let over = overlayAt(list, k);
        let away = p - over.corner;
        let x = dot(away, over.across);
        let y = dot(away, over.up);
        if ((over.tag & (skip | leafFace)) == 0 && x >= 0 && y >= 0 && x <= 1 && y <= 1 && (over.quad != 0 || x + y <= 1) && abs(dot(away, n)) < slack) { return over.tag & faceMask; }
        if (over.next == nothing) { break; }
    }
    return tag.x & faceMask;
}

fn hitOf(part: bool, index: u32, distance: f32, start: vec3f, along: vec3f, skip: u32) -> Hit {
    let tag = tagOf(part, index);
    return Hit(distance, uppermost(part, tag, start + along * distance, along, skip), (tag.y >> 15) & samplingMask);
}

fn nearest(start: vec3f, along: vec3f, limit: f32, skip: u32) -> Hit {
    var found = strike(false, start, along, limit, skip, false);
    var part = false;
    if (has(moves)) {
        let reach = select(found.distance + sharedPlane, limit, found.index == nothing);
        let other = strike(true, start, along, reach, skip, false);
        if (other.index != nothing) {
            found = other;
            part = true;
        }
    }
    if (found.index == nothing) { return Hit(limit, nothing, 0); }
    return hitOf(part, found.index, found.distance, start, along, skip);
}

fn blocked(start: vec3f, along: vec3f, limit: f32, skip: u32) -> bool {
    if (strike(false, start, along, limit, skip, true).index != nothing) { return true; }
    return has(moves) && strike(true, start, along, limit, skip, true).index != nothing;
}
