#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_16bit_storage : require

#ifdef RASTER
layout(constant_id = 0) const bool filtered = false;
#else
layout(constant_id = 0) const uint kernel = 0;
layout(local_size_x_id = 1, local_size_y_id = 2) in;

const uint bake = 0, expose = 1, exposeLive = 2, findEdges = 3, countEdges = 4, refineEdges = 5, gatherLight = 6, settle = 7, smoothLight = 8, keep = 9;
const uint sampleLight = 10, sampleLightLive = 11, balanceLight = 12, sortLight = 13, exposeLight = 14, compose = 15, composeLive = 16;
const uint findGlow = 17, blurGlow = 18, develop = 19, resolve = 20, findContact = 21, findHaze = 22, blurHaze = 23, drawDust = 24, findFocus = 25, blurFocus = 26, average = 27;
const bool live = kernel == exposeLive || kernel == refineEdges || kernel == gatherLight || kernel == sampleLightLive || kernel == composeLive;
#endif

const uint samplingMask = 3u << 13, plateSample = 3u << 13;
const uint horizontalTrim = 0x04000000u, verticalTrim = 0x08000000u, plateBoundary = 0x20000000u;
const uint horizontalBoundary = 0x40000000u, verticalBoundary = 0x80000000u;
const uint noNormal = 0x80008000, bentBit = 0x80000;
const uint nothing = 0xffffffff, nowhere = 0xfff, faceMask = 0x03ffffff;
const uint leafFace = 0x08000000, shaftFace = 0x10000000, canopyFace = 0x20000000, glassFace = 0x40000000, lampFace = 0x80000000, tintedFace = 0x04000000, clearFaces = glassFace | tintedFace;
const uint secondHalf = 0x80000000, covered = 0x40000000, overlayMask = 0x0fffffff;
const uint movingMark = 0x80000000;
const float sharedPlane = 0.0005;
const uint fan = 1, studio = 2, indoors = 4, ceilings = 8, overhead = 16, sunny = 32, night = 64, sunset = 128, moves = 256, pastFan = 512, lit = 1024, detailed = 2048, scanned = 4096, rasterized = 8192;
const uint ceilingLamp = 0, roomLamp = 1, openWindow = 2, porchLamp = 3;
const float inversePi = 0.31830989, circle = 6.2831853;

const uint Plain = 0, Oak = 1, Stone = 2, Chip = 3, Fabric = 4, Timber = 5, Lamp = 6, Glass = 7, Grass = 8, Marble = 9, Brick = 10, JadeTile = 11, ClayTile = 12, NavyTile = 13, Mirror = 14;
const uint Ashlar = 15, TileRoofAlongX = 16, TileRoofAlongY = 17, ZincRoofAlongX = 18, ZincRoofAlongY = 19, Slat = 20, Window = 21, Frosted = 22, Steel = 23, Polished = 24;
const uint Glazed = 25, Enamel = 26, Leaf = 27, Plaster = 28, Road = 29, Porcelain = 30, Granite = 31, Kota = 32, Terracotta = 33, Cement = 34, Concrete = 35, Herringbone = 36;
const uint Leather = 37, Carpet = 38, Knit = 39, Linen = 40, CarPaint = 41, Rubber = 42, Plastic = 43, Satin = 44, Varnish = 45, Ceramic = 46, Wicker = 47, Soil = 48, Bark = 49, Paper = 50, Siding = 51, Shingles = 52, TintedGlass = 53, Blade = 54;
const uint MatteBody = 0, MetalBody = 1, MirrorBody = 2, GlassBody = 3, LeafBody = 4, WindowBody = 5, ClothBody = 6;

struct Eye { vec3 place; float scale, sine, cosine, rise, run; vec2 offset; uvec2 size; };
struct Skin { vec3 normal; uint paint; vec3 tone; uint link; };
struct Overlay { vec3 corner; uint tag; vec3 across; uint quad; vec3 up; uint next; };
struct Rounding { vec3 first; uint firstWord; vec3 second; uint secondWord; vec2 third; uint thirdWord, lastWord; };
struct Foliage { vec3 center; uint pattern; vec3 across; uint blossom; vec3 up; uint radial; };
struct Room { float x, y, width, depth, base, gain; uint enclosed, portal, first, count; float height; uint floorStart; };
struct Source { vec3 place; float power; vec3 along; uint kind; vec3 outward; float rise, span, cut, spare, other; };
struct Grid { vec3 start; uint first; vec3 step; uint wide, deep, high, spare, other; };
struct Probe { f16vec3 light[6]; float16_t reach[6], sky, weight; f16vec4 lean; };
struct Trail { vec3 place; uint normal; f16vec4 light, gloss; };
struct Guide { vec3 place; uint normal; float doubt, reach; };
struct Received { f16vec4 soft, gloss; };
struct Reading { f16vec4 light, bare; };
struct Record { uint geometric, view, material, gloss; };
struct Pass { uvec2 points[4]; vec2 shift; uint tick, spare; };

layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Words { uint at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer Tags { uvec2 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Overlays { Overlay at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Skins { Skin at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Curves { Rounding at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Leaves { Foliage at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Rooms { Room at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Sources { Source at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Shafts { vec4 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Corners { vec4 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) readonly buffer Grids { Grid at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 16) buffer Rows { vec4 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Places { vec3 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Probes { Probe at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) buffer Trails { Trail at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) buffer Guides { Guide at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) buffer Film { Received at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) buffer Readings { Reading at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) buffer Lights { f16vec4 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Veils { float16_t at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Desk { uint sum[3], count, levels[128], edges, groups[3]; vec3 balance; float exposure, focus, spare[3]; };

layout(set = 0, binding = 0, scalar) uniform View {
    Eye eye, past;
    vec3 sun; uint flags;
    vec3 sunlight; float level;
    vec3 zenith; float floor;
    vec3 horizon; uint rooms;
    vec3 ground; uint shafts;
    vec3 key; uint grids;
    vec3 tint; uint plain;
    vec3 ownKey; uint movingPlain;
    uvec2 shift, film;
    uint coarse, porch;
    float most, prior;
    Eye before; vec2 jitter; float by, held;
    Tags tags, movingTags;
    Overlays overlays, movingOverlays;
    Skins skins;
    Curves curves;
    Leaves leaves;
    Rooms roomRows;
    Sources sources;
    Shafts shaftRows;
    Grids gridRows;
    Words patterns;
    Tags slots;
    Rows planes, places;
    Words normals, leans;
    Guides guides;
    Trails trails;
    Desk desk;
    Readings readings;
    Lights lines;
    Veils veils;
    Words edges;
    Probes probes;
    Veils contacts;
    Words history, fresh;
    vec2 sunward;
    Corners corners, movingCorners;
} v;

layout(set = 0, binding = 5) uniform sampler2DArray scans;
layout(set = 0, binding = 6) uniform sampler2DArray skies;

layout(set = 0, binding = 1, scalar) uniform Task {
    uint count, step, first, spare;
    float change, strength, target, unlit;
    Words from, to;
} t;

layout(push_constant) uniform Threads { uvec2 threads; };
