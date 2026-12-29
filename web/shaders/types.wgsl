override live: bool = true;
override marked: bool = false;
override filtered: bool = false;

const samplingMask = 3u << 13;
const plateSample = 3u << 13;
const horizontalTrim = 0x04000000u;
const verticalTrim = 0x08000000u;
const plateBoundary = 0x20000000u;
const horizontalBoundary = 0x40000000u;
const verticalBoundary = 0x80000000u;
const noNormal = 0x80008000u;
const bentBit = 0x80000u;
const nothing = 0xffffffffu;
const nowhere = 0xfffu;
const faceMask = 0x03ffffffu;
const leafFace = 0x08000000u;
const shaftFace = 0x10000000u;
const canopyFace = 0x20000000u;
const glassFace = 0x40000000u;
const lampFace = 0x80000000u;
const tintedFace = 0x04000000u;
const clearFaces = glassFace | tintedFace;
const secondHalf = 0x80000000u;
const covered = 0x40000000u;
const overlayMask = 0x0fffffffu;
const movingMark = 0x80000000u;
const sharedPlane = 0.0005;

const fan = 1u;
const studio = 2u;
const indoors = 4u;
const ceilings = 8u;
const overhead = 16u;
const sunny = 32u;
const night = 64u;
const sunset = 128u;
const moves = 256u;
const pastFan = 512u;
const lit = 1024u;
const detailed = 2048u;
const scanned = 4096u;
const rasterized = 8192u;

const ceilingLamp = 0u;
const roomLamp = 1u;
const openWindow = 2u;
const porchLamp = 3u;
const inversePi = 0.31830989;
const circle = 6.2831853;

const Plain = 0u;
const Oak = 1u;
const Stone = 2u;
const Chip = 3u;
const Fabric = 4u;
const Timber = 5u;
const Lamp = 6u;
const Glass = 7u;
const Grass = 8u;
const Marble = 9u;
const Brick = 10u;
const JadeTile = 11u;
const ClayTile = 12u;
const NavyTile = 13u;
const Mirror = 14u;
const Ashlar = 15u;
const TileRoofAlongX = 16u;
const TileRoofAlongY = 17u;
const ZincRoofAlongX = 18u;
const ZincRoofAlongY = 19u;
const Slat = 20u;
const Window = 21u;
const Frosted = 22u;
const Steel = 23u;
const Polished = 24u;
const Glazed = 25u;
const Enamel = 26u;
const Leaf = 27u;
const Plaster = 28u;
const Road = 29u;
const Porcelain = 30u;
const Granite = 31u;
const Kota = 32u;
const Terracotta = 33u;
const Cement = 34u;
const Concrete = 35u;
const Herringbone = 36u;
const Leather = 37u;
const Carpet = 38u;
const Knit = 39u;
const Linen = 40u;
const CarPaint = 41u;
const Rubber = 42u;
const Plastic = 43u;
const Satin = 44u;
const Varnish = 45u;
const Ceramic = 46u;
const Wicker = 47u;
const Soil = 48u;
const Bark = 49u;
const Paper = 50u;
const Siding = 51u;
const Shingles = 52u;
const TintedGlass = 53u;
const Blade = 54u;

const MatteBody = 0u;
const MetalBody = 1u;
const MirrorBody = 2u;
const GlassBody = 3u;
const LeafBody = 4u;
const WindowBody = 5u;
const ClothBody = 6u;

struct Eye { place: vec3f, scale: f32, sine: f32, cosine: f32, rise: f32, run: f32, offset: vec2f, size: vec2u }

struct View {
    eye: Eye,
    past: Eye,
    sun: vec3f,
    flags: u32,
    sunlight: vec3f,
    level: f32,
    zenith: vec3f,
    floor: f32,
    horizon: vec3f,
    rooms: u32,
    ground: vec3f,
    shafts: u32,
    key: vec3f,
    grids: u32,
    tint: vec3f,
    plain: u32,
    ownKey: vec3f,
    movingPlain: u32,
    shift: vec2u,
    film: vec2u,
    coarse: u32,
    porch: u32,
    most: f32,
    prior: f32,
    before: Eye,
    jitter: vec2f,
    by: f32,
    held: f32,
    tags: vec2u,
    movingTags: vec2u,
    overlays: vec2u,
    movingOverlays: vec2u,
    skins: vec2u,
    curves: vec2u,
    leaves: vec2u,
    roomRows: vec2u,
    sources: vec2u,
    shaftRows: vec2u,
    gridRows: vec2u,
    patterns: vec2u,
    slots: vec2u,
    planes: vec2u,
    places: vec2u,
    normals: vec2u,
    leans: vec2u,
    guides: vec2u,
    trails: vec2u,
    desk: vec2u,
    readings: vec2u,
    lines: vec2u,
    veils: vec2u,
    edges: vec2u,
    probes: vec2u,
    contacts: vec2u,
    history: vec2u,
    fresh: vec2u,
    sunward: vec2f,
    corners: vec2u,
    movingCorners: vec2u,
    scans: vec2u,
    skies: vec2u,
    plot: vec2f,
    structures: vec4u,
}

struct Skin { normal: vec3f, paint: u32, tone: vec3f, link: u32 }
struct Overlay { corner: vec3f, tag: u32, across: vec3f, quad: u32, up: vec3f, next: u32 }
struct Rounding { first: vec3f, firstWord: u32, second: vec3f, secondWord: u32, third: vec2f, thirdWord: u32, lastWord: u32 }
struct Foliage { center: vec3f, pattern: u32, across: vec3f, blossom: u32, up: vec3f, radial: u32 }
struct Room { x: f32, y: f32, width: f32, depth: f32, base: f32, gain: f32, enclosed: u32, portal: u32, first: u32, count: u32, height: f32, floorStart: u32 }
struct Source { place: vec3f, power: f32, along: vec3f, kind: u32, outward: vec3f, rise: f32, span: f32, cut: f32 }
struct Grid { start: vec3f, first: u32, step: vec3f, wide: u32, deep: u32, high: u32 }

@group(0) @binding(0) var<uniform> v: View;

fn word(base: vec2u, i: u32) -> u32 { return mem[(base.x >> 2) + i]; }
fn number(base: vec2u, i: u32) -> f32 { return bitcast<f32>(word(base, i)); }
fn triple(base: vec2u, i: u32) -> vec3f { return vec3f(number(base, i), number(base, i + 1), number(base, i + 2)); }
fn four(base: vec2u, i: u32) -> vec4f { return vec4f(triple(base, i), number(base, i + 3)); }
fn halfFour(base: vec2u, i: u32) -> vec4f { return vec4f(unpack2x16float(word(base, i)), unpack2x16float(word(base, i + 1))); }

fn skinAt(i: u32) -> Skin {
    let at = 8 * i;
    return Skin(triple(v.skins, at), word(v.skins, at + 3), triple(v.skins, at + 4), word(v.skins, at + 7));
}
fn overlayAt(list: vec2u, i: u32) -> Overlay {
    let at = 12 * i;
    return Overlay(triple(list, at), word(list, at + 3), triple(list, at + 4), word(list, at + 7), triple(list, at + 8), word(list, at + 11));
}
fn curveAt(i: u32) -> Rounding {
    let at = 12 * i;
    return Rounding(triple(v.curves, at), word(v.curves, at + 3), triple(v.curves, at + 4), word(v.curves, at + 7), vec2f(number(v.curves, at + 8), number(v.curves, at + 9)), word(v.curves, at + 10), word(v.curves, at + 11));
}
fn leafAt(i: u32) -> Foliage {
    let at = 12 * i;
    return Foliage(triple(v.leaves, at), word(v.leaves, at + 3), triple(v.leaves, at + 4), word(v.leaves, at + 7), triple(v.leaves, at + 8), word(v.leaves, at + 11));
}
fn roomRow(i: u32) -> Room {
    let at = 12 * i;
    let a = four(v.roomRows, at);
    return Room(a.x, a.y, a.z, a.w, number(v.roomRows, at + 4), number(v.roomRows, at + 5), word(v.roomRows, at + 6), word(v.roomRows, at + 7), word(v.roomRows, at + 8), word(v.roomRows, at + 9), number(v.roomRows, at + 10), word(v.roomRows, at + 11));
}
fn sourceAt(i: u32) -> Source {
    let at = 16 * i;
    return Source(triple(v.sources, at), number(v.sources, at + 3), triple(v.sources, at + 4), word(v.sources, at + 7), triple(v.sources, at + 8), number(v.sources, at + 11), number(v.sources, at + 12), number(v.sources, at + 13));
}
fn gridAt(i: u32) -> Grid {
    let at = 12 * i;
    return Grid(triple(v.gridRows, at), word(v.gridRows, at + 3), triple(v.gridRows, at + 4), word(v.gridRows, at + 7), word(v.gridRows, at + 8), word(v.gridRows, at + 9));
}
fn patternAt(i: u32) -> u32 { return (word(v.patterns, i >> 2) >> (8 * (i & 3))) & 255; }

const nearPlane = 0.01;
const farPlane = 1200.0;
struct SunProjection { across: vec4f, up: vec4f, depth: vec4f, texel: f32 }
@group(0) @binding(14) var<uniform> projection: SunProjection;
fn sunPosition(p: vec3f) -> vec3f {
    let point = vec4f(p, 1);
    return vec3f(dot(projection.across, point), dot(projection.up, point), dot(projection.depth, point));
}
