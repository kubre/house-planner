const contactReach = 1.5;
const leastContact = 0.14;
const halfTurn = 1.5707963;
const contactSteps = 4u;

fn seenPlace(i: u32, quick: bool) -> vec4f {
    if (quick) { return livePlace(i); }
    return four(v.places, 4 * i);
}

fn pixelOf(cell: vec2u) -> u32 {
    let u = min(cell * v.coarse + v.shift, v.eye.size - 1);
    return u.y * v.eye.size.x + u.x;
}

fn nearAcos(value: f32) -> f32 {
    let a = abs(value);
    let part = (1.5707963 - 0.156583 * a) * sqrt(max(1.0 - a, 0.0));
    return select(part, 3.1415927 - part, value < 0);
}

fn openingFast(rise: f32, side: f32, cosLean: f32, sinLean: f32) -> f32 {
    let across = 2 * rise * sqrt(max(1.0 - rise * rise, 0.0)) * side;
    return (cosLean * (2 - 2 * rise * rise) + sinLean * (2 * side * nearAcos(rise) - across)) * 0.25;
}

fn contactFrom(i: u32, cell: vec2u, quick: bool, slices: u32) -> f32 {
    let place = seenPlace(i, quick);
    if (place.w <= 0) { return 1; }
    let e = v.eye;
    let wide = has(fan);
    let radius = min(contactReach * e.scale / select(1.0, place.w, wide), 0.2 * f32(e.size.y));
    let fade = eased(1.5, 5, radius / f32(v.coarse));
    if (fade == 0) { return 1; }
    let p = place.xyz;
    let n = normalAt(i);
    let view = select(vec3f(e.run * e.sine, e.run * e.cosine, e.rise), normalize(e.place - p), wide);
    let right = vec3f(e.cosine, select(-e.sine, e.sine, wide), 0);
    let down = vec3f(e.rise * e.sine, select(e.rise * e.cosine, -e.rise * e.cosine, wide), -e.run);
    let order = (cell.x & 3) * 4 + (cell.y & 3);
    let turn = fract(f32((order * 7 + 3) & 15) / 16 + f32(t.step) * 0.618034);
    let start = fract(f32((order * 11 + 5) & 15) / 16 + f32(t.step) * 0.754878) + 0.03;
    let center = vec2f(vec2u(i % e.size.x, i / e.size.x)) + select(0.0, 0.5, has(detailed));
    let bounds = vec2f(e.size);
    let inverseReach = 1.0 / (0.7 * contactReach);
    let angleStep = 2 * halfTurn / f32(slices);
    var sum = 0.0;
    for (var slice = 0u; slice < slices; slice++) {
        let angle = (f32(slice) + turn) * angleStep;
        let way = vec2f(cos(angle), sin(angle));
        var along = right * way.x + down * way.y;
        along -= view * dot(along, view);
        let axis = normalize(cross(along, view));
        let flattened = n - axis * dot(n, axis);
        let size = length(flattened);
        if (size < 1e-4) { continue; }
        let cosLean = clamp(dot(flattened, view) / size, -1.0, 1.0);
        let sinLean = sqrt(max(1.0 - cosLean * cosLean, 0.0)) * select(1.0, -1.0, dot(flattened, along) < 0);
        for (var half = 0u; half < 2; half++) {
            let side = f32(half) * 2 - 1;
            let lowest = -side * sinLean;
            var highest = lowest;
            for (var k = 0u; k < contactSteps; k++) {
                let part = (f32(k) + start) * 0.25;
                let at = center + way * (side * max(part * part * radius, f32(k) + 1.0));
                if (any(at < vec2f(0)) || any(at >= bounds)) { break; }
                let u = vec2u(at);
                let other = seenPlace(u.y * e.size.x + u.x, quick);
                if (other.w <= 0) { continue; }
                let away = other.xyz - p;
                let far = length(away);
                highest = max(highest, mix(lowest, dot(away, view) / max(far, 1e-4), unit((contactReach - far) * inverseReach)));
            }
            sum += size * openingFast(clamp(highest, -1.0, 1.0), side, cosLean, sinLean);
        }
    }
    return mix(1, unit(sum / f32(slices)), fade);
}

fn contactNear(cell: vec2u, quick: bool) -> f32 {
    let i = pixelOf(cell);
    let place = seenPlace(i, quick);
    if (place.w <= 0) { return 1; }
    let n = normalAt(i);
    let reach = 1 / (3 * f32(v.coarse) / v.eye.scale * select(1.0, place.w, has(fan)) + 0.004);
    let end = select(2, 1, has(detailed));
    var sum = 0.0;
    var total = 0.0;
    for (var y = -1; y <= end; y++) {
        for (var x = -1; x <= end; x++) {
            let u = vec2i(cell) + vec2i(x, y);
            if (any(u < vec2i(0)) || any(u >= vec2i(v.film))) { continue; }
            let j = pixelOf(vec2u(u));
            let other = seenPlace(j, quick);
            if (other.w <= 0) { continue; }
            var weight = max(1 - abs(dot(n, other.xyz - place.xyz)) * reach, 0.0) * max(dot(n, normalAt(j)) - 0.5, 0.0) + select(0.0, 0.01, (x | y) == 0);
            if (has(detailed)) { weight *= select(1.0, 2.0, x == 0) * select(1.0, 2.0, y == 0); }
            sum += number(t.source, u32(u.y) * v.film.x + u32(u.x)) * weight;
            total += weight;
        }
    }
    return max(sum / total, leastContact);
}

fn grounded(contact: f32) -> f32 {
    let hidden = 1 - contact;
    return contact * (1 - 0.7 * hidden * hidden);
}

fn sightedFar(i: u32, quick: bool) -> f32 {
    var far = 0.0;
    if (quick) { far = farOf(liveWord(2, i)); } else { far = number(v.places, 4 * i + 3); }
    return select(1e6, far, far > 0);
}
