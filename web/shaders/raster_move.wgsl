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
    let step = 0.5 / f32(textureDimensions(shadow).x);
    return 0.25 * (textureSampleCompareLevel(shadow, comparison, uv + vec2f(step, step), q.z)
        + textureSampleCompareLevel(shadow, comparison, uv + vec2f(step, -step), q.z)
        + textureSampleCompareLevel(shadow, comparison, uv + vec2f(-step, step), q.z)
        + textureSampleCompareLevel(shadow, comparison, uv - vec2f(step, step), q.z));
}

fn viewDepth(at: vec2i) -> f32 {
    let d = textureLoad(depths, at, 0);
    return select((1 - d) * farPlane, nearPlane / max(d, 1e-8), has(fan));
}

fn contactTap(at: vec2i, delta: vec2i, center: vec2f, deep: f32, normal: vec3f) -> f32 {
    let other = viewDepth(at + delta);
    let dz = other - deep;
    let d = vec3f((vec2f(delta) * select(1.0, other, has(fan)) + center * dz) / v.eye.scale, dz);
    let square = dot(d, d);
    return max(dot(normal, d) * inverseSqrt(max(square, 1e-8)) - 0.06, 0.0) * unit(1 - square * 3);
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
    let short = i32(round(radius * 0.32));
    let long = i32(round(radius));
    let sum = contactTap(at, vec2i(short, 0), center, deep, normal) + contactTap(at, vec2i(-short, 0), center, deep, normal)
        + contactTap(at, vec2i(0, short), center, deep, normal) + contactTap(at, vec2i(0, -short), center, deep, normal)
        + contactTap(at, vec2i(long, long), center, deep, normal) + contactTap(at, vec2i(-long, -long), center, deep, normal)
        + contactTap(at, vec2i(long, -long), center, deep, normal) + contactTap(at, vec2i(-long, long), center, deep, normal);
    return max(0.35, 1 - sum * 0.19);
}

fn environment(d: vec3f, enclosed: bool, indirect: vec3f) -> vec3f {
    if (enclosed) { return indirect * (1 + 0.4 * d.z); }
    return around(v.ownKey, d);
}

fn rasterLight(at: vec2u, r: Ray, mark: u32) -> vec3f {
    let deep = viewDepth(vec2i(at));
    let distance = select(deep, deep * length(vec3f((vec2f(at) + 0.5 - v.eye.offset) / v.eye.scale, 1)), has(fan));
    let point = r.start + r.along * distance;
    let face = tagOfMark(mark).x & faceMask;
    let skin = skinAt(face);
    let view = -r.along;
    let sample = materialAt(skin, point, view, select(1.0, distance, has(fan)) / v.eye.scale);
    let m = sample.m;
    let p = sample.p;
    let n = m.normal;
    var room = skin.link & 0xfff;
    if (room == nowhere && has(indoors)) { room = roomAt(p + sample.geometric * 0.3, nowhere); }
    var dim = 1.0;
    if (has(indoors) && (room == nowhere || roomRow(room).enclosed == 0) && !withinHome(p, 0.9)) { dim = outdoors; }
    if (skin.paint >> 24 == Lamp) { return m.glow * dim * desk.balance; }
    let visibility = ambientVisibility(vec2i(at), sample.geometric, deep);
    let enclosed = room != nowhere && roomRow(room).enclosed != 0 && has(ceilings);
    let reflected = reflect(r.along, n);
    if (m.body == MirrorBody) { return stored(p, reflected, room) * vec3f(0.86, 0.88, 0.88) * desk.balance; }
    let indirect = roomIrradiance(p, m.plain, room);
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
    var lamps = vec3f(0);
    let list = sourcesOf(room);
    for (var k = 0u; k < list.y; k++) {
        let source = sourceAt(list.x + k);
        let to = source.place - p;
        let square = max(dot(to, to), 1e-8);
        let d = to * inverseSqrt(square);
        let slope = dot(n, d);
        if (slope <= 0 || dot(sample.geometric, d) <= 0) { continue; }
        if (source.kind == openWindow) {
            let area = max(0.25, source.power * 0.25);
            let share = unit(dot(d, source.outward)) * unit(0.5 + d.z * 2);
            lamps += mix(v.horizon, v.zenith, unit(d.z)) * (share * slope * source.power * windowShare / (square + area));
        } else {
            var gain = lampShare() * select(1.0, unit(d.z * 1.1), source.kind == ceilingLamp);
            if (source.kind == porchLamp) { gain = 9; }
            let power = source.outward * (gain * slope * source.power / (square + 0.4));
            lamps += power;
            if (shine > 0) { spec += tint * power * specular(view, d, n, max(0.28, m.rough), shine); }
        }
    }
    let diffuse = select(indirect, 0.84 * indirect + 0.22 * lamps * inversePi, list.y > 0);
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
    if (has(fan) && all((at & vec2u(15)) == vec2u(8))) {
        let value = luminance(light) * dim * sqrt(0.34 / max(luminance(m.colour), 0.03));
        atomicAdd(&desk.movingLevel, u32(clamp(log2(value + 1e-5) + 14, 0.0, 21.0) * 256));
        atomicAdd(&desk.movingCount, 1);
    }
    return light * dim;
}

@compute @workgroup_size(8, 8)
fn rasterMove(@builtin(global_invocation_id) id: vec3u) {
    let at = id.xy;
    if (any(at >= t.threads)) { return; }
    let i = at.y * t.threads.x + at.x;
    let previous = number(v.desk, 139);
    let initial = select(1.0, 4.0, has(night) && !has(overhead));
    let exposure = select(initial, previous, previous > 0);
    if (i == 0 && has(fan)) {
        let count = word(v.desk, 142);
        if (count > 0) {
            let mean = exp2(f32(word(v.desk, 141)) / (256 * f32(count)) - 14);
            let targetExposure = t.meter / (mean + 1e-4);
            desk.exposure = mix(exposure, clamp(targetExposure, exposure * 0.5, exposure * 2), 0.25);
        }
    }
    let r = sight(vec2f(at) + 0.5);
    let mark = textureLoad(marks, at, 0).x;
    let pane = textureLoad(panes, at, 0).x;
    var light = vec3f(0);
    if (mark != 0) {
        light = rasterLight(at, r, mark);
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
    if (pane != 0) {
        let skin = skinAt(tagOfMark(pane).x & faceMask);
        let fraction = fresnel(0.05, 1, abs(dot(skin.normal, r.along)));
        let tint = select(skin.tone, vec3f(0.93, 0.96, 0.955), skin.paint >> 24 == Glass);
        let direction = reflect(r.along, skin.normal);
        var image = around(v.ownKey, direction);
        if (has(indoors)) { image *= outdoors; }
        light = mix(light * tint, image, fraction);
    }
    let ink = vec3u(clamp(developedInk(light * exposure, at) + 0.5, vec3f(0), vec3f(255)));
    put(t.to, i, 0xff000000 | (ink.x << 16) | (ink.y << 8) | ink.z);
}
