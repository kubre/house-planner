@group(0) @binding(11) var depths: texture_depth_2d;
@group(0) @binding(12) var shadow: texture_depth_2d;
@group(0) @binding(13) var comparison: sampler_comparison;
@group(0) @binding(15) var panes: texture_2d<u32>;

@compute @workgroup_size(64)
fn filterProbes(@builtin(global_invocation_id) id: vec3u) {
    if (id.x >= t.threads.x) { return; }
    let g = gridAt(probeGrid(id.x));
    let i = id.x - g.first;
    let cell = vec3i(vec3u(i % g.wide, i / g.wide % g.deep, i / (g.wide * g.deep)));
    let last = vec3i(lastCell(g));
    var light: array<vec3f, 6>;
    var total = 0.0;
    for (var j = 0; j < 27; j++) {
        let delta = vec3i(j % 3, j / 3 % 3, j / 9) - 1;
        let c = cell + delta;
        if (any(c < vec3i(0)) || any(c > last)) { continue; }
        let k = g.first + (u32(c.z) * g.deep + u32(c.y)) * g.wide + u32(c.x);
        let weight = probeSky(k).y / f32(1 + dot(delta, delta));
        for (var side = 0u; side < 6; side++) {
            light[side] += probeLight(k, side) * weight;
        }
        total += weight;
    }
    for (var side = 0u; side < 6; side++) {
        putHalfFour(t.to, 12 * id.x + 2 * side, vec4f(light[side] / total, 0));
    }
}

fn sunVisibility(p: vec3f, n: vec3f) -> f32 {
    let bias = projection.texel * (0.25 + 1.25 * (1 - unit(dot(n, v.sun))));
    let q = sunPosition(p + bias * n);
    if (any(abs(q.xy) > vec2f(1)) || q.z < 0 || q.z > 1) { return 1; }
    let uv = q.xy * vec2f(0.5, -0.5) + 0.5;
    return textureSampleCompareLevel(shadow, comparison, uv, q.z);
}

fn viewDepth(at: vec2i) -> f32 {
    let d = textureLoad(depths, at, 0);
    return select((1 - d) * farPlane, nearPlane / max(d, 1e-8), has(fan));
}

fn ambientVisibility(at: vec2i, n: vec3f, deep: f32) -> f32 {
    let e = v.eye;
    let wide = has(fan);
    let side = select(-n.y, n.y, wide);
    let along = e.sine * n.x - e.cosine * side;
    let normal = vec3f(e.cosine * n.x + e.sine * side, e.rise * along - e.run * n.z,
        select(-1.0, 1.0, wide) * (e.run * along + e.rise * n.z));
    let center = select(vec2f(0), vec2f(at) + 0.5 - e.offset, wide);
    let radius = clamp(0.14 * e.scale / select(1.0, deep, wide), 2.0, 14.0);
    let step = i32(round(radius * 0.55));
    let x = select(-step, step, normal.x > 0);
    let y = select(-step, step, normal.y > 0);
    let other = vec3f(viewDepth(at + vec2i(x, 0)), viewDepth(at + vec2i(0, y)), viewDepth(at - vec2i(x, y)));
    let dz = other - deep;
    let scale = select(vec3f(1), other, wide);
    let dx = (vec3f(f32(x), 0, -f32(x)) * scale + center.x * dz) / e.scale;
    let dy = (vec3f(0, f32(y), -f32(y)) * scale + center.y * dz) / e.scale;
    let square = dx * dx + dy * dy + dz * dz;
    let facing = normal.x * dx + normal.y * dy + normal.z * dz;
    let shade = max(facing * inverseSqrt(max(square, vec3f(1e-8))) - 0.06, vec3f(0));
    return max(0.35, 1 - dot(shade, saturate(1 - square * 3)) * 0.46);
}

fn environment(d: vec3f, enclosed: bool, indirect: vec3f) -> vec3f {
    if (enclosed) { return indirect * (1 + 0.4 * d.z); }
    return around(v.ownKey, d);
}

fn reflectedLight(start: vec3f, direction: vec3f, mirror: bool, distance: f32) -> vec3f {
    let hit = nearest(start, direction, 400, canopyFace | clearFaces | shaftFace);
    if (hit.face == nothing) { return reflectedSky(direction); }
    let skin = skinAt(hit.face);
    let finish = skin.paint >> 24;
    if (finish == Lamp) { return linear(skin.paint) * vec3f(2.6, 2.1, 1.5); }
    let p = start + direction * hit.distance;
    let n = select(skin.normal, -skin.normal, dot(skin.normal, direction) > 0);
    var room = skin.link & 0xfff;
    if (room == nowhere && has(indoors)) { room = roomAt(p + n * 0.3, nowhere); }
    var light = roomIrradiance(p, n, room) * select(bounceShare, 1.0, mirror);
    let slope = dot(n, v.sun);
    if (has(sunny) && slope > 0) { light += v.sunlight * (slope * inversePi * sunVisibility(p, n)); }
    if (mirror) {
        let footprint = select(1.0, distance + hit.distance, has(fan)) / v.eye.scale;
        let m = materialAt(skin, p, -direction, footprint).m;
        return m.glow + m.colour * m.hollow * light;
    }
    return nightGlow(finish) + skin.tone * light;
}

fn travel(at: vec2u, deep: f32) -> f32 {
    if (!has(fan)) { return deep; }
    return deep * length(vec3f((vec2f(at) + 0.5 - v.eye.offset) / v.eye.scale, 1));
}

@compute @workgroup_size(8, 8)
fn meterMove(@builtin(global_invocation_id) id: vec3u) {
    let at = id.xy * 16 + 8;
    if (any(at >= v.eye.size)) { return; }
    let mark = textureLoad(marks, at, 0).x;
    if (mark == 0) { return; }
    let skin = skinAt(tagOfMark(mark).x & faceMask);
    let ray = sight(vec2f(at) + 0.5);
    let n = select(skin.normal, -skin.normal, dot(skin.normal, ray.along) > 0);
    let p = ray.start + ray.along * travel(at, viewDepth(vec2i(at)));
    var room = skin.link & 0xfff;
    if (room == nowhere && has(indoors)) { room = roomAt(p + n * 0.3, nowhere); }
    var light = roomIrradiance(p, n, room);
    let slope = dot(n, v.sun);
    if (has(sunny) && slope > 0) { light += v.sunlight * (slope * inversePi * sunVisibility(p, n)); }
    let value = luminance(light * desk.balance) * sqrt(0.34 * max(luminance(skin.tone), 0.03));
    atomicAdd(&desk.levels[u32(clamp((log2(value + 1e-5) + 14) * 6, 0.0, 127.0))], 1);
    atomicAdd(&desk.count, 1);
}

fn movingExposure() -> f32 {
    let previous = desk.exposure;
    let initial = select(1.0, 4.0, has(night) && !has(overhead));
    return select(initial, previous, previous > 0);
}

fn rasterLight(at: vec2u, r: Ray, skin: Skin) -> vec3f {
    let deep = viewDepth(vec2i(at));
    let distance = travel(at, deep);
    let point = r.start + r.along * distance;
    let view = -r.along;
    let sample = materialAt(skin, point, view, select(1.0, distance, has(fan)) / v.eye.scale);
    let m = sample.m;
    let p = sample.p;
    let n = m.normal;
    var room = skin.link & 0xfff;
    if (room == nowhere && has(indoors)) { room = roomAt(p + sample.geometric * 0.3, t.room); }
    let inside = room != nowhere && roomRow(room).enclosed != 0;
    var dim = 1.0;
    if (has(indoors) && !inside && !withinHome(p, 0.9)) { dim = outdoors; }
    if (skin.paint >> 24 == Lamp) { return m.glow * dim * desk.balance; }

    let enclosed = inside && has(ceilings);
    let reflected = reflect(r.along, n);
    var visibility = 1.0;
    if (!has(fan) || deep < hazeStart) { visibility = ambientVisibility(vec2i(at), sample.geometric, deep); }
    let indirect = roomIrradiance(p, m.plain, room) * select(1.0, 0.92, has(fan) && has(indoors));
    let facing = unit(dot(n, view));
    let metal = m.body == MetalBody;
    let shine = select(m.shine, 0.9, metal);
    let fraction = select(0.0, fresnel(shine, max(shine, (1 - m.rough) * (1 - m.rough)), facing), shine > 0);
    let tint = select(vec3f(1), m.colour, metal);
    var matte = select(m.colour * (1 - fraction) * m.hollow, vec3f(0), metal);
    if (m.body == ClothBody) { matte += mix(matte, tint, 0.12) * (clothSheen * (1 - facing) * (1 - facing) * facing); }
    var spec = vec3f(0);
    if (fraction > 0) {
        var image = indirect;
        if (m.rough < 0.4) { image = environment(reflected, enclosed, indirect); }
        spec = tint * image * fraction;
    }
    let diffuse = indirect * (1.0 - 0.065 * m.plain.z);
    var light = (matte * greyed(diffuse * desk.balance, 0.19) + spec * desk.balance) * visibility + m.glow * desk.balance;
    let slope = dot(n, v.sun);
    if (has(sunny) && slope > 0 && dot(sample.geometric, v.sun) > 0) {
        let strength = select(1.0, 0.22, has(studio) && !has(ceilings));
        let beam = v.sunlight * (strength * slope * sunVisibility(p, sample.geometric));
        var response = matte * inversePi;
        if (shine > 0) { response += tint * specular(view, v.sun, n, max(0.16, m.rough), shine); }
        light += beam * desk.balance * response;
    }
    if (has(fan) && distance > hazeStart) { light = mix(hazeColour(), light, exp(hazeRate * (hazeStart - distance))); }
    return light * dim;
}

fn rasterInk(light: vec3f, exposure: f32, at: vec2u) -> u32 {
    let ink = vec3u(clamp(developedInk(light * exposure, at) + 0.5, vec3f(0), vec3f(255)));
    return 0xff000000 | (ink.x << 16) | (ink.y << 8) | ink.z;
}

const reflectionFlag = 0x80000000u;

@compute @workgroup_size(8, 8)
fn rasterMove(@builtin(global_invocation_id) id: vec3u) {
    let at = id.xy;
    if (any(at >= t.threads)) { return; }
    let i = at.y * t.threads.x + at.x;
    let mark = textureLoad(marks, at, 0).x;
    let pane = textureLoad(panes, at, 0).x;
    if (mark == 0 && pane == 0 && !has(fan) && (v.rooms != 0 || !has(sunny))) {
        put(t.to, i, 0);
        return;
    }
    let r = sight(vec2f(at) + 0.5);
    var light = vec3f(0);
    if (mark != 0) {
        let face = tagOfMark(mark).x & faceMask;
        let skin = skinAt(face);
        let finish = skin.paint >> 24;
        if (finish == Mirror || finish == Glazed) {
            put(t.to, i, reflectionFlag | face);
            return;
        }
        light = rasterLight(at, r, skin);
    } else if (has(fan)) {
        light = skyPicture(r.along, pane == 0);
        if (pane == 0) { light *= select(select(1.0, 0.72, has(sunset)), select(0.3, 1.8, has(indoors)), has(night)); }
        if (has(indoors)) { light *= outdoors; }
    } else if (pane == 0) {
        var shade = 0.0;
        if (has(sunny) && v.rooms == 0 && r.along.z < 0) {
            let p = r.start + r.along * ((v.level - r.start.z) / r.along.z);
            shade = 0.31 * (1 - sunVisibility(p, vec3f(0, 0, 1)));
        }
        put(t.to, i, u32(shade * 255 + 0.5) << 24);
        return;
    }
    put(t.to, i, rasterInk(throughPane(light, pane, r), movingExposure(), at));
}

fn throughPane(light: vec3f, pane: u32, r: Ray) -> vec3f {
    if (pane != 0) {
        let skin = skinAt(tagOfMark(pane).x & faceMask);
        let fraction = fresnel(0.05, 1, abs(dot(skin.normal, r.along)));
        let tint = select(skin.tone, vec3f(0.93, 0.96, 0.955), skin.paint >> 24 == Glass);
        let direction = reflect(r.along, skin.normal);
        var image = around(v.ownKey, direction);
        if (has(indoors)) { image *= outdoors; }
        return mix(light * tint, image, fraction);
    }
    return light;
}

@compute @workgroup_size(8, 8)
fn reflectMove(@builtin(global_invocation_id) id: vec3u) {
    let origin = id.xy * 2;
    if (any(origin >= t.threads)) { return; }
    let first = origin.y * t.threads.x + origin.x;
    let last = first + select(0u, t.threads.x, origin.y + 1 < t.threads.y);
    let dx = u32(origin.x + 1 < t.threads.x);
    let tags = vec4u(word(t.to, first), word(t.to, first + dx), word(t.to, last), word(t.to, last + dx));
    if (all((tags & vec4u(~faceMask)) != vec4u(reflectionFlag))) { return; }
    var previous = nothing;
    var light = vec3f(0);
    for (var k = 0u; k < 4; k++) {
        let at = origin + vec2u(k & 1, k >> 1);
        if (any(at >= t.threads)) { continue; }
        let i = at.y * t.threads.x + at.x;
        let tag = tags[k];
        if ((tag & ~faceMask) != reflectionFlag) { continue; }
        let r = sight(vec2f(at) + 0.5);
        if (tag != previous) {
            let skin = skinAt(tag & faceMask);
            let deep = viewDepth(vec2i(at));
            let distance = travel(at, deep);
            let p = r.start + r.along * distance;
            let n = select(skin.normal, -skin.normal, dot(skin.normal, r.along) > 0);
            let mirror = skin.paint >> 24 == Mirror;
            let reflection = reflectedLight(nudge(p, n), reflect(r.along, n), mirror, distance);
            if (mirror) {
                light = reflection * vec3f(0.86, 0.88, 0.88);
                previous = nothing;
            } else {
                let gloss = glossOf(Glazed);
                let fraction = fresnel(gloss.x, 1, abs(dot(n, r.along)));
                light = mix(skin.tone * roomIrradiance(p, n, skin.link & 0xfff), reflection, fraction);
                previous = tag;
            }
            light *= desk.balance;
        }
        let pane = textureLoad(panes, at, 0).x;
        let color = throughPane(light, pane, r);
        put(t.to, i, rasterInk(color, movingExposure(), at));
    }
}
