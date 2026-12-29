@group(0) @binding(1) var<storage, read> mem: array<u32>;

struct Corner { @builtin(position) place: vec4f, @location(0) @interpolate(flat, either) mark: u32 }

override panes: bool = false;
override movingView: bool = false;
const growth = 1.0 / 64;

fn seen(corner: vec3f) -> vec3f {
    let q = corner - v.eye.place;
    let wide = has(fan);
    let side = select(-v.eye.sine, v.eye.sine, wide);
    let along = select(q.x * v.eye.sine + q.y * v.eye.cosine, q.x * v.eye.sine - q.y * v.eye.cosine, wide);
    let deep = along * v.eye.run + q.z * v.eye.rise;
    return vec3f(q.x * v.eye.cosine + q.y * side, along * v.eye.rise - q.z * v.eye.run, select(300 - deep, deep, wide));
}

fn toward(own: vec3f, other: vec3f) -> vec2f {
    let way = select(other.xy - own.xy, other.xy * own.z - own.xy * other.z, has(fan));
    let size = dot(way, way);
    if (size > 0) { return way / sqrt(size); }
    return vec2f(0);
}

fn grown(own: vec3f, next: vec3f, last: vec3f) -> vec3f {
    let a = toward(own, next);
    let b = toward(own, last);
    let turn = abs(a.x * b.y - a.y * b.x);
    if (turn == 0) { return own; }
    let shift = -(a + b) * (growth / (v.eye.scale * max(turn, 0.001)));
    let facing = cross(next - own, last - own);
    if (!has(fan)) {
        if (facing.z == 0) { return own; }
        return own + vec3f(shift, -dot(facing.xy, shift) / facing.z);
    }
    let level = dot(facing, own);
    let before = 1 / own.z;
    var change = before;
    if (level != 0) { change = dot(facing.xy, shift) / level; }
    if (abs(change) < 0.5 * before) { return vec3f(own.xy * before + shift, 1) / (before + change); }
    return own;
}

@vertex
fn placeCorner(@builtin(vertex_index) index: u32, @builtin(instance_index) instance: u32) -> Corner {
    let part = instance != 0;
    let triangle = index / 3;
    let first = triangle * 3;
    let mark = (triangle + 1) | select(0, movingMark, part);
    if (filtered) {
        let tag = tagOf(part, triangle).x;
        if ((tag & canopyFace) != 0 || (movingView && panes != ((tag & clearFaces) != 0))) { return Corner(vec4f(0, 0, -1, 1), mark); }
    }
    let list = select(v.corners, v.movingCorners, part);
    var own = seen(triple(list, 4 * index));
    if (!movingView && (!has(fan) || own.z > nearPlane)) { own = grown(own, seen(triple(list, 4 * (first + (index + 1) % 3))), seen(triple(list, 4 * (first + (index + 2) % 3)))); }
    let size = vec2f(v.eye.size);
    let middle = v.eye.offset + 0.5 - v.jitter;
    var lift = select(0.0, sharedPlane, part);
    if (movingView && (tagOf(part, triangle).y & covered) != 0) { lift -= sharedPlane; }
    if (has(fan)) {
        let at = 2 * (own.xy * v.eye.scale + middle * own.z) / size - own.z;
        return Corner(vec4f(at.x, -at.y, nearPlane * (1 + lift / max(own.z, nearPlane)), own.z), mark);
    }
    let at = 2 * (own.xy * v.eye.scale + middle) / size - 1;
    return Corner(vec4f(at.x, -at.y, 1 - (own.z - lift) / farPlane, 1), mark);
}

fn checkCoverage(corner: Corner) {
    if (filtered && !panes) {
        let r = sight(floor(corner.place.xy) + v.jitter);
        let c = crossing(corner.mark, r);
        if (!isInside(c) || !stops(tagOfMark(corner.mark), c.at, r.along, canopyFace | select(shaftFace, 0, throughShaft(r.start, r.along)))) { discard; }
    }
}

@fragment
fn cover(corner: Corner) -> @location(0) u32 {
    checkCoverage(corner);
    return corner.mark;
}

struct Visibility { @location(0) solid: u32, @location(1) glass: u32 }

@fragment
fn coverMoving(corner: Corner) -> Visibility {
    checkCoverage(corner);
    return Visibility(corner.mark, corner.mark);
}
