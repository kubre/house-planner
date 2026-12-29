struct Ray { start: vec3f, along: vec3f }
struct Crossing { distance: f32, at: vec2f }

fn sight(at: vec2f) -> Ray {
    let p = (at - v.eye.offset) / v.eye.scale;
    let sine = v.eye.sine;
    let cosine = v.eye.cosine;
    let rise = v.eye.rise;
    let run = v.eye.run;
    if (has(fan)) {
        let along = run + p.y * rise;
        return Ray(v.eye.place, normalize(vec3f(cosine * p.x + along * sine, sine * p.x - along * cosine, rise - p.y * run)));
    }
    let along = p.y * rise + 300 * run;
    return Ray(v.eye.place + vec3f(p.x * cosine + along * sine, along * cosine - p.x * sine, 300 * rise - p.y * run), vec3f(-run * sine, -run * cosine, -rise));
}

fn throughShaft(start: vec3f, along: vec3f) -> bool {
    if (v.shafts == 0 || along.z >= 0) { return false; }
    let p = start + along * ((v.floor - start.z) / along.z);
    for (var i = 0u; i < v.shafts; i++) {
        let s = four(v.shaftRows, 4 * i);
        if (p.x > s.x && p.y > s.y && p.x < s.x + s.z && p.y < s.y + s.w) { return true; }
    }
    return false;
}

fn stops(tag: vec2u, place: vec2f, along: vec3f, skip: u32) -> bool {
    if ((tag.x & skip) != 0) { return false; }
    if ((tag.x & tintedFace) != 0) {
        if ((skip & glassFace) == 0) { return true; }
        return f32(hash(bitcast<u32>(place.x + along.x), bitcast<u32>(place.y + along.y)) & 0xffff) >= 65536 * luminance(skinAt(tag.x & faceMask).tone);
    }
    if ((tag.x & leafFace) == 0) { return true; }
    let slope = dot(skinAt(tag.x & faceMask).normal, along);
    if (slope * slope < 0.07) { return false; }
    let at = select(place, 1 - place, (tag.y & secondHalf) != 0);
    let p = min(vec2u(at * 192), vec2u(191));
    return patternAt(((tag.y & 0xffff) * 192 + p.y) * 192 + p.x) != 0;
}

fn tagOf(part: bool, index: u32) -> vec2u {
    let list = select(v.tags, v.movingTags, part);
    return vec2u(word(list, 2 * index), word(list, 2 * index + 1));
}
fn tagOfMark(mark: u32) -> vec2u { return tagOf((mark & movingMark) != 0, (mark & ~movingMark) - 1); }

fn crossing(mark: u32, r: Ray) -> Crossing {
    let list = select(v.corners, v.movingCorners, (mark & movingMark) != 0);
    let first = 12 * ((mark & ~movingMark) - 1);
    let corner = triple(list, first);
    let across = triple(list, first + 4) - corner;
    let up = triple(list, first + 8) - corner;
    let facing = cross(across, up);
    let away = r.start - corner;
    let turned = cross(away, r.along);
    let size = -1 / dot(facing, r.along);
    return Crossing(dot(facing, away) * size, vec2f(dot(up, turned), -dot(across, turned)) * size);
}

fn isInside(c: Crossing) -> bool { return c.at.x >= 0 && c.at.y >= 0 && c.at.x + c.at.y <= 1 && c.distance >= 0 && c.distance <= 5000; }
