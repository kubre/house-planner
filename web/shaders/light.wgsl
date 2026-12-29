fn probeLight(k: u32, side: u32) -> vec3f {
    let first = 15 * k + ((3 * side) >> 1);
    let a = unpack2x16float(word(v.probes, first));
    let b = unpack2x16float(word(v.probes, first + 1));
    return select(vec3f(a, b.x), vec3f(a.y, b), (side & 1) != 0);
}
fn probeReach(k: u32, side: u32) -> f32 { return unpack2x16float(word(v.probes, 15 * k + 9 + (side >> 1)))[side & 1]; }
fn probeSky(k: u32) -> vec2f { return unpack2x16float(word(v.probes, 15 * k + 12)); }
fn probeLean(k: u32) -> vec4f { return halfFour(v.probes, 15 * k + 13); }

fn holds(r: Room, p: vec3f) -> bool { return p.x > r.x && p.y > r.y && p.x < r.x + r.width && p.y < r.y + r.depth && p.z > r.base - 0.6 && p.z < r.base + r.height - 0.4; }

fn roomAt(p: vec3f, guess: u32) -> u32 {
    if (guess != nowhere && holds(roomRow(guess), p)) { return guess; }
    for (var i = 0u; i < v.rooms; i++) {
        if (holds(roomRow(i), p)) { return i; }
    }
    return nowhere;
}

fn gridOf(room: u32) -> Grid { return gridAt(select(room + 1, 0, room == nowhere)); }
fn lastCell(g: Grid) -> vec3f { return vec3f(vec3u(g.wide, g.deep, g.high) - 1); }
fn cornerOf(i: u32) -> vec3<bool> { return vec3<bool>((i & 1) != 0, (i & 2) != 0, (i & 4) != 0); }

fn leaning(p: vec3f, room: u32) -> vec4f {
    let g = gridOf(roomAt(p, room));
    let last = lastCell(g);
    let at = clamp((p - g.start) / g.step, vec3f(0), last);
    let cell = max(min(floor(at), last - 1), vec3f(0));
    let part = at - cell;
    let base = g.first + (u32(cell.z) * g.deep + u32(cell.y)) * g.wide + u32(cell.x);
    var sum = vec4f(0);
    for (var i = 0u; i < 8; i++) {
        let k = base + ((i >> 2) * g.deep + ((i >> 1) & 1)) * g.wide + (i & 1);
        let share = select(1 - part, part, cornerOf(i));
        sum += probeLean(k) * (share.x * share.y * share.z * probeSky(k).y);
    }
    return sum;
}

fn stored(surface: vec3f, n: vec3f, room: u32) -> vec3f {
    let g = gridOf(roomAt(surface + n * 0.3, room));
    let last = lastCell(g);
    let at = clamp((surface + n * (0.34 * min(g.step.x, 1.5)) - g.start) / g.step, vec3f(0), last);
    let cell = max(min(floor(at), last - 1), vec3f(0));
    let part = at - cell;
    let away = surface - g.start - cell * g.step;
    let square = n * n;
    let side = select(vec3u(1, 3, 5), vec3u(0, 2, 4), n > vec3f(0));
    let toward = select(vec3u(0, 2, 4), vec3u(1, 3, 5), away < vec3f(0));
    let base = g.first + (u32(cell.z) * g.deep + u32(cell.y)) * g.wide + u32(cell.x);
    var sum = vec3f(0);
    var total = 0.0;
    for (var i = 0u; i < 8; i++) {
        let far = cornerOf(i);
        let k = base + ((i >> 2) * g.deep + ((i >> 1) & 1)) * g.wide + (i & 1);
        let d = away - select(vec3f(0), g.step, far);
        let share = select(1 - part, part, far);
        let faced = select(toward, vec3u(1, 3, 5), far);
        let reach = vec3f(probeReach(k, faced.x), probeReach(k, faced.y), probeReach(k, faced.z));
        let seen = clamp(1 - (abs(d) - reach - 0.15) * 3, vec3f(0.002), vec3f(1));
        let weight = share.x * share.y * share.z * probeSky(k).y * clamp(dot(d, n) * -4, 0.002, 1.0) * seen.x * seen.y * seen.z;
        sum += (probeLight(k, side.x) * square.x + probeLight(k, side.y) * square.y + probeLight(k, side.z) * square.z) * weight;
        total += weight;
    }
    if (total > 0) { return sum / total; }
    return vec3f(0);
}

fn filteredLight(k: u32, side: u32) -> vec3f {
    return halfFour(t.source, 12 * k + 2 * side).xyz;
}

fn roomIrradiance(p: vec3f, n: vec3f, room: u32) -> vec3f {
    let g = gridOf(room);
    let last = lastCell(g);
    let at = clamp((p + n * 0.35 - g.start) / g.step, vec3f(0), last);
    let cell = min(floor(at), last - 1);
    let part = at - cell;
    let base = g.first + (u32(cell.z) * g.deep + u32(cell.y)) * g.wide + u32(cell.x);
    let axis = select(select(2u, 4u, abs(n.z) > abs(n.y)), 0u, abs(n.x) > max(abs(n.y), abs(n.z)));
    let mainSide = axis + u32(n[axis >> 1] < 0);
    let square = n * n;
    let side = select(vec3u(1, 3, 5), vec3u(0, 2, 4), n > vec3f(0));
    let stride = vec3u(1, g.wide, g.wide * g.deep);
    let first = select(select(2u, 1u, part.y >= part.z), 0u, part.x >= max(part.y, part.z));
    let lastAxis = select(select(2u, 1u, part.y < part.z), 0u, part.x < min(part.y, part.z));
    let end = base + stride.x + stride.y + stride.z;
    let corners = vec4u(base, base + stride[first], end - stride[lastAxis], end);
    let high = part[first];
    let middle = part[3 - first - lastAxis];
    let low = part[lastAxis];
    let weights = vec4f(1 - high, high - middle, middle - low, low);
    var sum = vec3f(0);
    for (var i = 0u; i < 4; i++) {
        let k = corners[i];
        if (most3(square) > 0.999) {
            sum += filteredLight(k, mainSide) * weights[i];
        } else {
            sum += (filteredLight(k, side.x) * square.x + filteredLight(k, side.y) * square.y + filteredLight(k, side.z) * square.z) * weights[i];
        }
    }
    return sum;
}
