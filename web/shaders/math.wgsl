fn has(flag: u32) -> bool { return (v.flags & flag) != 0; }
fn unit(x: f32) -> f32 { return clamp(x, 0.0, 1.0); }
fn most3(c: vec3f) -> f32 { return max(c.x, max(c.y, c.z)); }
fn luminance(c: vec3f) -> f32 { return dot(c, vec3f(0.2126, 0.7152, 0.0722)); }
fn unitOr(a: vec3f, other: vec3f) -> vec3f {
    let size = dot(a, a);
    if (size > 1e-12) { return a / sqrt(size); }
    return other;
}
fn greyed(c: vec3f, part: f32) -> vec3f { return mix(c, vec3f(luminance(c)), part); }
fn nudge(p: vec3f, n: vec3f) -> vec3f { return p + n * (0.0009 + most3(abs(p)) * 4e-6); }
fn eased(low: f32, high: f32, value: f32) -> f32 {
    let x = unit((value - low) / (high - low));
    return x * x * (3 - 2 * x);
}
fn averaged(c: vec4f) -> vec3f {
    if (c.w > 0) { return c.xyz / c.w; }
    return vec3f(0);
}
fn bearing(y: f32, x: f32) -> f32 {
    if (x == 0 && y == 0) { return 0; }
    return atan2(y, x);
}

fn channels(paint: u32) -> vec3i { return vec3i(vec3u((paint >> 16) & 255, (paint >> 8) & 255, paint & 255)); }
fn decoded(c: vec3i) -> vec3f {
    let x = vec3f(c) / 255;
    return select(pow((x + 0.055) / 1.055, vec3f(2.4)), x / 12.92, x <= vec3f(0.04045));
}
fn linear(paint: u32) -> vec3f { return decoded(channels(paint)); }

fn foldedPair(p: vec2f) -> vec2f { return (1 - abs(p.yx)) * select(vec2f(-1), vec2f(1), p >= vec2f(0)); }
fn packedNormal(way: vec3f) -> u32 {
    if (all(way == vec3f(0))) { return noNormal; }
    let n = way / (abs(way.x) + abs(way.y) + abs(way.z));
    return pack2x16snorm(select(foldedPair(n.xy), n.xy, n.z >= 0));
}
fn unpackedNormal(packed: u32) -> vec3f {
    if (packed == noNormal) { return vec3f(0); }
    let p = unpack2x16snorm(packed);
    let z = 1 - abs(p.x) - abs(p.y);
    return normalize(vec3f(select(p, foldedPair(p), z < 0), z));
}

fn hash(a: u32, b: u32) -> u32 {
    var x = a * 1821285621u + b * 3124139593u;
    x = (x ^ (x >> 15)) * 2246822507u;
    return x ^ (x >> 13);
}
fn hashOf(a: i32, b: i32) -> u32 { return hash(bitcast<u32>(a), bitcast<u32>(b)); }
fn whole(x: f32) -> i32 { return i32(floor(x)); }

fn corner1(a: u32, b: u32) -> f32 { return f32(hash(a, b) & 255); }
fn corner2(a: vec2u, b: vec2u) -> vec2f {
    var x = a * 1821285621u + b * 3124139593u;
    x = (x ^ (x >> vec2u(15))) * 2246822507u;
    return vec2f((x ^ (x >> vec2u(13))) & vec2u(255));
}
fn corner3(a: vec3u, b: vec3u) -> vec3f {
    var x = a * 1821285621u + b * 3124139593u;
    x = (x ^ (x >> vec3u(15))) * 2246822507u;
    return vec3f((x ^ (x >> vec3u(13))) & vec3u(255));
}
fn corner4(a: vec4u, b: vec4u) -> vec4f {
    var x = a * 1821285621u + b * 3124139593u;
    x = (x ^ (x >> vec4u(15))) * 2246822507u;
    return vec4f((x ^ (x >> vec4u(13))) & vec4u(255));
}
fn noise1(x: f32, y: f32) -> f32 {
    let left = floor(x);
    let low = floor(y);
    let a = bitcast<u32>(i32(left));
    let b = bitcast<u32>(i32(low));
    let p = x - left;
    let q = y - low;
    let s = p * p * (3 - 2 * p);
    return mix(mix(corner1(a, b), corner1(a + 1, b), s), mix(corner1(a, b + 1), corner1(a + 1, b + 1), s), q * q * (3 - 2 * q)) / 255;
}
fn noise2(x: vec2f, y: vec2f) -> vec2f {
    let left = floor(x);
    let low = floor(y);
    let a = bitcast<vec2u>(vec2i(left));
    let b = bitcast<vec2u>(vec2i(low));
    let p = x - left;
    let q = y - low;
    let s = p * p * (3 - 2 * p);
    return mix(mix(corner2(a, b), corner2(a + 1, b), s), mix(corner2(a, b + 1), corner2(a + 1, b + 1), s), q * q * (3 - 2 * q)) / 255;
}
fn noise3(x: vec3f, y: vec3f) -> vec3f {
    let left = floor(x);
    let low = floor(y);
    let a = bitcast<vec3u>(vec3i(left));
    let b = bitcast<vec3u>(vec3i(low));
    let p = x - left;
    let q = y - low;
    let s = p * p * (3 - 2 * p);
    return mix(mix(corner3(a, b), corner3(a + 1, b), s), mix(corner3(a, b + 1), corner3(a + 1, b + 1), s), q * q * (3 - 2 * q)) / 255;
}
fn noise4(x: vec4f, y: vec4f) -> vec4f {
    let left = floor(x);
    let low = floor(y);
    let a = bitcast<vec4u>(vec4i(left));
    let b = bitcast<vec4u>(vec4i(low));
    let p = x - left;
    let q = y - low;
    let s = p * p * (3 - 2 * p);
    return mix(mix(corner4(a, b), corner4(a + 1, b), s), mix(corner4(a, b + 1), corner4(a + 1, b + 1), s), q * q * (3 - 2 * q)) / 255;
}

fn layered1(across: f32, down: f32, octaves: u32) -> f32 {
    var x = across;
    var y = down;
    var sum = 0.0;
    var weight = 0.5;
    for (var i = 0u; i < octaves; i++) {
        sum += noise1(x, y) * weight;
        let turned = 0.8 * x - 0.6 * y;
        y = (0.6 * x + 0.8 * y) * 2.03;
        x = turned * 2.03;
        weight *= 0.5;
    }
    return sum;
}
fn layered3(across: vec3f, down: vec3f, octaves: u32) -> vec3f {
    var x = across;
    var y = down;
    var sum = vec3f(0);
    var weight = 0.5;
    for (var i = 0u; i < octaves; i++) {
        sum += noise3(x, y) * weight;
        let turned = 0.8 * x - 0.6 * y;
        y = (0.6 * x + 0.8 * y) * 2.03;
        x = turned * 2.03;
        weight *= 0.5;
    }
    return sum;
}
fn smoothed(low: f32, high: f32, x: vec3f) -> vec3f {
    let s = saturate((x - low) / (high - low));
    return s * s * (3 - 2 * s);
}
fn groove(x: vec3f, width: f32, soft: f32) -> vec3f { return smoothed(0.5 - width - soft, 0.5 - width, abs(x - floor(x) - 0.5)); }

struct Basis { across: vec3f, up: vec3f }

fn basis(n: vec3f) -> Basis {
    let way = select(1.0, -1.0, n.z < 0);
    let f = -1 / (way + n.z);
    let g = n.x * n.y * f;
    return Basis(vec3f(1 + way * n.x * n.x * f, way * g, -way * n.x), vec3f(g, way + n.y * n.y * f, -n.y));
}
fn disc(b: Basis, radius: f32, turn: f32) -> vec3f { return b.across * (radius * cos(circle * turn)) + b.up * (radius * sin(circle * turn)); }
fn hemisphere(n: vec3f, u: vec2f) -> vec3f { return disc(basis(n), sqrt(u.x), u.y) + n * sqrt(max(1 - u.x, 0.0)); }

fn glossyDirection(view: vec3f, n: vec3f, rough: f32, u: vec2f) -> vec3f {
    let alpha = rough * rough;
    let b = basis(n);
    let seen = normalize(vec3f(alpha * dot(view, b.across), alpha * dot(view, b.up), dot(view, n)));
    let level = dot(seen.xy, seen.xy);
    var side = vec3f(1, 0, 0);
    if (level > 1e-9) { side = vec3f(-seen.y, seen.x, 0) / sqrt(level); }
    let radius = sqrt(u.x);
    let x = radius * cos(circle * u.y);
    let w = 0.5 * (1 + seen.z);
    let y = (1 - w) * sqrt(max(1 - x * x, 0.0)) + w * radius * sin(circle * u.y);
    let h = side * x + cross(seen, side) * y + seen * sqrt(max(1 - x * x - y * y, 0.0));
    let local = normalize(vec3f(alpha * h.xy, max(h.z, 1e-5)));
    let facing = b.across * local.x + b.up * local.y + n * local.z;
    return facing * (2 * dot(view, facing)) - view;
}

fn rangeWeight(value: f32) -> f32 {
    let part = 1 / (1 + 0.5 * value);
    return part * part;
}

fn mixed(bits: u32) -> u32 {
    var x = (bits ^ (bits >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return x ^ (x >> 16);
}
fn scramble(bits: u32, seed: u32) -> u32 {
    var x = reverseBits(bits);
    x ^= x * 0x3d20adeau;
    x += seed;
    x *= (seed >> 16) | 1;
    x ^= x * 0x05526c56u;
    x ^= x * 0x53a22864u;
    return reverseBits(x);
}
fn unitPair(bits: vec2u) -> vec2f { return vec2f(bits >> vec2u(8)) / 16777216; }
fn chance(index: u32, dimension: u32) -> vec2f {
    let seed = mixed(0x51ed270bu + 0x9e3779b9u * (dimension + 1));
    var i = scramble(index, seed);
    let first = reverseBits(i);
    var second = 0u;
    for (var s = 0x80000000u; i != 0; s ^= s >> 1) {
        if ((i & 1) != 0) { second ^= s; }
        i >>= 1;
    }
    return unitPair(vec2u(scramble(first, mixed(seed ^ 0xa511e9b3u)), scramble(second, mixed(seed ^ 0x63d83595u))));
}
