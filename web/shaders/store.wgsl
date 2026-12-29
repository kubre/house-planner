struct Task { count: u32, step: u32, first: u32, meter: f32, change: f32, strength: f32, goal: f32, unlit: f32, source: vec2u, to: vec2u, threads: vec2u }
struct Pass { points: array<vec4u, 2>, shift: vec2f, tick: u32, spare: u32 }
struct Desk {
    sum: array<atomic<u32>, 3>,
    count: atomic<u32>,
    levels: array<atomic<u32>, 128>,
    edges: atomic<u32>,
    groups: array<u32, 3>,
    balance: vec3f,
    exposure: f32,
    focus: f32,
    movingLevel: atomic<u32>,
    movingCount: atomic<u32>,
}
struct Guide { place: vec3f, normal: u32, doubt: f32, reach: f32 }

@group(0) @binding(1) var<uniform> t: Task;
@group(0) @binding(2) var<uniform> passes: array<Pass, 16>;
@group(0) @binding(3) var<storage, read_write> mem: array<u32>;
@group(0) @binding(4) var<storage, read> bvh: array<vec4f>;
@group(0) @binding(5) var<storage, read_write> desk: Desk;

fn put(base: vec2u, i: u32, value: u32) { mem[(base.x >> 2) + i] = value; }
fn putNumber(base: vec2u, i: u32, value: f32) { put(base, i, bitcast<u32>(value)); }
fn putTriple(base: vec2u, i: u32, value: vec3f) {
    putNumber(base, i, value.x);
    putNumber(base, i + 1, value.y);
    putNumber(base, i + 2, value.z);
}
fn putFour(base: vec2u, i: u32, value: vec4f) {
    putTriple(base, i, value.xyz);
    putNumber(base, i + 3, value.w);
}
fn halves(value: vec2f) -> u32 { return pack2x16float(clamp(value, vec2f(-65504), vec2f(65504))); }
fn putHalfFour(base: vec2u, i: u32, value: vec4f) {
    put(base, i, halves(value.xy));
    put(base, i + 1, halves(value.zw));
}

fn guideAt(i: u32) -> Guide {
    let at = 6 * i;
    return Guide(triple(v.guides, at), word(v.guides, at + 3), number(v.guides, at + 4), number(v.guides, at + 5));
}
fn putGuide(i: u32, g: Guide) {
    let at = 6 * i;
    putTriple(v.guides, at, g.place);
    put(v.guides, at + 3, g.normal);
    putNumber(v.guides, at + 4, g.doubt);
    putNumber(v.guides, at + 5, g.reach);
}
fn softAt(film: vec2u, i: u32) -> vec4f { return halfFour(film, 4 * i); }
fn glossAt(film: vec2u, i: u32) -> vec4f { return halfFour(film, 4 * i + 2); }
fn putReceived(film: vec2u, i: u32, soft: vec4f, gloss: vec4f) {
    putHalfFour(film, 4 * i, soft);
    putHalfFour(film, 4 * i + 2, gloss);
}
fn normalAt(i: u32) -> vec3f { return unpackedNormal(word(v.normals, i)); }
