struct Choice { source: u32, share: f32 }
struct Beacon { along: vec3f, power: vec3f, reach: f32, skip: u32, glossy: bool }
struct Moment { first: bool, picked: bool, cell: u32, gather: vec2f, light: vec2f, pick: vec2f, sun: vec2f }
struct Memory { soft: vec4f, gloss: vec4f, contact: f32 }
struct Spot { p: vec3f, geometric: vec3f, view: vec3f, facing: f32, m: Surface, room: u32, lamp: bool, skip: u32, through: vec3f, light: vec3f, travelled: f32 }
struct Reflection { light: vec3f, far: f32 }

@group(0) @binding(6) var marks: texture_2d<u32>;
@group(0) @binding(8) var skies: texture_2d_array<f32>;
@group(0) @binding(10) var heavens: sampler;

const hazeStart = 80.0;
const hazeRate = 0.00028;
const outdoors = 0.14;
const bounceShare = 0.56;
const windowShare = 2.0;
const relievedShare = 1.6;
const clearRough = 0.105;
const clothSheen = 0.55;
const canopyGlow = 0.13;
const leafGlow = vec3f(0.78, 0.9, 0.48);
const canopyTint = vec3f(0.8, 1, 0.5);
const dustBox = vec3f(13, 13, 8.5);
const beside = array<vec2i, 4>(vec2i(1, 0), vec2i(-1, 0), vec2i(0, 1), vec2i(0, -1));

fn withinHome(p: vec3f, margin: f32) -> bool {
    for (var i = 0u; i < v.rooms; i++) {
        let r = roomRow(i);
        if (r.enclosed != 0 && p.x > r.x - margin && p.y > r.y - margin && p.x < r.x + r.width + margin && p.y < r.y + r.depth + margin && p.z > r.base - margin && p.z < r.base + r.height) { return true; }
    }
    return false;
}

fn scannedSky(d: vec3f, level: f32) -> vec3f {
    let up = max(d.z, 0.0);
    let at = vec2f(bearing(d.y * v.sunward.x - d.x * v.sunward.y, dot(d.xy, v.sunward)) / circle, 2 * up / (up + 1));
    return textureSampleLevel(skies, heavens, at, select(0, 1, has(sunset)), level).xyz;
}

fn skyColour(d: vec3f) -> vec3f {
    if (d.z < 0) { return v.ground; }
    var c = mix(v.horizon, v.zenith, sqrt(d.z));
    if (has(night)) { return c; }
    if (has(scanned)) { c = scannedSky(d, 5) * select(vec3f(1.585, 1.608, 1.817), vec3f(0.951, 0.889, 1.036), has(sunset)); }
    let g = max(dot(d, v.sun), 0.0);
    return c + v.sunlight * (0.045 * g * g * g * g);
}
fn skyLight(d: vec3f) -> vec3f {
    let c = skyColour(d);
    if (has(night)) { return c; }
    return mix(c, vec3f(1.04, 1, 0.95) * luminance(c), 0.3);
}
fn studioShade(key: vec3f, d: vec3f) -> f32 {
    let g = max(dot(d, key), 0.0);
    return 0.36 + 0.38 * d.z + 2.35 * g * g * g * g;
}
fn studioLight(key: vec3f, d: vec3f) -> vec3f { return v.tint * select(studioShade(key, d), 0.38, d.z < 0); }
fn around(key: vec3f, d: vec3f) -> vec3f {
    if (has(studio)) { return studioLight(key, d); }
    return skyLight(d);
}

fn star(d: vec3f) -> f32 {
    let u = bearing(d.y, d.x) * 260;
    let s = d.z * 330;
    let h = hashOf(whole(u), whole(s));
    let a = fract(vec2f(u, s)) - 0.5;
    return select(0.0, f32((h >> 9) & 7) * 0.09, (h & 511) < 3 && dot(a, a) < 0.1);
}

fn hazeColour() -> vec3f { return v.horizon * select(vec3f(0.52, 0.57, 0.6), vec3f(0.62), has(night) || has(sunset)); }

fn daylight() -> vec3f { return v.sunlight * (max(v.sun.z, 0.0) * inversePi) + v.horizon * 0.5; }

fn hills(way: vec2f, slope: f32, rise: f32) -> vec4f {
    let far = vec4f(42000, 15000, 5600, 1700);
    let tall = vec4f(0.088, 0.05, 0.027, 0.008);
    let turns = vec4f(2.3, 3.4, 5.2, 9);
    let haze = vec4f(0.72, 0.46, 0.22, 0.05);
    let high = vec3f(0.075, 0.12, 0.085);
    let low = vec3f(0.042, 0.066, 0.02);
    let light = daylight();
    let air = mix(hazeColour(), v.zenith, select(0.3, 0.0, has(night)));
    let facing = select(0.86 - 0.3 * dot(way, v.sun.xy), 1.0, has(night));
    var c = vec3f(0);
    var clear = 1.0;
    for (var i = 3; i >= 0 && clear > 0; i--) {
        let base = -rise / far[i];
        if (slope < base || slope > base + tall[i] * 1.33 + 0.012) { continue; }
        var crest = tall[i] * (0.2 + 1.2 * layered1(way.x * turns[i] + f32(i) * 9, way.y * turns[i], 4));
        if (i > 1) {
            let fine = select(62.0, 170.0, i == 2);
            crest += select(0.012, 0.0024, i == 2) * layered1(way.x * fine, way.y * fine + 4, 3);
        }
        let cover = eased(-0.0007, 0.0007, base + crest - slope);
        if (cover == 0) { continue; }
        let part = (slope - base) / crest;
        let at = way * (1 + slope) * select(select(34.0, 120.0, i == 2), 210.0, i == 3);
        let rough = layered1(at.x, at.y, 3);
        var open = 0.0;
        if (i != 3) { open = eased(0.5, 0.62, layered1(at.x * 0.13 + 5, at.y * 0.13, 2) + 0.12 - 0.2 * part); }
        let tone = mix(mix(high, low, haze.x - haze[i]), vec3f(0.16, 0.2, 0.07), open * 0.75) * (facing * (0.5 + (1 - open * 0.6) * (rough - 0.44) * 1.7 + 0.45 * part));
        c += mix(tone * light, air, haze[i] + (1 - haze[i]) * 0.35 * (1 - part) * select(1.0, 0.0, i == 3)) * (clear * cover);
        clear *= 1 - cover;
    }
    return vec4f(c, clear);
}

fn distantGround(d: vec3f, slope: f32, rise: f32) -> vec3f {
    let far = rise / max(-slope, 1e-5);
    let p = v.eye.place + d * (rise / max(-d.z, 1e-5));
    let tone = lawn(vec3f(0.195, 0.235, 0.13), p, far / v.eye.scale / max(-slope * 8, 0.1));
    return mix(tone * daylight(), hazeColour(), 1 - exp(min(hazeRate * (hazeStart - far), 0.0)));
}

fn clouds(d: vec3f, steps: u32, octaves: u32) -> vec4f {
    var clear = 1.0;
    var bright = 0.0;
    for (var k = 0u; k < steps && clear > 0.02; k++) {
        let height = (f32(k) + 0.5) / f32(steps);
        let reach = (1 + 0.22 * height) * 1.25 / (d.z + 0.14);
        let body = layered1(d.x * reach + 7.3, d.y * reach + 2.1, octaves);
        let part = eased(0.0, 0.15, body - 0.48 - 0.13 * height * height) * min(5.0 / f32(steps), 1.0);
        bright += clear * part * (0.2 + 0.8 * height + 1.6 * (body - 0.55));
        clear *= 1 - part;
    }
    let cover = 1 - clear;
    return vec4f(mix(v.horizon * vec3f(0.44, 0.5, 0.6), v.sunlight * 0.23 + v.horizon * 0.28, unit(1.25 * bright / max(cover, 1e-3) - 0.2)), cover);
}

fn skyPicture(d: vec3f, direct: bool) -> vec3f {
    let level = sqrt(d.x * d.x + d.y * d.y + 1e-9);
    let slope = d.z / level;
    let rise = max(v.eye.place.z - v.level, 1.0);
    let way = d.xy / level;
    if (slope < -rise / 1700) { return distantGround(d, slope, rise); }
    var land = vec4f(0, 0, 0, 1);
    if (slope < 0.13) { land = hills(way, slope, rise); }
    if (land.w <= 0) { return land.xyz; }
    let up = max(d.z, 0.0);
    let dark = has(night);
    let real = has(scanned) && !dark;
    var c = v.horizon;
    if (dark) { c = mix(v.horizon, v.zenith, sqrt(up)); }
    else if (real) { c = scannedSky(d, select(2.0, max(log2(489 / v.eye.scale), 0.0), direct)); }
    else {
        let g = max(dot(d, v.sun), 0.0);
        c = mix(v.horizon * vec3f(0.6, 0.74, 0.9), v.zenith * vec3f(0.3, 0.52, 0.8), 1 - exp(-5 * up)) + v.sunlight * (0.03 * g * g * g * g + 0.022 * exp(-14 * up));
    }
    if (up > 0.02) {
        var cloud = vec4f(0);
        if (!real) { cloud = clouds(d, select(3u, 8u, direct), select(3u, 4u, direct)); }
        c = mix(c, cloud.xyz, cloud.w * eased(0.02, 0.13, up) * select(0.94, 0.5, dark));
        let g = dot(d, v.sun);
        if (dark) {
            if (direct) { c += vec3f(0.5, 0.55, 0.7) * star(d) * (1 - cloud.w); }
        } else if (g > 0.93) {
            c += v.sunlight * (select(0.34, 0.12, real) * exp(220 * log(g)));
            if (direct && g > 0.99985) { c += v.sunlight * 6; }
        }
    }
    return land.xyz + c * land.w;
}

fn reflectedSky(d: vec3f) -> vec3f {
    if (has(studio)) { return studioLight(v.key, d); }
    return skyPicture(d, false);
}

fn sourcesOf(room: u32) -> vec2u {
    if (room == nowhere) { return vec2u(0, v.porch); }
    let r = roomRow(room);
    return vec2u(r.first, r.count);
}

fn lampShare() -> f32 { return select(0.5, 1.0, has(night) || has(sunset)); }

fn weightOf(k: u32, p: vec3f, n: vec3f) -> f32 {
    let s = sourceAt(k);
    let to = s.place - p;
    let square = dot(to, to);
    if (s.kind <= roomLamp) { return max(dot(to, n) / sqrt(max(square, 1e-12)) + 0.12, 0.0) * s.power / (square + 0.6) * 0.8 * lampShare(); }
    if (s.kind == openWindow) {
        let size = 1 / sqrt(max(square, 1e-12));
        let facing = dot(to, s.outward) * size;
        return (max(facing, 0.0) + 0.05) * max(dot(to, n) * size + min(s.span * size, 0.6), 0.0) * s.power / (square + 1) * v.horizon.y * windowShare;
    }
    return select(0.0, s.power * 6 / (square + 0.4), square < 3000 && dot(to, n) > 0);
}

fn choose(list: vec2u, p: vec3f, n: vec3f, pick: f32) -> Choice {
    let count = min(list.y, 32);
    var total = 0.0;
    for (var i = 0u; i < count; i++) { total += weightOf(list.x + i, p, n); }
    if (!(total > 0)) { return Choice(0, 0); }
    var left = pick * total;
    for (var i = 0u; i < count; i++) {
        let weight = weightOf(list.x + i, p, n);
        if (i + 1 == count || left < weight) {
            if (weight > 0) { return Choice(list.x + i, total / weight); }
            return Choice(list.x + i, 0);
        }
        left -= weight;
    }
    return Choice(0, 0);
}

fn beaconOf(k: u32, p: vec3f, u: vec2f, lift: f32) -> Beacon {
    let s = sourceAt(k);
    let dark = Beacon(vec3f(0, 0, 1), vec3f(0), 0, 0, true);
    if (s.kind <= roomLamp) {
        let radius = s.span * sqrt(u.x);
        let to = s.place + vec3f(radius * cos(circle * u.y), radius * sin(circle * u.y), select(0.3 * (lift - 0.5), 0, s.kind == ceilingLamp)) - p;
        let square = max(dot(to, to), 1e-12);
        let far = sqrt(square);
        let along = to / far;
        let power = lampShare() * s.power / (square + 0.05) * select(1.0, unit(along.z * 1.1), s.kind == ceilingLamp);
        return Beacon(along, s.outward * power, far - s.cut, canopyFace | glassFace | lampFace, true);
    }
    if (s.kind == openWindow) {
        let to = s.place + s.along * (2 * u.x - 1) + vec3f(0, 0, s.rise * (2 * u.y - 1)) - p;
        let square = max(dot(to, to), 1e-12);
        let along = to / sqrt(square);
        let facing = dot(along, s.outward);
        if (facing <= 0 || along.z <= -0.01) { return dark; }
        return Beacon(along, skyLight(along) * (s.power * facing / (square + 0.25) * windowShare), 2000, canopyFace | glassFace | leafFace, false);
    }
    let to = s.place - p;
    let square = max(dot(to, to), 1e-12);
    let far = sqrt(square);
    if (square >= 3000) { return dark; }
    return Beacon(to / far, s.outward * (s.power * 9 / (square + 0.4)), max(far - 0.5, 0.0), lampFace | glassFace, true);
}

fn reaches(b: Beacon, p: vec3f, n: vec3f, skip: u32) -> bool { return b.reach <= 0 || !blocked(nudge(p, n), b.along, b.reach, b.skip | skip); }

fn openness(p: vec3f) -> f32 {
    let g = gridAt(0);
    let last = vec2f(vec2u(g.wide - 1, g.deep - 1));
    let at = clamp((p.xy - g.start.xy) / g.step.xy, vec2f(0), last);
    let cell = max(min(floor(at), last - 1), vec2f(0));
    let part = at - cell;
    var sum = 0.0;
    var total = 0.0;
    for (var k = 0u; k < 4; k++) {
        let sky = probeSky(g.first + (u32(cell.y) + (k >> 1)) * g.wide + u32(cell.x) + (k & 1));
        let weight = select(1 - part.x, part.x, (k & 1) != 0) * select(1 - part.y, part.y, (k >> 1) != 0) * sky.y;
        sum += weight * sky.x;
        total += weight;
    }
    if (total > 0) { return sum / total; }
    return 0;
}

fn nightGlow(finish: u32) -> vec3f {
    if (has(night) && finish == Window) { return vec3f(0.294, 0.1793, 0.0794); }
    if (has(night) && finish == Frosted) { return vec3f(0.24, 0.168, 0.0912); }
    return vec3f(0);
}

fn bounced(start: vec3f, along: vec3f, hit: Hit, skip: u32) -> vec3f {
    let skin = skinAt(hit.face);
    let finish = skin.paint >> 24;
    if (finish == Lamp) { return vec3f(0); }
    let p = start + along * hit.distance;
    let n = select(skin.normal, -skin.normal, dot(skin.normal, along) > 0);
    var arriving = vec3f(0);
    if (has(lit)) { arriving = stored(p, n, skin.link & 0xfff) * bounceShare; }
    let slope = dot(n, v.sun);
    if (has(sunny) && slope > 0) {
        if (!blocked(nudge(p, n), v.sun, 2000, (skip & shaftFace) | glassFace)) { arriving += v.sunlight * (slope * inversePi); }
    }
    let light = nightGlow(finish) + skin.tone * arriving;
    let value = luminance(light);
    let most = select(select(9.0, 4.0, has(ceilings)), 3.0, has(night));
    if (value > most) { return light * (most / value); }
    return light;
}

fn openSky(d: vec3f, room: u32) -> vec3f {
    if (room == nowhere || roomRow(room).portal == 0) { return around(v.key, d); }
    return select(v.ground, vec3f(0), d.z > 0);
}

fn axisOf(k: u32) -> vec3f {
    var a = vec3f(0);
    a[k >> 1] = select(1.0, -1.0, (k & 1) != 0);
    return a;
}

fn directLight(p: vec3f, n: vec3f, room: u32, pick: f32, u: vec2f) -> vec3f {
    let c = choose(sourcesOf(room), p, n, pick);
    if (c.share <= 0) { return vec3f(0); }
    let b = beaconOf(c.source, p, u, pick);
    let slope = dot(b.along, n);
    if (slope <= 0 || luminance(b.power) <= 0) { return vec3f(0); }
    if (!reaches(b, p, n, shaftFace)) { return vec3f(0); }
    return b.power * (slope * c.share * inversePi);
}

fn probeGrid(index: u32) -> u32 {
    var grid = 0u;
    var g = gridAt(0);
    while (grid + 1 < v.grids && index >= g.first + g.wide * g.deep * g.high) {
        grid++;
        g = gridAt(grid);
    }
    return grid;
}

fn bakeProbe(index: u32) {
    let grid = probeGrid(index);
    let g = gridAt(grid);
    let i = index - g.first;
    let room = select(grid - 1, nowhere, grid == 0);
    let skip = shaftFace | canopyFace | clearFaces;
    let p = g.start + g.step * vec3f(vec3u(i % g.wide, i / g.wide % g.deep, i / (g.wide * g.deep)));
    var light: array<vec3f, 6>;
    var reach: array<f32, 6>;
    var confined = false;
    if (grid == 0) { confined = roomAt(p, nowhere) != nowhere; }
    var tight = true;
    for (var k = 0u; k < 6; k++) {
        reach[k] = nearest(p, axisOf(k), 100, skip).distance;
        if (reach[k] > 3.2) { tight = false; }
    }
    for (var k = 0u; k < 6; k += 2) {
        if (reach[k] + reach[k + 1] < 1) { confined = true; }
    }
    var distances = 0.0;
    var sky = 0.0;
    let count = f32(t.count);
    for (var j = 0u; j < t.count; j++) {
        let rise = 1 - f32(2 * j + 1) / count;
        let level = sqrt(1 - rise * rise);
        let turn = f32(j) * 2.3999632 + f32(t.step);
        let d = vec3f(level * cos(turn), level * sin(turn), rise);
        let hit = nearest(p, d, 2000, skip);
        var arriving = vec3f(0);
        if (hit.face == nothing) {
            arriving = openSky(d, room);
            if (rise > 0) { sky += 4 * rise * select(1.0, studioShade(v.key, d) / 1.245, v.rooms > 0); }
        } else {
            arriving = bounced(p, d, hit, skip);
            if (!has(lit)) {
                let skin = skinAt(hit.face);
                let n = select(skin.normal, -skin.normal, dot(skin.normal, d) > 0);
                let s = chance(j, 5);
                arriving += skin.tone * directLight(p + d * hit.distance, n, skin.link & 0xfff, s.x, vec2f(s.y, chance(j, 6).x));
            }
        }
        distances += min(hit.distance, 4.0);
        for (var k = 0u; k < 3; k++) { light[k * 2 + select(1u, 0u, d[k] > 0)] += arriving * (abs(d[k]) * 4 / count); }
    }
    let list = sourcesOf(room);
    let tries = t.count / 12;
    for (var s = 0u; s < min(list.y, 32); s++) {
        for (var j = 0u; j < tries; j++) {
            let b = beaconOf(list.x + s, p, chance(j, 7 + s), (f32(j) + 0.5) / f32(tries));
            if (luminance(b.power) <= 0) { continue; }
            if (!reaches(b, p, b.along, shaftFace)) { continue; }
            for (var k = 0u; k < 3; k++) { light[k * 2 + select(1u, 0u, b.along[k] > 0)] += b.power * (abs(b.along[k]) * inversePi / f32(tries)); }
        }
    }
    let at = 15 * index;
    for (var k = 0u; k < 3; k++) {
        let a = light[2 * k];
        let b = light[2 * k + 1];
        put(t.to, at + 3 * k, halves(a.xy));
        put(t.to, at + 3 * k + 1, halves(vec2f(a.z, b.x)));
        put(t.to, at + 3 * k + 2, halves(b.yz));
        put(t.to, at + 9 + k, halves(vec2f(reach[2 * k], reach[2 * k + 1])));
    }
    let high = vec3f(luminance(light[0]), luminance(light[2]), luminance(light[4]));
    let low = vec3f(luminance(light[1]), luminance(light[3]), luminance(light[5]));
    put(t.to, at + 12, halves(vec2f(sky / count, select(1.0, 0.004, confined || tight || distances / count < 1))));
    putHalfFour(t.to, at + 13, vec4f((high - low) * 0.5, dot(high + low, vec3f(1.0 / 6))));
}

fn save(i: u32, x: Pixel, first: bool) {
    if (live) {
        let glossy = most3(x.shine.xyz) > 0;
        let open = most3(x.open.xyz) > 0;
        let further = x.beyond > 0 && !glossy;
        var kept = u32(min(x.open.w, 5.0) * 102 + 0.5) << 6;
        if (has(fan)) { kept = select(0, x.lean, first); }
        setLiveWord(0, i, joined(x.sharp.xyz));
        setLiveWord(1, i, joined(x.cover.xyz));
        setLiveWord(2, i, u32(x.cover.w + 0.5) | select(0u, 8u, x.sharp.w > 1.5) | select(0u, 16u, glossy) | select(0u, 32u, open) | kept | select(0u, 0x8000u, further) | (halves(vec2f(0, x.place.w)) & 0xffff0000));
        if (glossy) { setLiveWord(3, i, joined(x.shine.xyz)); }
        else if (further) { setLiveWord(3, i, bitcast<u32>(x.beyond)); }
        if (open) { setLiveWord(4, i, joined(x.open.xyz)); }
        if (!first) { put(v.leans, i, x.lean); }
        else {
            put(v.normals, i, packedNormal(x.normal));
            if (x.place.w > 0) { putTriple(v.places, 3 * i, x.place.xyz); }
        }
        return;
    }
    let n = pixelCount();
    putFour(v.planes, 4 * i, x.sharp);
    putFour(v.planes, 4 * (n + i), x.cover);
    putFour(v.planes, 4 * (2 * n + i), x.soft);
    putFour(v.planes, 4 * (3 * n + i), x.gloss);
    putFour(v.planes, 4 * (4 * n + i), x.shine);
    putFour(v.planes, 4 * (5 * n + i), x.open);
    put(v.leans, i, x.lean);
    if (first) {
        putFour(v.places, 4 * i, x.place);
        put(v.normals, i, packedNormal(x.normal));
    }
}

fn sunAt(u: vec2f, spread: f32) -> vec3f { return normalize(v.sun + disc(basis(v.sun), spread * sqrt(u.x), u.y)); }

fn remembered(place: vec3f, seen: vec3f, n: vec3f) -> Memory {
    let none = Memory(vec4f(0), vec4f(0), 0);
    if (v.most == 0) { return none; }
    let q = seen - v.past.place;
    let wide = has(pastFan);
    let sine = v.past.sine;
    let cosine = v.past.cosine;
    let side = select(-sine, sine, wide);
    let along = select(q.x * sine + q.y * cosine, q.x * sine - q.y * cosine, wide);
    let far = along * v.past.run + q.z * v.past.rise;
    if (wide && far < 0.01) { return none; }
    let scale = v.past.scale / select(1.0, far, wide);
    let p = vec2f(q.x * cosine + q.y * side, along * v.past.rise - q.z * v.past.run) * scale + v.past.offset + 0.5;
    if (!(all(p >= vec2f(0)) && all(p < vec2f(v.past.size) + 1))) { return none; }
    let at = vec2u(p);
    let part = p - vec2f(at);
    let cell = select(1.0, length(q), wide) / v.past.scale + 0.01;
    var total = 0.0;
    var contact = 0.0;
    var sum = vec4f(0);
    var gloss = vec4f(0);
    for (var k = 0u; k < 4; k++) {
        let u = at + vec2u(k & 1, k >> 1);
        if (any(u < vec2u(3)) || any(u + 2 > v.past.size)) { continue; }
        let i = 8 * ((u.y - 1) * v.past.size.x + u.x - 1);
        let light = halfFour(v.trails, i + 4);
        if (light.w < 0 || dot(unpackedNormal(word(v.trails, i + 3)), n) < 0.9 || abs(dot(triple(v.trails, i) - place, n)) > cell) { continue; }
        let share = select(1 - part.x, part.x, (k & 1) != 0) * select(1 - part.y, part.y, (k >> 1) != 0);
        let mirrored = halfFour(v.trails, i + 6);
        sum += light * share;
        if (mirrored.w > 0) { gloss += vec4f(mirrored.xyz, 1) * share; }
        contact += abs(mirrored.w) * share;
        total += share;
    }
    if (total < 0.05 || sum.w <= 0) { return none; }
    let light = sum / total;
    let weight = min(light.w, v.most);
    var shine = vec4f(0);
    if (gloss.w > 0) { shine = vec4f(gloss.xyz * (weight / gloss.w), weight); }
    return Memory(vec4f(light.xyz * select(weight * contact / total, weight, live), weight), shine, contact / total);
}

fn leafSlope(slope: f32) -> f32 { return 0.2 + select(-0.3, 0.6, slope > 0) * slope; }

fn lampLight(a: Spot, c: Moment) -> vec4f {
    let choice = choose(sourcesOf(a.room), a.p, a.m.plain, c.pick.x);
    if (choice.share <= 0) { return vec4f(0); }
    let b = beaconOf(choice.source, a.p, c.light, c.gather.x);
    var slope = dot(b.along, a.m.plain);
    if (a.m.body == LeafBody) { slope = leafSlope(slope); }
    if (slope <= 0 || luminance(b.power) <= 0 || dot(b.along, a.geometric) <= 0) { return vec4f(0); }
    if (!reaches(b, a.p, a.geometric, a.skip)) { return vec4f(0); }
    let metal = a.m.body == MetalBody;
    var gloss = 0.0;
    if (b.glossy && a.m.rough > 0.09 && (a.m.shine > 0 || metal)) { gloss = 3.1415927 * specular(a.view, b.along, a.m.plain, a.m.rough, select(a.m.shine, 0.9, metal)); }
    return vec4f(b.power * (slope * inversePi * choice.share), gloss);
}

fn arrivingAt(start: vec3f, d: vec3f, room: u32, skip: u32, mirrored: bool) -> vec3f {
    let hit = nearest(start, d, 2000, skip);
    if (hit.face != nothing) { return bounced(start, d, hit, skip); }
    if (mirrored) { return reflectedSky(d); }
    return openSky(d, room);
}

fn mirrorImage(start: vec3f, d: vec3f, skip: u32) -> Reflection {
    let hit = nearest(start, d, 400, skip);
    if (hit.face == nothing) { return Reflection(reflectedSky(d), 4000); }
    let paint = skinAt(hit.face).paint;
    if (paint >> 24 == Lamp) { return Reflection(linear(paint) * vec3f(2.6, 2.1, 1.5), hit.distance); }
    return Reflection(bounced(start, d, hit, skip), hit.distance);
}

fn glance(start: vec3f, d: vec3f, skip: u32) -> vec3f {
    let hit = nearest(start, d, 300, skip | canopyFace | clearFaces);
    if (hit.face != nothing) { return linear(skinAt(hit.face).paint) * select(0.8, 0.3, has(ceilings)); }
    if (has(ceilings) || v.rooms > 0) { return around(v.ownKey, d); }
    return skyPicture(d, false);
}

fn backdrop(s: Moment, x: ptr<function, Pixel>, start: vec3f, d: vec3f, bounce: u32, through: vec3f, light: vec3f, skip: u32) {
    let wide = has(fan);
    if (s.first) {
        (*x).normal = select(vec3f(0, 0, -1), vec3f(0), wide);
        (*x).place = vec4f(0, 0, 0, -1);
    }
    (*x).sharp.w += 1;
    if (wide) {
        var c = skyPicture(d, bounce == 0);
        if (bounce == 0) { c *= select(select(1.0, 0.72, has(sunset)), select(0.3, 1.8, has(indoors)), has(night)); }
        if (has(indoors)) { c *= outdoors; }
        (*x).open += vec4f(light + through * c, 0);
        (*x).cover.w += 1;
        return;
    }
    var shade = 1.0;
    if (bounce == 0 && skip != 0 && d.z < 0) {
        let p = start + d * ((v.level - start.z) / d.z);
        let above = p + vec3f(0, 0, 0.002);
        let bright = has(sunny) && v.rooms == 0;
        let ignored = shaftFace | canopyFace;
        var sun = v.sun;
        if (!live && !s.first) {
            if (bright) { sun = sunAt(s.sun, 0.02); }
            let up = hemisphere(vec3f(0, 0, 1), s.gather);
            shade = groundShade(above, up, ignored);
        } else if (!live) {
            let g = gridAt(0);
            let low = g.start.xy;
            let high = low + g.step.xy * vec2f(vec2u(g.wide - 1, g.deep - 1));
            let away = max(low - p.xy, p.xy - high);
            let fade = 1 - unit(max(away.x, away.y) / 24);
            shade = 1 - (1 - unit(openness(p))) * fade * fade * 0.88;
        }
        if (bright) {
            shade *= 0.5;
            if (!blocked(above, sun, 2000, ignored)) { shade += 0.5; }
        }
    }
    (*x).open.w += shade;
}

fn groundShade(above: vec3f, up: vec3f, ignored: u32) -> f32 {
    if (blocked(above, up, 400, ignored)) { return 0.12; }
    return select(1.0, studioShade(v.ownKey, up) / 1.245, v.rooms > 0);
}

fn expect(a: Spot, seen: vec3f, glossy: bool, first: bool, u: vec2f, soft: ptr<function, vec4f>, gloss: ptr<function, vec4f>) -> f32 {
    let n = a.m.plain;
    var kept = Memory(vec4f(0), vec4f(0), 0);
    if ((*soft).w == 0) {
        if (first) { kept = remembered(a.p, seen, n); }
        if (kept.soft.w > 0) { *soft = kept.soft; }
        else { *soft = vec4f(stored(a.p, n, a.room) * v.prior, v.prior); }
    }
    if (glossy && (*gloss).w == 0) {
        let mirrored = glossyDirection(a.view, n, a.m.rough, u);
        var image = vec3f(0);
        if (dot(mirrored, a.geometric) > 0) { image = mirrorImage(nudge(a.p, a.geometric), mirrored, canopyFace | clearFaces | a.skip).light; }
        else { image = stored(a.p, n, a.room); }
        if (kept.gloss.w > 0) { *gloss = kept.gloss + vec4f(image, 1); }
        else { *gloss = vec4f(image * v.prior, v.prior); }
    }
    return kept.contact;
}

fn gather(s: Moment, a: Spot, glossy: bool, reflected: f32, soft: ptr<function, vec4f>, gloss: ptr<function, vec4f>) {
    let n = a.m.plain;
    let skip = canopyFace | clearFaces | a.skip;
    let odds = select(select(0.0, clamp(reflected, 0.12, 0.85), glossy), 1.0, a.m.body == MetalBody);
    let lamp = lampLight(a, s);
    let diffuse = s.pick.y >= odds;
    if (!diffuse && !glossy) { return; }
    var d = vec3f(0);
    var light = lamp.xyz;
    if (diffuse) { d = hemisphere(n, s.gather); }
    else {
        d = glossyDirection(a.view, n, a.m.rough, s.gather);
        light *= lamp.w / max(reflected, 0.02);
    }
    let up = dot(d, a.geometric) > 0;
    if (up || (diffuse && a.m.body == LeafBody)) { light += arrivingAt(nudge(a.p, select(-a.geometric, a.geometric, up)), d, a.room, skip, !diffuse); }
    if (diffuse) { *soft += vec4f(light, 1); }
    else { *gloss += vec4f(light, 1); }
}

fn lightUp(s: Moment, x: ptr<function, Pixel>, a: Spot, lean: vec2f) {
    let m = a.m;
    let n = m.normal;
    let through = a.through;
    let metal = m.body == MetalBody;
    var dim = 1.0;
    if (has(indoors) && (a.room == nowhere || roomRow(a.room).enclosed == 0)) {
        if (!withinHome(a.p, 0.9)) { dim = outdoors; }
    }
    let smoothness = 1 - m.rough;
    var reflected = 0.0;
    if (metal) { reflected = 1; }
    else if (m.shine > 0) { reflected = fresnel(m.shine, max(select(smoothness * smoothness, smoothness, m.rough > 0.4), m.shine), a.facing); }
    let tint = select(through, through * m.colour, metal);
    var extra = a.light + through * m.glow;
    var matte = select(through * m.colour * ((1 - reflected) * dim), vec3f(0), metal || a.lamp);
    let crisp = m.rough < clearRough;
    let plain = m.rough > 0.4 && !metal;
    let glossy = !crisp && !plain && reflected > 0;
    if (plain) { matte += tint * (reflected * dim); }
    if (m.body == ClothBody) {
        let rim = 1 - a.facing;
        matte += mix(matte, tint * dim, 0.12) * (clothSheen * rim * rim * a.facing);
    }
    matte *= m.hollow;
    var softened = matte;
    var sheen = 1.0;
    if (m.raised) {
        let way = leaning(a.p + m.plain * 0.3, a.room);
        let level = 0.3 * way.w + 1e-6;
        let before = reflect(-a.view, m.plain);
        softened = matte * clamp(1 + relievedShare * dot(way.xyz, n - m.plain) / max(way.w + dot(way.xyz, m.plain), level), 0.5, 1.6);
        sheen = clamp(1 + relievedShare * 1.5 * dot(way.xyz, reflect(-a.view, n) - before) / max(way.w + 1.5 * dot(way.xyz, before), level), 0.4, 1.8);
    }
    (*x).cover += vec4f(softened, 1);
    if (glossy && !a.lamp) { (*x).shine += vec4f(tint * (reflected * dim * sheen), 0); }
    var agrees = true;
    if (s.first) {
        (*x).normal = m.plain;
        (*x).place = vec4f(a.p, a.travelled);
        if (live && s.picked) {
            let at = pixelCount() * 5 + s.cell * 4;
            put(v.planes, at, packedNormal(a.geometric));
            put(v.planes, at + 1, packedNormal(a.view));
            put(v.planes, at + 2, a.room | (u32(m.rough * 255 + 0.5) << 12) | (m.body << 20) | (u32(glossy) << 24) | (u32(a.lamp) << 25) | (u32(a.skip != 0) << 26));
            put(v.planes, at + 3, pack2x16unorm(vec2f(reflected, m.shine)));
        }
    } else if ((*x).place.w > 0) {
        let cell = select(1.0, a.travelled, has(fan)) / v.eye.scale;
        agrees = abs(dot(a.p - (*x).place.xyz, (*x).normal)) < cell + 0.01 && dot(a.geometric, (*x).normal) > 0.5;
        if (!agrees) { (*x).lean += 1u << select(select(24u, 16u, lean.y < 0), select(8u, 0u, lean.x < 0), abs(lean.x) > abs(lean.y)); }
    }
    (*x).sharp.w += 1;
    if (a.lamp) {
        (*x).sharp += vec4f(extra * dim, 0);
        return;
    }
    let outside = nudge(a.p, a.geometric);
    if (crisp && reflected > 0) {
        var mirrored = reflect(-a.view, n);
        if (!live && m.rough > 0.05) { mirrored = glossyDirection(a.view, n, m.rough, s.gather * vec2f(0.2, 1)); }
        if (m.body == WindowBody && !has(fan)) { mirrored.z = abs(mirrored.z); }
        var far = 0.0;
        if (dot(mirrored, a.geometric) > 0) {
            let image = mirrorImage(outside, mirrored, canopyFace | clearFaces | a.skip);
            far = image.far;
            extra += tint * image.light * (reflected * sheen);
        }
        if (s.first) { (*x).beyond = far; }
    }
    var soft = (*x).soft;
    var gloss = (*x).gloss;
    if (!live && agrees) { _ = expect(a, a.p, glossy, s.first, s.gather, &soft, &gloss); }
    if (has(sunny)) {
        var sun = v.sun;
        if (!live && !s.first) { sun = sunAt(s.sun, 0.011); }
        let side = dot(a.geometric, sun);
        let leafy = m.body == LeafBody;
        var slope = dot(n, sun);
        if (leafy) { slope = leafSlope(slope); }
        var bright = slope > 0 && (side > 0 || leafy);
        if (bright) { bright = !blocked(select(outside, nudge(a.p, -a.geometric), side < 0), sun, 2000, shaftFace | glassFace); }
        if (bright) {
            let beam = v.sunlight * select(vec3f(slope), leafGlow * slope, leafy && side < 0);
            var seen = matte * beam * inversePi;
            if (m.rough > 0.09 && reflected > 0) { seen += tint * beam * (specular(a.view, sun, n, m.rough, select(m.shine, 0.9, metal)) * dim); }
            extra += seen / dim;
        } else if (leafy && a.room == nowhere) { extra += matte * canopyTint * v.sunlight * (canopyGlow * inversePi / dim); }
    }
    (*x).sharp += vec4f(extra * dim, 0);
    if (!live && agrees) { gather(s, a, glossy, reflected, &soft, &gloss); }
    (*x).soft = soft;
    (*x).gloss = gloss;
}

fn turnedTo(view: vec3f, n: vec3f, other: vec3f) -> vec3f {
    let facing = dot(n, view);
    if (facing < 0.02) { return unitOr(n + view * (0.03 - facing), other); }
    return n;
}

fn isRasterized(pixel: vec2u, r: Ray, skip: u32, hit: ptr<function, Hit>) -> bool {
    if (!marked || !has(rasterized)) { return false; }
    let mark = textureLoad(marks, pixel, 0).x;
    if (mark == 0) { return true; }
    let c = crossing(mark, r);
    if (!isInside(c)) { return false; }
    for (var k = 0u; k < 4; k++) {
        let other = textureLoad(marks, clamp(vec2i(pixel) + beside[k], vec2i(0), vec2i(v.eye.size) - 1), 0).x;
        if (other == mark || other == 0) { continue; }
        let near = crossing(other, r);
        if (isInside(near) && near.distance < c.distance && stops(tagOfMark(other), near.at, r.along, skip)) { return false; }
    }
    *hit = hitOf((mark & movingMark) != 0, (mark & ~movingMark) - 1, c.distance, r.start, r.along, skip);
    return true;
}

struct MaterialSample { p: vec3f, geometric: vec3f, m: Surface }

fn materialAt(skin: Skin, point: vec3f, view: vec3f, footprint: f32) -> MaterialSample {
    let finish = skin.paint >> 24;
    let shape = skin.link >> 12;
    var p = point;
    var geometric = select(skin.normal, -skin.normal, dot(skin.normal, view) < 0);
    var round = geometric;
    var spread = 0.0;
    if (shape != 0xfffff && finish != Leaf) {
        let bends = (shape & bentBit) != 0;
        let width = footprint / max(dot(geometric, view), 0.25);
        let curve = curveAt(shape & ~bentBit);
        var place: Rounded;
        if (bends) { place = bent(curve, p, geometric); } else { place = curved(curve, p, geometric); }
        p = place.place;
        round = place.normal;
        spread = place.spread * width * width;
        if (bends) { geometric = turnedTo(view, round, geometric); }
    }
    var m: Surface;
    if (has(rasterized) && v.coarse == 1 && (finish == Plain || (finish == Plaster && has(scanned)))) {
        let gloss = select(glossOf(Plain), glossOf(Plaster), finish == Plaster);
        m = Surface(round, round, skin.tone, vec3f(0), gloss.y, gloss.x, 1, spread, MatteBody, false);
        if (finish == Plaster) {
            let b = basis(round);
            let scan = scanOf(Plaster);
            let at = placed(Plaster, p, b.across, b.up, round, 0, false, vec2f(0));
            let texel = scannedAt(scan, at, round, view, footprint);
            let lean = scan.lean * vec2f(dot(texel.xy, at.across), dot(texel.xy, at.up));
            m.normal = normalize(round + b.across * lean.x + b.up * lean.y);
        }
    } else { m = surfaceOf(skin, p, round, view, footprint, spread); }
    if (m.body != LeafBody) {
        m.normal = turnedTo(view, m.normal, geometric);
        m.plain = turnedTo(view, m.plain, geometric);
    }
    return MaterialSample(p, geometric, m);
}

fn look(s: Moment, x: ptr<function, Pixel>, pixel: vec2u, shift: vec2f) {
    var r = sight(vec2f(pixel) + shift);
    let skip = select(shaftFace, 0, throughShaft(r.start, r.along));
    var through = vec3f(1);
    var light = vec3f(0);
    var travelled = 0.0;
    var paned = false;
    for (var bounce = 0u; bounce < 6; bounce++) {
        var hit = Hit(5000, nothing, 0);
        var found = false;
        if (bounce == 0) { found = isRasterized(pixel, r, skip | canopyFace, &hit); }
        if (!found) { hit = nearest(r.start, r.along, 5000, skip | canopyFace); }
        if (hit.face == nothing) {
            backdrop(s, x, r.start, r.along, bounce, through, light, skip);
            return;
        }
        travelled += hit.distance;
        let skin = skinAt(hit.face);
        let view = -r.along;
        let finish = skin.paint >> 24;
        let footprint = select(1.0, travelled, has(fan)) / v.eye.scale * select(1.0, max(v.by, 0.65), live);
        let sample = materialAt(skin, r.start + r.along * hit.distance, view, footprint);
        let p = sample.p;
        let geometric = sample.geometric;
        let m = sample.m;
        if (has(fan) && travelled > hazeStart) {
            let clear = exp(hazeRate * (hazeStart - travelled));
            (*x).open += vec4f(through * hazeColour() * ((1 - clear) * select(1.0, outdoors, has(indoors))), 0);
            through *= clear;
        }
        let facing = unit(dot(m.normal, view));
        if (m.body == GlassBody) {
            let reflected = fresnel(0.05, 1, facing);
            if (!paned) { light += through * glance(nudge(p, geometric), reflect(r.along, m.normal), skip) * reflected; }
            paned = true;
            through *= m.colour * (1 - reflected);
            r.start = nudge(p, -geometric);
        } else if (m.body == MirrorBody) {
            through *= vec3f(0.86, 0.88, 0.88);
            r = Ray(nudge(p, geometric), reflect(r.along, m.normal));
        } else {
            if (live && s.first && has(fan)) {
                if (bounce == 0 && (hit.sampling != plateSample || travelled >= v.eye.scale * 0.0025)) { (*x).lean = hit.sampling; }
                (*x).lean |= u32(eased(0.05, 0.25, sqrt(m.spread)) * 127 + 0.5) << 6;
            }
            lightUp(s, x, Spot(p, geometric, view, facing, m, skin.link & 0xfff, finish == Lamp, skip, through, light, travelled), shift - 0.5);
            return;
        }
    }
}

fn rank(at: vec2u) -> u32 {
    let a = at.x ^ at.y;
    let y = at.y;
    return ((a & 1) << 5) | ((y & 1) << 4) | ((a & 2) << 2) | ((y & 2) << 1) | ((a & 4) >> 1) | ((y & 4) >> 2);
}

fn slotAt(i: u32) -> vec2u { return vec2u(word(v.slots, 2 * i), word(v.slots, 2 * i + 1)); }

fn momentOf(k: u32, at: vec2u, first: bool) -> Moment {
    let slot = rank(at & vec2u(7)) * 4;
    let turn = mixed(at.x / 8 + at.y / 8 * 4096);
    let near = passes[k].points[0];
    let far = passes[k].points[1];
    let light = fract(unitPair(near.zw ^ slotAt(slot + 1)) + vec2f(vec2u((turn >> 6) & 1023, (turn >> 16) & 1023)) / 1024);
    return Moment(first, true, 0, unitPair(near.xy ^ slotAt(slot)), light, unitPair(far.xy ^ slotAt(slot + 2)), unitPair(far.zw ^ slotAt(slot + 3)));
}

fn exposePixel(cell: vec2u) {
    let at = vec2u(cell.x, cell.y + t.step);
    let i = at.y * v.eye.size.x + at.x;
    let fresh = t.first == 0;
    var x: Pixel;
    if (!fresh) { x = load(i); }
    for (var k = 0u; k < min(t.count, 16); k++) {
        let sharp = x.sharp;
        let cover = x.cover;
        let shine = x.shine;
        let open = x.open;
        let lean = x.lean;
        x.sharp = vec4f(0);
        x.cover = vec4f(0);
        x.shine = vec4f(0);
        x.open = vec4f(0);
        x.lean = 0;
        let s = momentOf(k, at, fresh && k == 0);
        look(s, &x, at, passes[k].shift);
        let weight = rangeWeight(desk.exposure * luminance(x.sharp.xyz + x.open.xyz));
        x.sharp = sharp + x.sharp * weight;
        x.cover = cover + x.cover * weight;
        x.shine = shine + x.shine * weight;
        x.open = open + x.open * weight;
        x.lean = lean + select(0, x.lean, s.light.y < weight);
    }
    save(i, x, fresh);
}

fn exposeLivePixel(at: vec2u) {
    let cell = at / v.coarse;
    var x: Pixel;
    look(Moment(true, all(at == cell * v.coarse + v.shift), cell.y * v.film.x + cell.x, vec2f(0), vec2f(0), vec2f(0), vec2f(0)), &x, at, v.jitter);
    save(at.y * v.eye.size.x + at.x, x, true);
}

fn boundaryPosition(at: vec2u, i: u32, axis: u32, trim: bool) -> u32 {
    let j = i + select(v.eye.size.x, 1, axis == 0);
    let state = liveWord(2, i);
    var a = farOf(state);
    var b = farOf(liveWord(2, j));
    if (a < 0) { a = 5000; }
    if (b < 0) { b = 5000; }
    let limit = 0.5 * (a + b);
    var place = vec2f(at) + v.jitter;
    var fraction = 0.5;
    var stride = 0.25;
    for (var k = 0u; k < select(2u, 3u, trim); k++) {
        place[axis] = f32(at[axis]) + v.jitter[axis] + fraction;
        let r = sight(place);
        let skip = select(shaftFace, 0, throughShaft(r.start, r.along));
        var front = false;
        if (trim) { front = nearest(r.start, r.along, 5000, skip | canopyFace).sampling == (state & samplingMask); }
        else { front = blocked(r.start, r.along, limit, skip | canopyFace | glassFace) == (a < b); }
        fraction += select(-stride, stride, front);
        stride *= 0.5;
    }
    return u32(fraction * 256);
}

fn refineEdge(k: u32) {
    if (k >= atomicLoad(&desk.edges)) { return; }
    let entry = word(v.edges, k);
    let i = entry & ~(horizontalBoundary | verticalBoundary | horizontalTrim | verticalTrim | plateBoundary);
    let at = vec2u(i % v.eye.size.x, i / v.eye.size.x);
    if ((entry & (horizontalBoundary | verticalBoundary)) != 0) {
        var across = 0u;
        var down = 0u;
        if ((entry & horizontalBoundary) != 0) { across = boundaryPosition(at, i, 0, (entry & horizontalTrim) != 0); }
        if ((entry & verticalBoundary) != 0) { down = boundaryPosition(at, i, 1, (entry & verticalTrim) != 0); }
        put(v.leans, i, across | (down << 8) | (entry & (horizontalTrim | verticalTrim)));
        return;
    }
    var x = load(i);
    let s = Moment(false, false, 0, vec2f(0), vec2f(0), vec2f(0), vec2f(0));
    let plate = (entry & plateBoundary) != 0;
    let pitch = max(v.by, 0.5);
    let origin = (ceil(vec2f(at) / pitch - 0.5) + 0.5) * pitch - vec2f(at);
    let span = select(vec2u(1), vec2u(2), origin + pitch < vec2f(1));
    let cells = span.x * span.y;
    let samples = select(edgeSamples(), cells * 3, plate);
    let stride = select(vec2f(0.33, 0.66), vec2f(0.2, 0.4), has(detailed));
    var sharp = vec4f(0);
    var cover = vec4f(0);
    var shine = vec4f(0);
    var open = vec4f(0);
    var values = vec4f(0);
    var total = 0.0;
    for (var turn = 0u; turn < samples; turn++) {
        if (turn > 0 || plate) {
            x.sharp = vec4f(0);
            x.cover = vec4f(0);
            x.shine = vec4f(0);
            x.open = vec4f(0);
            var point = fract(v.jitter + stride * f32(turn));
            if (plate) {
                let cell = turn / 3;
                let shift = select(select(vec2f(0.3333, 0.0), vec2f(0.0, 0.3333), turn % 3 == 1), vec2f(-0.3333), turn % 3 == 0);
                point = origin + pitch * (vec2f(vec2u(cell % span.x, cell / span.x)) + shift);
            }
            look(s, &x, at, point);
            if (plate) { values[turn / 3] += min(1.0, pow(luminance(x.cover.xyz + x.shine.xyz + x.sharp.xyz * desk.exposure), 0.6)); }
        }
        let weight = rangeWeight(desk.exposure * luminance(x.sharp.xyz + x.open.xyz));
        sharp += x.sharp * weight;
        cover += x.cover * weight;
        shine += x.shine * weight;
        open += x.open * weight;
        total += weight;
    }
    total = select(f32(samples), 1.0, plate) / total;
    x.sharp = sharp * total;
    x.cover = cover * total;
    x.shine = shine * total;
    x.open = open * total;
    if (plate) { x.lean = 0; }
    save(i, x, false);
    if (plate && v.by < 1 && most3(x.open.xyz) == 0) {
        let mean = dot(values, vec4f(1)) / f32(cells);
        var gains = values / max(mean, 0.001);
        if (span.x == 1) { gains = gains.xxyy; }
        if (span.y == 1) { gains = gains.xyxy; }
        setLiveWord(4, i, pack4x8unorm(saturate(gains * 0.4)));
        setLiveWord(2, i, liveWord(2, i) | plateSample);
    }
}

fn gatherCell(at: vec2u) {
    let u = at * v.coarse + v.shift;
    let i = u.y * v.eye.size.x + u.x;
    let cell = at.y * v.film.x + at.x;
    let record = pixelCount() * 5 + cell * 4;
    let x = load(i);
    let material = word(v.planes, record + 2);
    let seen = x.place.w > 0;
    let glossy = seen && (material & (1u << 24)) != 0;
    var soft = vec4f(0);
    var gloss = vec4f(0);
    var contact = 1.0;
    if (!seen && !has(fan) && v.eye.rise > 0) {
        let ray = sight(vec2f(u) + v.jitter);
        let p = ray.start + ray.along * ((v.level - ray.start.z) / ray.along.z);
        let above = p + vec3f(0, 0, 0.002);
        var turn = momentOf(0, at, true).gather;
        var shade = 1.0;
        if (!throughShaft(ray.start, ray.along)) {
            shade = 0;
            for (var k = 0u; k < 3; k++) {
                shade += groundShade(above, hemisphere(vec3f(0, 0, 1), turn), shaftFace | canopyFace);
                turn = fract(turn + vec2f(0.333333, 0.666667));
            }
            shade /= 3;
            if (has(sunny) && v.rooms == 0) { shade = 0.5 * shade + max(0.0, x.open.w / max(x.sharp.w - x.cover.w, 1.0) - 0.5); }
        }
        soft = vec4f(vec3f(shade), 1);
    } else if (!seen) { soft = vec4f(1); }
    else if ((material & (1u << 25)) == 0) {
        let mirror = unpack2x16unorm(word(v.planes, record + 3));
        let m = Surface(x.normal, x.normal, vec3f(0), vec3f(0), f32((material >> 12) & 255) / 255.0, mirror.y, 1, 0, (material >> 20) & 15, false);
        let a = Spot(x.place.xyz, unpackedNormal(word(v.planes, record)), unpackedNormal(word(v.planes, record + 1)), 0, m, material & 0xfff, false, select(0u, shaftFace, (material & (1u << 26)) != 0), vec3f(0), vec3f(0), 0);
        let ray = sight(vec2f(u) + v.jitter);
        var s = momentOf(0, at, true);
        contact = contactNear(at, true);
        var fresh = vec4f(0);
        let before = expect(a, ray.start + ray.along * x.place.w, glossy, true, s.gather, &soft, &gloss);
        if (before > 0) { contact = mix(before, contact, 0.2); }
        let turns = select(max(t.count, u32(v.most * f32(v.coarse) * 0.25)), t.count, before > 0);
        for (var k = 0u; k < turns; k++) {
            if (k > 0) {
                s.gather = fract(s.gather + vec2f(0.898654, 0.807578));
                s.pick = fract(s.pick + vec2f(0.725732, 0.652181));
                s.light = fract(s.light + vec2f(0.586084, 0.526686));
            }
            gather(s, a, glossy, mirror.x, &fresh, &gloss);
        }
        soft += vec4f(fresh.xyz / contact, fresh.w);
    }
    let size = select(1.6, 0.96, has(detailed)) * f32(v.coarse) / v.eye.scale * select(1.0, x.place.w, seen && has(fan));
    let light = vec4f(averaged(soft), 0);
    let doubt = inverseSqrt(max(select(x.sharp.w, soft.w, seen), 1.0));
    putGuide(cell, Guide(x.place.xyz, word(v.normals, i), select(-doubt, doubt, seen), select(-size, size, glossy)));
    putNumber(v.contacts, cell, contact);
    putReceived(t.to, cell, light, select(select(vec4f(0), light, seen), vec4f(averaged(gloss), 0), gloss.w > 0));
}

fn sheltered(p: vec3f, room: ptr<function, u32>) -> bool {
    *room = roomAt(p, *room);
    if (*room == nowhere) { return false; }
    return roomRow(*room).enclosed != 0;
}

fn indoorSpan(ray: Ray, far: f32) -> vec2f {
    var span = vec2f(far, 0);
    let inverse = 1 / select(ray.along, vec3f(1e-6), abs(ray.along) < vec3f(1e-6));
    for (var i = 0u; i < v.rooms; i++) {
        let r = roomRow(i);
        if (r.enclosed == 0) { continue; }
        let a = (vec3f(r.x, r.y, r.base - 0.6) - ray.start) * inverse;
        let b = (vec3f(r.x + r.width, r.y + r.depth, r.base + r.height) - ray.start) * inverse;
        let end = max(a, b);
        let enter = max(most3(min(a, b)), 0.0);
        let leave = min(min(end.x, min(end.y, end.z)), far);
        if (enter < leave) { span = vec2f(min(span.x, enter), max(span.y, leave)); }
    }
    return span;
}

fn findHazeCell(at: vec2u) {
    let i = pixelOf(at * 2);
    let order = (at.x & 3) * 4 + (at.y & 3);
    let far = sightedFar(i, t.first != 0);
    let start = fract(f32((order * 7 + 3) & 15) / 16) + 1.0 / 32;
    let ray = sight(vec2f(vec2u(i % v.eye.size.x, i / v.eye.size.x)) + v.jitter);
    let span = indoorSpan(ray, far);
    let reach = max(span.y - span.x, 0.0);
    let count = f32(t.count);
    var room = nowhere;
    var cut = 0.0;
    var glow = vec3f(0);
    for (var k = 0u; k < t.count; k++) {
        let p = ray.start + ray.along * (span.x + (f32(k) + start) * reach / count);
        if (!sheltered(p, &room)) { continue; }
        if (has(sunny)) {
            if (!blocked(p, v.sun, 2000, shaftFace | glassFace)) { cut += 1; }
        }
        let list = sourcesOf(room);
        for (var s = 0u; s < min(list.y, 8); s++) {
            let lamp = sourceAt(list.x + s);
            if (lamp.kind > roomLamp) { continue; }
            let to = lamp.place - p;
            glow += lamp.outward * (0.12 * lamp.power / (dot(to, to) + 0.6));
        }
    }
    let forward = 1.36 - 1.2 * dot(ray.along, v.sun);
    let lobe = 0.55 + 0.45 * 0.64 / (forward * sqrt(forward));
    let haze = (v.sunlight * (cut * lobe) + glow) * (t.strength * reach / count * 0.25 * inversePi);
    putHalfFour(t.to, 2 * (at.y * t.threads.x + at.x), vec4f(haze, min(far, 60000.0)));
}

fn drawDustCell(k: u32) {
    let one = chance(k, 11);
    let two = chance(k, 12);
    let three = chance(k, 13);
    let way = vec3f(two, three.x) - 0.5;
    let eye = v.eye.place;
    let drift = vec3f(one, two.x) * dustBox + way * vec3f(0.16, 0.16, 0.09) * t.change + 0.07 * sin(t.change * (0.5 + three.y) + circle * vec3f(one.y, two.y, one.x));
    let away = (fract((drift - eye) / dustBox + 0.5) - 0.5) * dustBox;
    let p = eye + away;
    let along = away.x * v.eye.sine - away.y * v.eye.cosine;
    let deep = along * v.eye.run + away.z * v.eye.rise;
    let far = length(away);
    if (deep < 0.7) { return; }
    let u = vec2f(away.x * v.eye.cosine + away.y * v.eye.sine, along * v.eye.rise - away.z * v.eye.run) * (v.eye.scale / deep) + v.eye.offset;
    if (any(u < vec2f(4)) || any(u >= vec2f(v.eye.size) - 4)) { return; }
    let center = vec2u(u);
    var room = nowhere;
    if (sightedFar(center.y * v.eye.size.x + center.x, t.first != 0) < far) { return; }
    if (!sheltered(p, &room)) { return; }
    if (blocked(p, v.sun, 2000, shaftFace | glassFace)) { return; }
    let least = max(f32(v.eye.size.y) / 1000.0, 1.1);
    let natural = (0.004 + 0.008 * three.x * three.x) * v.eye.scale / deep;
    let radius = clamp(natural, least, 3 * least);
    let fade = 1 - eased(0.36, 0.5, most3(abs(away) / dustBox));
    let dim = min(natural / radius, 1.0);
    let light = v.sunlight * desk.balance * (desk.exposure * t.strength * fade * dim * (0.25 + 0.75 * three.y));
    let reach = i32(ceil(radius));
    for (var y = -reach; y <= reach; y++) {
        for (var x = -reach; x <= reach; x++) {
            let place = vec2i(center) + vec2i(x, y);
            let off = vec2f(place) + 0.5 - u;
            let share = unit(1 - dot(off, off) / ((radius + 0.5) * (radius + 0.5)));
            if (share <= 0) { continue; }
            let i = 2 * (u32(place.y) * v.eye.size.x + u32(place.x));
            putHalfFour(v.lines, i, halfFour(v.lines, i) + vec4f(light * share * share, 0));
        }
    }
}

@compute @workgroup_size(64) fn bake(@builtin(global_invocation_id) at: vec3u) { if (at.x < t.threads.x) { bakeProbe(at.x); } }
@compute @workgroup_size(8, 8) fn expose(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { exposePixel(at.xy); } }
@compute @workgroup_size(8, 8) fn exposeLive(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { exposeLivePixel(at.xy); } }
@compute @workgroup_size(64) fn refineEdges(@builtin(global_invocation_id) at: vec3u) { refineEdge(at.x); }
@compute @workgroup_size(8, 8) fn gatherLight(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { gatherCell(at.xy); } }
@compute @workgroup_size(8, 8) fn findHaze(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { findHazeCell(at.xy); } }
@compute @workgroup_size(64) fn drawDust(@builtin(global_invocation_id) at: vec3u) { if (at.x < t.threads.x) { drawDustCell(at.x); } }
