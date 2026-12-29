const lowRaised = (1u << 1) | (1u << 2) | (1u << 4) | (1u << 5) | (1u << 8) | (1u << 10) | (1u << 11) | (1u << 12) | (1u << 13) | (1u << 15) | (1u << 16) | (1u << 17)
    | (1u << 18) | (1u << 19) | (1u << 20) | (1u << 23) | (1u << 28) | (1u << 29) | (1u << 31);
const lowVaried = (1u << 1) | (1u << 2) | (1u << 3) | (1u << 5) | (1u << 8) | (1u << 9) | (1u << 10) | (1u << 11) | (1u << 12) | (1u << 13) | (1u << 15) | (1u << 16)
    | (1u << 17) | (1u << 18) | (1u << 19) | (1u << 20) | (1u << 29) | (1u << 30) | (1u << 31);

struct Raised { normal: vec3f, plain: vec3f, hollow: f32, spread: f32, raised: bool }
struct Block { across: f32, along: f32, edge: f32, seed: u32, lies: bool }
struct Surface { normal: vec3f, plain: vec3f, colour: vec3f, glow: vec3f, rough: f32, shine: f32, hollow: f32, spread: f32, body: u32, raised: bool }
struct Rounded { place: vec3f, normal: vec3f, spread: f32 }
struct Scan { layer: f32, size: vec2f, lean: f32, tone: f32, rough: f32 }
struct Placing { at: vec2f, across: vec2f, up: vec2f }
struct Crossed { placing: Placing, share: f32 }

@group(0) @binding(7) var scans: texture_2d_array<f32>;
@group(0) @binding(9) var scanning: sampler;

fn tiling(f: u32) -> vec2f {
    switch (f) {
        case JadeTile: { return vec2f(0.245, 1.09); }
        case NavyTile: { return vec2f(0.52, 0.52); }
        case Brick: { return vec2f(0.94, 0.36); }
        default: { return vec2f(0.65, 0.65); }
    }
}

fn tileSide(f: u32) -> f32 {
    switch (f) {
        case Stone, Chip: { return 1.9685039; }
        case Marble, Porcelain, Granite: { return 2.6246719; }
        case Kota: { return 1.8372703; }
        case Terracotta: { return 0.98425197; }
        case Cement: { return 0.656168; }
        default: { return 0; }
    }
}

fn baseOf(f: u32) -> u32 {
    switch (f) {
        case Knit, Linen: { return Fabric; }
        case Varnish, Bark, Wicker: { return Timber; }
        case Leather: { return Plaster; }
        case Soil: { return Road; }
        default: { return f; }
    }
}

fn isRaised(f: u32, floored: bool) -> bool {
    if (f < 32) { return ((lowRaised >> f) & 1) != 0 || (floored && tileSide(f) > 0); }
    return f <= Herringbone || f == Carpet || f == Siding || f == Shingles;
}

fn shown(cells: f32, footprint: f32) -> f32 { return 1 - eased(0.25, 0.8, cells * footprint); }
fn grainShown(cells: f32, width: f32) -> f32 { return 1 - eased(0.5, 1.0, cells * width); }

fn seam(at: vec3f, size: f32, width: f32, soft: f32, footprint: f32) -> vec3f {
    let blur = soft + footprint;
    return groove(at / size, width / size, blur / size) * min((width + soft) / (width + blur) * 1.2, 1.0);
}

fn alternate(row: vec3f) -> vec3f { return row - floor(row * 0.5) * 2; }

fn beads(u: vec3f, s: vec3f) -> vec3f {
    let low = floor(s);
    let a = fract(u + alternate(low) * 0.5);
    let b = s - low;
    return 16 * a * (1 - a) * b * (1 - b);
}

fn blockAt(x: f32, y: f32) -> Block {
    let u = (x + y) * 1.8130943;
    let w = (y - x) * 1.8130943;
    let i = whole(u);
    let j = whole(w);
    let k = clamp((i - j) - 10 * whole(f32(i - j) * 0.1), 0, 9);
    let lies = k < 5;
    let start = select(j + k - 9, i - k, lies);
    let across = select(u - f32(i), w - f32(j), lies);
    let along = select(w, u, lies) - f32(start);
    return Block(across, along, min(min(across, 1 - across), min(along, 5 - along)), hashOf(start, select(i * 2 + 1, j * 2, lies)), lies);
}

fn grain(across: vec3f, along: vec3f, width: f32) -> vec4f {
    let fine = grainShown(118, width);
    let broad = grainShown(44, width);
    var pore = vec3f(0);
    var ridge = vec3f(0);
    if (fine > 0) { pore = smoothed(0.62, 0.92, noise3(across * 118, along * 2.6)) * fine; }
    if (broad > 0) { ridge = (noise3(across * 44, along * 0.9) - 0.5) * broad; }
    return vec4f(ridge * 0.0022 + (noise3(across * 9, along * 0.35) - 0.5) * 0.003 - pore * 0.002, ridge.x * 0.16 - pore.x * 0.22);
}

fn floorCorner(room: u32) -> vec2f {
    let r = roomRow(room);
    return vec2f(r.x, r.y) - vec2f(vec2u(r.floorStart & 0xffff, r.floorStart >> 16)) / 512;
}

fn relief(f: u32, x: vec3f, y: vec3f, z: vec3f, floored: bool, corner: vec2f, footprint: f32, reach: vec4f, width: f32, real: bool) -> vec4f {
    let along = x + y;
    var h = vec4f(0);
    switch (f) {
        case Brick: {
            let u = along + alternate(floor(z / 0.36)) * 0.47;
            let joint = max(seam(u, 0.94, 0.008, 0.019, reach.w), seam(z, 0.36, 0.008, 0.018, reach.z));
            let near = shown(40, footprint);
            var rough = vec3f(0);
            if (near > 0) { rough = (layered3(along * 20, z * 20, 2) - 0.375) * near; }
            return vec4f(rough * 0.009 - joint * 0.022, rough.x * 0.3 - joint.x * 0.25);
        }
        case JadeTile, ClayTile, NavyTile: {
            let size = tiling(f);
            let joint = max(seam(along, size.x, 0.004, 0.022, reach.w), seam(z, size.y, 0.004, 0.022, reach.z));
            return vec4f((noise3(along * 3.4 + floor(along / size.x) * 5, z * 3.4 + floor(z / size.y) * 7) - 0.5) * 0.0014 - joint * 0.012, joint.x * -0.3);
        }
        case Ashlar: {
            let u = along + floor(z * 0.91) * 1.1025641;
            let joint = max(seam(u, 2.5641026, 0.01, 0.031, reach.w), seam(z, 1.0989011, 0.009, 0.024, reach.z));
            let near = shown(27, footprint);
            var rough = vec3f(0);
            if (near > 0) { rough = (layered3(along * 9, z * 9, 3) - 0.44) * near; }
            return vec4f(rough * 0.014 - joint * 0.02, rough.x * 0.3 - joint.x * 0.35);
        }
        case Oak: {
            if (!real) { h = grain(x, y, width); }
            if (!floored) { return h; }
            let board = floor((x - corner.x) / 0.75);
            let turn = board - floor(board / 3) * 3;
            let joint = max(seam(x - corner.x - 0.014, 0.75, 0.014, 0.012, reach.x), seam(y - corner.y - 1.012 - turn * 2.6, 8.3, 0.012, 0.012, reach.y));
            return h - vec4f(joint * 0.005, joint.x * 0.25);
        }
        case Timber: { return grain(along, z, width); }
        case Slat: {
            let near = shown(18, footprint);
            let g = grain(along, z, width) * 0.6;
            if (near <= 0) { return g; }
            let soft = select(min(reach.w * 3.175, 0.1), 0.0, has(detailed));
            let strip = fract(along * 6.35);
            let top = smoothed(0.2 - soft, 0.3 + soft, strip) * (1 - smoothed(0.95 - soft, 1.0, strip)) - 1;
            return vec4f(top * (0.03 * near), top.x * 0.3 * near) + g;
        }
        case TileRoofAlongX, TileRoofAlongY: {
            let row = z * 3.12;
            let near = shown(16, footprint);
            var rough = vec3f(0);
            if (near > 0) { rough = (noise3(along * 16, z * 16) - 0.5) * near; }
            let u = fract(select(y, x, f == TileRoofAlongX) * 1.65) - 0.5;
            let dome = sqrt(max(0.26 - u * u, vec3f(0)));
            return vec4f(dome * 0.12 + (1 - row + floor(row)) * 0.05 + rough * 0.008, dome.x * 0.5 - 0.22 + rough.x * 0.2);
        }
        case ZincRoofAlongX, ZincRoofAlongY: {
            let u = select(y, x, f == ZincRoofAlongX) * 0.735;
            return vec4f((1 - smoothed(0.02, 0.06, abs(u - floor(u + 0.5)))) * 0.09, 0);
        }
        case Fabric: {
            let u = x + z;
            let s = y - z;
            let near = shown(220, footprint);
            let broad = shown(37, footprint);
            var slub = vec3f(0);
            if (broad > 0) { slub = (noise3(u * 23, s * 37) - 0.5) * broad; }
            h = vec4f((noise3(along * 5, z * 5) - 0.5) * 0.0012 + slub * 0.0004, slub.x * 0.05 + (noise1(along.x * 2.3, z.x * 2.3) - 0.5) * 0.09);
            if (near <= 0) { return h; }
            let yarn = (beads(u * 32, s * 64) - 0.44) * near;
            return h + vec4f(yarn * 0.0022, yarn.x * 0.16);
        }
        case Carpet: {
            let near = shown(32, footprint);
            let broad = shown(14, footprint);
            var band = 0.0;
            if (broad > 0) { band = (noise1(x.x * 0.7, y.x * 14) - 0.5) * broad; }
            h.w = band * 0.16 + (noise1(x.x * 1.3, y.x * 1.3) - 0.5) * 0.08;
            if (near <= 0) { return h; }
            let knot = (beads(x * 16, (y + z) * 32) - 0.44) * near;
            return h + vec4f(knot * 0.0045, knot.x * 0.2);
        }
        case Plaster: {
            let s = z + (x - y) * 0.45;
            let near = shown(42, footprint);
            var fine = vec3f(0);
            if (near > 0) { fine = (layered3(along * 21, s * 21, 2) - 0.375) * near; }
            return vec4f((layered3(along * 3.6, s * 3.6, 2) - 0.375) * 0.0016 + fine * 0.0007, fine.x * 0.025);
        }
        case Grass: {
            let broad = shown(9, footprint);
            let near = shown(46, footprint);
            var tuft = vec3f(0);
            var blade = vec3f(0);
            if (broad > 0) { tuft = (layered3(x * 9, y * 9, 3) - 0.44) * broad; }
            if (near > 0) { blade = (noise3(x * 58 + y * 14, y * 21 - x * 9) - 0.5) * near; }
            return vec4f(tuft * 0.07 + blade * 0.03, tuft.x * 0.8 + blade.x * 0.55);
        }
        case Road: {
            let near = shown(48, footprint);
            if (near <= 0) { return h; }
            let rough = (layered3(x * 24, y * 24, 2) - 0.375) * near;
            return vec4f(rough * 0.014, rough.x * 0.3);
        }
        case Siding: {
            let row = z * 2;
            let board = floor(row);
            let lap = seam(z + 0.024, 0.5, 0.012, 0.02, reach.z);
            let joint = seam(along + board * 4.7, 12, 0.004, 0.006, reach.w);
            let near = shown(64, footprint);
            var fine = vec3f(0);
            if (near > 0) { fine = (noise3(along * 2.2, z * 64) - 0.5) * near; }
            return vec4f((board - row) * (0.045 * shown(4, footprint)) - lap * 0.016 - joint * 0.006 + fine * 0.0014, fine.x * 0.06 - lap.x * 0.45 - joint.x * 0.25);
        }
        case Shingles: {
            let row = z * 2.4;
            let course = floor(row);
            let u = x + alternate(course) * 0.5 + noise3(course, vec3f(3)) * 0.16;
            let lap = seam(z + 0.022, 0.41666667, 0.012, 0.02, reach.z);
            let slot = seam(u, 1, 0.01, 0.012, reach.x);
            let near = shown(120, footprint);
            var grit = vec3f(0);
            if (near > 0) { grit = (layered3(x * 60, z * 60, 2) - 0.375) * near; }
            return vec4f((course - row) * (0.02 * shown(4.8, footprint)) - lap * 0.01 - slot * 0.014 + grit * 0.004, grit.x * 0.3 - lap.x * 0.45 - slot.x * 0.4);
        }
        case Steel: {
            let near = shown(150, footprint);
            let far = shown(34, footprint);
            var fine = vec3f(0);
            var broad = 0.0;
            if (near > 0) { fine = (noise3(along * 1.4, z * 150) - 0.5) * near; }
            if (far > 0) { broad = (noise1(along.x * 0.35, z.x * 34) - 0.5) * far; }
            return vec4f(fine * 0.0011, fine.x * 0.24 + broad * 0.24);
        }
        case Stone: {
            if (!real) {
                let near = shown(38, footprint);
                var fine = vec3f(0);
                if (near > 0) { fine = (noise3(along * 38, (y + z) * 38) - 0.5) * near; }
                h = vec4f((layered3(along * 4, (y + z) * 4, 2) - 0.375) * 0.004 + fine * 0.0022, fine.x * 0.08);
            }
        }
        case Granite: {
            let near = shown(70, footprint);
            if (!real && near > 0) { h = vec4f((noise3(along * 70, (y + z) * 70) - 0.5) * (0.0009 * near), 0); }
        }
        case Kota: {
            let near = shown(20, footprint);
            if (near > 0) {
                let cleft = (layered3(x * 5, (y + z) * 5, 3) - 0.44) * near;
                h = vec4f(cleft * 0.008, cleft.x * 0.2);
            }
        }
        case Terracotta: {
            if (!real) {
                let near = shown(68, footprint);
                var fine = vec3f(0);
                if (near > 0) { fine = (layered3(along * 34, (y + z) * 34, 2) - 0.375) * near; }
                h = vec4f((noise3(along * 6, (y + z) * 6) - 0.5) * 0.007 + fine * 0.0034, fine.x * 0.16);
            }
        }
        case Cement: {
            let near = shown(34, footprint);
            if (near > 0) { h = vec4f((noise3(x * 34, y * 34) - 0.5) * (0.0016 * near), 0); }
        }
        case Concrete: {
            let near = shown(40, footprint);
            var pit = vec3f(0);
            var fine = vec3f(0);
            if (near > 0) {
                pit = smoothed(0.86, 0.96, noise3(x * 31 + z * 31, y * 31 + 5)) * near;
                fine = (noise3(along * 40, (y + z) * 40) - 0.5) * near;
            }
            return vec4f((layered3(along * 3, (y + z) * 3, 3) - 0.44) * 0.007 + fine * 0.0016 - pit * 0.004, fine.x * 0.06 - pit.x * 0.16);
        }
        case Herringbone: {
            let near = shown(24, footprint);
            if (near <= 0) { return h; }
            var joint = vec3f(0);
            for (var i = 0; i < 3; i++) { joint[i] = near * (1 - eased(0.008, 0.02 + max(reach.x, reach.y), blockAt(x[i], y[i]).edge * 0.5515433)); }
            return vec4f(joint * -0.005, joint.x * -0.2);
        }
        default: {}
    }
    let side = tileSide(f);
    if (!floored || side == 0) { return h; }
    let fired = f == Terracotta;
    let strip = select(select(0.014, 0.0065, side > 2.6), 0.002, f == Cement);
    let soft = select(0.012, 0.035, fired);
    let origin = select(corner + strip, vec2f(0), f == Cement);
    let joint = max(seam(x - origin.x, side, strip, soft, reach.x), seam(y - origin.y, side, strip, soft, reach.y));
    return h - vec4f(joint * select(0.005, 0.012, fired), joint.x * select(0.16, 0.3, fired));
}

fn laid(p: vec3f, n: vec3f) -> vec3f {
    let lean = length(n.xy);
    if (lean < 0.05) { return vec3f(p.x, 0, p.y); }
    return vec3f((p.y * n.x - p.x * n.y) / lean, 0, p.z / lean);
}

fn folded(p: vec3f, n: vec3f) -> vec3f { return vec3f(select(p.xy, -p.xy, n.xy * n.z > vec2f(0.01)), p.z); }

fn grainCoordinates(p: vec3f, direction: u32) -> vec3f {
    let axis = select((direction & 31) << 1, direction & 63, direction >= 128);
    let depth = select(0.0, p.z, direction >= 128);
    if (axis == 0) { return vec3f(p.y, depth, p.x); }
    if (axis == 32) { return vec3f(p.x, depth, p.y); }
    let angle = f32(axis) * 0.0490873852;
    let s = sin(angle);
    let c = cos(angle);
    return vec3f(p.y * c - p.x * s, depth, p.x * c + p.y * s);
}

fn reachOf(n: vec3f, view: vec3f, footprint: f32) -> vec4f {
    let facing = dot(n, view);
    let way = unitOr(view - n * facing, basis(n).across);
    let across = cross(n, way) * footprint;
    let along = way * (footprint / max(facing, 0.25));
    let a = vec4f(along, along.x + along.y);
    let b = vec4f(across, across.x + across.y);
    return sqrt(a * a + b * b) + 1e-5;
}

fn grainWidth(f: u32, n: vec3f, view: vec3f, footprint: f32, direction: u32) -> f32 {
    let b = basis(n);
    var a = b.across;
    var c = b.up;
    if (direction != 0) {
        a = grainCoordinates(a, direction);
        c = grainCoordinates(c, direction);
    }
    let across = select(vec2f(a.x + a.y, c.x + c.y), vec2f(a.x, c.x), f == Oak);
    let along = dot(across, vec2f(dot(b.across, view), dot(b.up, view))) / max(dot(n, view), 0.05);
    return footprint * sqrt(dot(across, across) + along * along);
}

fn lacqueredPores(p: vec3f, width: f32) -> f32 {
    let pore = smoothed(0.6, 0.92, noise3((p.x + p.y) * vec3f(48, 130, 420), p.z * vec3f(0.9, 2.6, 7)));
    return 1 - dot(pore, vec3f(0.08, 0.2, 0.2) * vec3f(grainShown(48, width), grainShown(130, width), grainShown(420, width)));
}

fn raisedAt(f: u32, p: vec3f, n: vec3f, room: u32, footprint: f32, reach: vec4f, width: f32, direction: u32, real: bool) -> Raised {
    var r = Raised(n, n, 1, 0, false);
    let floored = isFloor(p, n, room);
    if (footprint > 0.25 || !isRaised(f, floored) || (real && (f == Fabric || f == Timber || f == Carpet || f == Plaster || f == Grass))) { return r; }
    let b = basis(n);
    var corner = vec2f(0);
    if (floored) { corner = floorCorner(room); }
    let size = max(footprint, 0.0025);
    var a = b.across * size;
    var c = b.up * size;
    if (direction != 0) {
        a = grainCoordinates(a, direction);
        c = grainCoordinates(c, direction);
    } else if (f == Shingles) {
        a = laid(a, n);
        c = laid(c, n);
    }
    let height = relief(f, p.x + vec3f(0, a.x, c.x), p.y + vec3f(0, a.y, c.y), p.z + vec3f(0, a.z, c.z), floored, corner, max(max(reach.x, reach.y), max(reach.z, footprint)), reach, width, real);
    let slope = clamp((height.yz - height.x) / size, vec2f(-0.8), vec2f(0.8));
    let part = footprint / (footprint + 0.02);
    r.normal = normalize(n - b.across * slope.x - b.up * slope.y);
    r.hollow = clamp(1 + height.w, 0.45, 1.2);
    r.spread = dot(slope, slope) * part * part;
    r.raised = true;
    return r;
}

fn isFloor(p: vec3f, n: vec3f, room: u32) -> bool { return room != nowhere && n.z > 0.9 && p.z < roomRow(room).base + 0.1; }

fn hasVariation(f: u32) -> bool {
    if (f < 32) { return ((lowVaried >> f) & 1) != 0; }
    return (f <= Herringbone && f != Cement) || f == Siding || f == Shingles;
}

fn cloud(p: vec2f, scales: vec4f, shares: vec4f) -> f32 { return dot(noise4(p.x * scales, p.y * scales) - 0.5, shares); }

fn draw(a: i32, b: i32, most: u32) -> f32 { return f32(hashOf(a, b) & most); }

fn tileTone(p: vec2f, corner: vec2f, size: f32, spread: u32) -> f32 {
    let at = (p - corner) / size;
    return draw(whole(at.x), whole(at.y), spread * 2 - 1) - f32(spread);
}

fn herringboneTone(x: f32, y: f32, real: bool) -> f32 {
    let k = blockAt(x, y);
    if (k.edge < 0.014) { return -42; }
    let tone = (f32(k.seed & 15) - 7) * 1.7 - unit(1 - k.edge * 22) * 9;
    if (real) { return tone; }
    let shift = f32((k.seed >> 8) & 255);
    let grain = noise2(k.across * vec2f(3, 24) + shift, k.along * vec2f(0.34, 0.43)) - 0.5;
    return tone + grain.x * 12 + grain.y * 15;
}

fn cementColour(p: vec2f, footprint: f32) -> vec3f {
    let at = abs(fract(p * 1.524) - 0.5);
    let soft = 1 / (0.012 + footprint * 1.524);
    let corner = length(0.5 - at);
    let high = max(at.x, at.y);
    let low = min(at.x, at.y);
    let star = min(high, (high + low) * 0.70710678) - 0.19;
    let ring = abs(corner - 0.26) - 0.045;
    let petal = 0.5 - high + low - 0.09;
    let ink = unit(0.5 - min(min(star, ring), petal) * soft);
    let accent = unit(0.5 - min(length(at) - 0.085, corner - 0.1) * soft);
    return mix(mix(vec3f(0.71, 0.66, 0.56), vec3f(0.05, 0.112, 0.14), ink), vec3f(0.38, 0.118, 0.065), accent);
}

fn lineShare(away: f32, part: f32, width: f32) -> f32 { return unit((part - away) / width + 0.5) * min(2 * part / width, 1.0); }

fn variation(f: u32, p: vec3f, roomed: bool, corner: vec2f, reach: vec4f, width: f32, real: bool) -> f32 {
    if (real && (f == Grass || f == Porcelain)) { return 0; }
    let x = p.x;
    let y = p.y;
    let z = p.z;
    switch (f) {
        case Grass, Road: {
            let n = noise2(x * vec2f(0.19, 1.28), y * vec2f(0.19, 1.28)) - 0.5;
            let speckle = draw(whole(x * 63), whole(y * 64), 31) - 16;
            if (f == Grass) { return n.x * 21 + n.y * 10 + speckle / 3; }
            return n.x * 9 + n.y * 4 + speckle * 0.25;
        }
        case Oak, Timber: {
            let along = select(z, y, f == Oak);
            var across = select(x + y, x, f == Oak);
            var offset = 0.0;
            if (f == Oak && roomed) {
                let board = whole((across - corner.x) / 0.75);
                let shift = f32(board % 3) * 2.6;
                let seed = hashOf(board, whole((along - corner.y - 1 - shift) / 8.3));
                offset = f32(seed & 15) - 7;
                across += f32((seed >> 11) & 255) * 0.063;
            }
            if (real) { return offset; }
            let wide = noise2(across * vec2f(1.3, 7.8), along * vec2f(0.53, 0.86));
            let grain = across + 0.065 * wide.x + 0.012 * wide.y;
            let fine = noise2(grain * vec2f(24, 91), along * vec2f(0.73, 1.3));
            let ring = fract(grain * 5.3 + wide.x * 1.7 + along * 0.06);
            let late = eased(0.25, 0.85, ring) * (1 - eased(0.85, 1.0, ring));
            return offset + (wide.x - 0.5) * 12 + (fine.x - 0.5) * 12 * grainShown(24, width) + (fine.y - 0.5) * 13 * grainShown(91, width) + 4 - mix(0.38, late, grainShown(14, width)) * 14;
        }
        case Marble: {
            let u = vec2f(x + z * 0.61, y + z * 0.83);
            let across = u.x * 0.86 + u.y * 0.51;
            let along = u.y * 0.86 - u.x * 0.51;
            let bend = noise4(across * vec4f(0.33, 0.41, 1.5, 3.7) + vec4f(0, 19, 7, 41), along * vec4f(0.27, 0.23, 0.9, 2.6) + vec4f(5, 0, 23, 11)) - 0.5;
            let cover = noise4(across * vec4f(0.23, 0.37, 0.7, 2.3) + vec4f(3, 13, 29, 17), along * vec4f(0.31, 0.44, 0.5, 1.9) + vec4f(47, 31, 17, 2));
            let turn = bend.z * 0.17 + bend.w * 0.045;
            let away = abs(fract(vec2f(across * 0.31 + bend.x * 0.9 + turn, across * 0.47 - along * 0.38 + bend.y * 1.2 - turn * 1.4)) - 0.5);
            let part = vec2f(eased(0.2, 0.75, cover.x), eased(0.3, 0.8, cover.y));
            return (cover.z - 0.5) * 9 + (cover.w - 0.5) * 4 - (unit(1 - away.x * 75) * 30 + unit(1 - away.x * 11) * 9) * (0.25 + 0.75 * part.x) - (unit(1 - away.y * 80) * 19 + unit(1 - away.y * 16) * 5) * part.y;
        }
        case Brick, JadeTile, ClayTile, NavyTile: {
            let size = tiling(f);
            let row = floor(z / size.y);
            var u = x + y;
            if (f == Brick && (i32(row) & 1) != 0) { u += size.x * 0.5; }
            let column = floor(u / size.x);
            let across = u - column * size.x;
            let up = z - row * size.y;
            let a = min(across, size.x - across);
            let b = min(up, size.y - up);
            let joint = max(lineShare(a, 0.006, reach.w), lineShare(b, 0.006, reach.z));
            return mix((draw(i32(column), i32(row), 15) - 7) + unit(1 - min(a, b) * 51) * 18, select(64.0, 26.0, f == Brick), joint);
        }
        case Slat: {
            let strip = (x + y) * 6.35;
            let past = saturate((fract(strip) - vec3f(0.195, 0.255, 0.938)) / (reach.w * 6.35) + 0.5);
            let face = draw(i32(strip * 14), i32(z * 4), 7) - 4 + draw(whole(strip), 0, 31) - 16;
            return mix(mix(mix(-78, -28, past.x), face, past.y), 18, past.z);
        }
        case Ashlar: {
            let row = floor(z * 0.91);
            let u = (x + y) * 0.39 + row * 0.43;
            if (abs(fract(u) - 0.5) > 0.493 || abs(z * 0.91 - row - 0.5) > 0.484) { return -22; }
            return draw(i32(u * 98), i32(z * 52), 15) - 8 + draw(i32(row), whole(u), 31) - 16;
        }
        case TileRoofAlongX, TileRoofAlongY: {
            let row = z * 3.12;
            let u = select(y, x, f == TileRoofAlongX) * 1.65;
            let s = fract(row);
            let edge = select(select(0.0, 7.0, s > 0.88), -28.0, s < 0.087);
            return (draw(whole(u), whole(row), 15) - 15) + abs(fract(u) - 0.5) * 32 + edge;
        }
        case ZincRoofAlongX, ZincRoofAlongY: {
            let u = select(y, x, f == ZincRoofAlongX) * 0.735;
            let strip = fract(u);
            if (strip < 0.035) { return 36; }
            if (strip < 0.085) { return -21; }
            return draw(whole(u), 0, 7) - 3;
        }
        case Siding: {
            let board = whole(z * 2);
            return draw(board, whole((x + y + f32(board) * 4.7) / 12), 7) - 4 + cloud(vec2f(x + y, z), vec4f(0.31, 1.7, 0, 0), vec4f(6, 3, 0, 0));
        }
        case Shingles: {
            let course = whole(z * 2.4);
            let u = x + f32(course & 1) * 0.5 + noise1(f32(course), 3) * 0.16;
            return (draw(whole(u), course, 31) - 16) * 0.8 + (draw(whole(x * 90), whole(z * 90), 15) - 8) + cloud(vec2f(x, z), vec4f(0.17, 0.83, 0, 0), vec4f(8, 5, 0, 0));
        }
        case Porcelain: { return cloud(p.xy, vec4f(0.7, 2.6, 0, 0), vec4f(9, 5, 0, 0)); }
        case Concrete: { return cloud(p.xy, vec4f(0.45, 1.9, 8, 0), vec4f(17, 13, 6, 0)); }
        case Kota: { return tileTone(p.xy, corner, 1.8372703, 8) + cloud(p.xy, vec4f(0.8, 3.1, 11, 0), vec4f(18, 11, 5, 0)); }
        case Terracotta: {
            let tone = tileTone(p.xy, corner, 0.98425197, 16);
            if (real) { return tone; }
            return tone + cloud(p.xy, vec4f(4.6, 17, 0, 0), vec4f(18, 9, 0, 0));
        }
        case Granite: {
            let speck = hashOf(whole((x + z) * 110), whole((y + z) * 110)) & 7;
            let tone = select(select(select(0.0, 18.0, speck == 3), -24.0, speck < 3), 44.0, speck == 0);
            return tone + cloud(p.xy + z, vec4f(2.4, 15, 0, 0), vec4f(10, 26, 0, 0));
        }
        case Herringbone: { return herringboneTone(x, y, real); }
        case Stone, Chip: {
            let a = i32((x + z) * 71);
            let b = i32((y + z) * 71);
            let speck = hashOf(a / 4, b / 4);
            if (f == Chip && (speck & 15) < 2 && (a & 3) != 0 && (b & 3) != 0) { return select(33.0, -66.0, (speck & 16) != 0); }
            return draw(a, b, 7) - 4;
        }
        default: { return 0; }
    }
}

fn glossOf(f: u32) -> vec2f {
    switch (f) {
        case Enamel: { return vec2f(0.055, 0.04); }
        case Polished: { return vec2f(0.05, 0.07); }
        case Glazed: { return vec2f(0.055, 0.05); }
        case Oak: { return vec2f(0.04, 0.33); }
        case Timber: { return vec2f(0.038, 0.36); }
        case Slat: { return vec2f(0.04, 0.42); }
        case Marble: { return vec2f(0.05, 0.08); }
        case Chip: { return vec2f(0.045, 0.24); }
        case Stone: { return vec2f(0.04, 0.34); }
        case Porcelain: { return vec2f(0.045, 0.22); }
        case Granite: { return vec2f(0.05, 0.07); }
        case Kota: { return vec2f(0.045, 0.2); }
        case Terracotta: { return vec2f(0.04, 0.4); }
        case Cement: { return vec2f(0.042, 0.3); }
        case Concrete: { return vec2f(0.04, 0.28); }
        case Herringbone: { return vec2f(0.04, 0.33); }
        case JadeTile, ClayTile, NavyTile: { return vec2f(0.055, 0.09); }
        case ZincRoofAlongX, ZincRoofAlongY: { return vec2f(0.16, 0.42); }
        case Plaster: { return vec2f(0.03, 0.7); }
        case Plain, Siding: { return vec2f(0.035, 0.46); }
        case Leather: { return vec2f(0.042, 0.42); }
        case CarPaint, Ceramic: { return vec2f(0.055, 0.05); }
        case Rubber, Paper: { return vec2f(0.035, 0.6); }
        case Plastic: { return vec2f(0.045, 0.25); }
        case Varnish: { return vec2f(0.05, 0.1); }
        case Wicker: { return vec2f(0.035, 0.5); }
        default: { return vec2f(0, 1); }
    }
}

fn curved(r: Rounding, p: vec3f, straight: vec3f) -> Rounded {
    let curvature = vec3f(r.third, bitcast<f32>(r.thirdWord));
    if (curvature.z == 0 && abs(straight.z) > 0.99) { return Rounded(p, straight, 0); }
    let lean = vec2f(bitcast<f32>(r.firstWord), bitcast<f32>(r.secondWord));
    let away = p - r.first - vec3f(lean * (p.z - r.first.z), 0);
    var n = (away - clamp(away, -r.second, r.second)) * curvature;
    n.z -= dot(lean, n.xy);
    let size = dot(n, n);
    if (size < 1e-9) { return Rounded(p, straight, 0); }
    n *= select(1.0, -1.0, dot(n, straight) < 0) / sqrt(size);
    let bending = select(vec3f(0), curvature, abs(away) > r.second);
    return Rounded(p, n, dot(bending, bending) / size);
}

fn bent(r: Rounding, p: vec3f, straight: vec3f) -> Rounded {
    let s = unit(dot(p, r.first) + r.third.x);
    let q = unit(dot(p, r.second) + r.third.y);
    let normal = cross(r.first, r.second);
    let size = 1 / max(dot(normal, normal), 1e-24);
    let open = r.thirdWord == noNormal;
    let both = select(s * q, 0.0, open);
    let across = cross(r.second, normal) * size;
    let up = cross(normal, r.first) * size;
    let a = unpackedNormal(r.firstWord);
    let b = unpackedNormal(r.secondWord);
    let c = unpackedNormal(r.thirdWord);
    let d = unpackedNormal(r.lastWord);
    let low = across * s + up * q;
    let high = low - up;
    let shares = vec4f(1 - s - q + both, s - both, both, q - both);
    let rises = shares * abs(vec4f(dot(low, a), dot(low - across, b), dot(high - across, c), dot(high, d)));
    let sum = a * shares.x + b * shares.y + c * shares.z + d * shares.w;
    let lift = a * rises.x + b * rises.y + c * rises.z + d * rises.w;
    let side = select(1.0, -1.0, dot(sum, straight) < 0);
    let closed = select(1.0, 0.0, open);
    let first = mix(b - a, c - d, q * closed);
    let second = mix(d - a, c - b, s * closed);
    let spread = dot(first, first) * dot(r.first, r.first) + dot(second, second) * dot(r.second, r.second);
    return Rounded(p + lift * side, unitOr(sum * side, straight), spread / max(dot(sum, sum), 0.01));
}

fn lawn(c: vec3f, p: vec3f, footprint: f32) -> vec3f {
    let scales = vec4f(0.013, 0.071, 0.43, 3.7);
    let seen = vec4f(shown(0.013, footprint), shown(0.071, footprint), shown(0.43, footprint), shown(3.7, footprint));
    let n = (noise4(p.x * scales + p.y * vec4f(0, 0, 0.05, 1) + vec4f(3, 0, 0, 0), p.y * scales - p.x * vec4f(0, 0, 0.05, 1) + vec4f(0, 7, 3, 0)) - 0.5) * seen;
    let dry = unit(0.36 + n.x * 0.8 + n.y * 0.75 + n.z * 0.45);
    return c * mix(vec3f(0.5, 0.66, 0.31), vec3f(0.98, 0.9, 0.52), dry) * (1 + n.w * 0.75 + n.z * 0.35);
}

fn leafSurface(skin: Skin, p: vec3f, straight: vec3f) -> Surface {
    let leaf = leafAt(skin.link >> 12);
    let away = p - leaf.center;
    let x = dot(away, leaf.across) / dot(leaf.across, leaf.across);
    let y = dot(away, leaf.up) / dot(leaf.up, leaf.up);
    let at = (vec2f(x, y) * 0.5 + 0.5) * 192;
    var tone = 0.0;
    if (all(at >= vec2f(0)) && all(at < vec2f(192))) { tone = f32(patternAt((leaf.pattern * 192 + u32(at.y)) * 192 + u32(at.x))) / 200; }
    let detail = unitOr(leaf.across, vec3f(1, 0, 0)) * (x * 0.75 + (tone - 0.6) * 0.7) + unitOr(leaf.up, vec3f(0, 0, 1)) * (y * 0.65);
    let paint = linear(skin.paint);
    var lean = straight * 0.55 + detail + vec3f(0, 0, 0.4);
    if (leaf.radial != noNormal) { lean = unpackedNormal(leaf.radial) + detail * 0.36; }
    let n = unitOr(lean, straight);
    let warmth = clamp(0.38 + 0.35 * n.z + 0.42 * dot(n, v.sun), 0.0, 1.0);
    let tint = mix(vec3f(0.54, 0.75, 0.65), vec3f(0.86, 0.91, 0.49), warmth);
    let colour = select(greyed(paint, 0.1) * tint * (0.5 + 0.5 * tone), paint * (0.27 + 0.53 * tone * tone), leaf.blossom != 0);
    return Surface(n, n, colour, vec3f(0), 1, 0, 1, 0, LeafBody, false);
}

fn scanOf(f: u32) -> Scan {
    if (!has(scanned)) { return Scan(-1, vec2f(1), 0, 0, 0); }
    switch (f) {
        case Oak, Timber, Herringbone: { return Scan(0, vec2f(2.3, 4.6), 0.05, 0.2, 0.25); }
        case Varnish: { return Scan(0, vec2f(2.3, 4.6), 0.01, 0.17, 0.3); }
        case Marble: { return Scan(1, vec2f(5.2), 0, 0.07, 0.4); }
        case Porcelain: { return Scan(1, vec2f(5.2), 0, 0.09, 0.3); }
        case Fabric, Linen: { return Scan(2, vec2f(0.984), 0.3, 0.2, 0); }
        case Knit: { return Scan(2, vec2f(1.7), 0.4, 0.24, 0); }
        case Carpet: { return Scan(3, vec2f(5.58), 0.42, 0.25, 0); }
        case Plaster: { return Scan(4, vec2f(6.56), 0.03, 0, 0); }
        case JadeTile, ClayTile, NavyTile: { return Scan(5, vec2f(3.3), 0, 0.03, 0.4); }
        case Terracotta, Stone, Granite: { return Scan(5, vec2f(3.3), 0.05, 0.1, 0.25); }
        case Grass: { return Scan(6, vec2f(4.6), 0.45, 0.75, 0); }
        default: { return Scan(-1, vec2f(1), 0, 0, 0); }
    }
}

fn dealt(seed: u32) -> vec2f { return vec2f(vec2u(seed & 255, (seed >> 8) & 255)) * 0.0231; }

fn timbered(p: vec3f, n: vec3f, direction: u32) -> vec3f {
    if (direction == 0) { return select(vec3f(p.x + p.y, 0, p.z), vec3f(p.x, p.z, p.y), n.z * n.z > 0.5); }
    let along = grainCoordinates(p, direction);
    return vec3f(along.x, p.z, along.z);
}

fn upright(p: vec3f, a: vec3f, c: vec3f) -> Placing { return Placing(vec2f(p.x + p.y, p.z), vec2f(a.x + a.y, a.z), vec2f(c.x + c.y, c.z)); }

fn placed(f: u32, p: vec3f, a: vec3f, c: vec3f, n: vec3f, direction: u32, floored: bool, corner: vec2f) -> Placing {
    let side = tileSide(f);
    switch (f) {
        case Herringbone: {
            let k = blockAt(p.x, p.y);
            let lie = select(vec2f(-0.70710678, 0.70710678), vec2f(0.70710678), k.lies);
            let across = vec2f(-lie.y, lie.x);
            return Placing(vec2f(k.across, k.along) * 0.39 + dealt(k.seed), vec2f(dot(a.xy, across), dot(a.xy, lie)), vec2f(dot(c.xy, across), dot(c.xy, lie)));
        }
        case Oak: {
            if (floored) {
                let at = p.xy - corner;
                let board = floor((at.x - 0.014) / 0.75);
                let turn = board - floor(board / 3) * 3;
                return Placing(at + dealt(hashOf(whole(board), whole((at.y - 1.012 - turn * 2.6) / 8.3))), a.xy, c.xy);
            }
        }
        case Timber, Varnish: {
            let end = timbered(n, n, direction).z;
            let q = timbered(p, n, direction);
            let d = timbered(a, n, direction);
            let e = timbered(c, n, direction);
            if (end * end > 0.5) { return Placing(q.xy, d.xy, e.xy); }
            return upright(q, d, e);
        }
        case JadeTile, ClayTile, NavyTile: { return upright(p, a, c); }
        default: {}
    }
    let level = abs(n);
    if (level.z >= max(level.x, level.y)) {
        var cell = vec2f(0);
        if (floored && side > 0) { cell = floor((p.xy - corner) / side); }
        return Placing(p.xy + dealt(hashOf(whole(cell.x), whole(cell.y))), a.xy, c.xy);
    }
    if (level.x > level.y) { return Placing(p.yz, a.yz, c.yz); }
    return Placing(p.xz, a.xz, c.xz);
}

fn crossed(p: vec3f, a: vec3f, c: vec3f, n: vec3f) -> Crossed {
    let level = abs(n);
    let third = min(level.x, min(level.y, level.z));
    let most = most3(level);
    let next = level.x + level.y + level.z - most - third;
    let share = 0.5 * eased(0.6, 1.0, next / most);
    if (next == level.z) { return Crossed(Placing(p.xy, a.xy, c.xy), share); }
    if (next == level.x) { return Crossed(Placing(p.yz, a.yz, c.yz), share); }
    return Crossed(Placing(p.xz, a.xz, c.xz), share);
}

fn movingTexel(scan: Scan, at: vec2f, n: vec3f, view: vec3f, footprint: f32) -> vec4f {
    let scale = f32(textureDimensions(scans, 0).x) / scan.size.x;
    let level = log2(scale * footprint * inverseSqrt(max(dot(n, view), 0.05)));
    return textureSampleLevel(scans, scanning, at / scan.size, i32(scan.layer), level);
}

fn scannedAt(k: Scan, at: Placing, n: vec3f, view: vec3f, footprint: f32) -> vec4f {
    if (movingSurface) { return movingTexel(k, at.at, n, view, footprint); }
    let b = basis(n);
    let seen = vec2f(dot(b.across, view), dot(b.up, view));
    let size = length(seen);
    var way = vec2f(1, 0);
    if (size > 1e-4) { way = seen / size; }
    let near = vec2f(-way.y, way.x) * footprint;
    let far = way * (footprint / max(dot(n, view), 0.05));
    return textureSampleGrad(scans, scanning, at.at / k.size, i32(k.layer), (at.across * far.x + at.up * far.y) / k.size, (at.across * near.x + at.up * near.y) / k.size);
}

fn banded(rough: f32, usual: f32) -> f32 {
    if (usual < 0.105) { return clamp(rough, 0.04, 0.1); }
    if (usual <= 0.4) { return clamp(rough, 0.11, 0.395); }
    return clamp(rough, 0.405, 1.0);
}

override movingSurface: bool = false;

fn surfaceOf(skin: Skin, p: vec3f, n: vec3f, view: vec3f, footprint: f32, spread: f32) -> Surface {
    let finish = skin.paint >> 24;
    if (movingSurface && (finish == Plain || (finish == Plaster && (!has(sunny) || dot(n, v.sun) <= 0)))) {
        let gloss = select(glossOf(Plain), glossOf(Plaster), finish == Plaster);
        return Surface(n, n, skin.tone, vec3f(0), gloss.y, gloss.x, 1, spread, MatteBody, false);
    }
    let direction = select(0, finish, finish >= 64);
    var f = finish;
    if (direction != 0) { f = select(Timber, Varnish, select(direction >= 96, direction >= 192, direction >= 128)); }
    if (f == Leaf) { return leafSurface(skin, p, n); }
    let room = skin.link & 0xfff;
    var s = Surface(n, n, skin.tone, vec3f(0), 1, 0, 1, spread, MatteBody, false);
    let scan = scanOf(f);
    let real = scan.layer >= 0;
    let fine = select(footprint, footprint * 0.5, has(detailed));
    if (movingSurface && real && (f == Timber || f == Varnish || f == Plaster || scan.layer == 2 || scan.layer == 3)) {
        var u = vec3f(1, 0, 0);
        var w = vec3f(0, 1, 0);
        let z = vec3f(0, 0, 1);
        if (scan.layer == 0) {
            let x = timbered(u, n, direction);
            let y = timbered(w, n, direction);
            let up = timbered(z, n, direction);
            u = vec3f(x.x, y.x, up.x);
            w = vec3f(x.z, y.z, up.z);
            let end = dot(n, w);
            let depth = vec3f(x.y, y.y, up.y);
            if (end * end > 0.5) { w = depth; } else { u += depth; }
        } else if (abs(n.z) < max(abs(n.x), abs(n.y))) {
            if (abs(n.x) > abs(n.y)) { u = w; }
            w = z;
        }
        let texel = movingTexel(scan, vec2f(dot(p, u), dot(p, w)), n, view, fine);
        let lean = (texel.x * u + texel.y * w) * scan.lean;
        s.normal = normalize(n * (1 - dot(n, lean)) + lean);
        s.colour *= 1 + select(vec3f(1), vec3f(0.85, 1, 1.25), scan.layer == 0) * (scan.tone * texel.z);
        if (scan.layer == 2 || scan.layer == 3) { s.body = ClothBody; }
        else {
            let gloss = glossOf(f);
            let roughness = texel.w * scan.rough;
            s.rough = banded(gloss.y * (1 + roughness), gloss.y);
            s.shine = gloss.x * (1 - 0.6 * roughness);
        }
        return s;
    }
    var polish = 1.0;
    var r = Raised(n, n, 1, 0, false);
    let pattern = baseOf(f);
    var point = p;
    if (direction != 0) { point = grainCoordinates(p, direction); }
    else if (f == Shingles) { point = laid(p, n); }
    else if (f == Granite) { point = folded(p, n); }
    var width = footprint;
    if ((!real || !movingSurface) && (pattern == Oak || pattern == Timber || pattern == Slat)) { width = grainWidth(pattern, n, view, fine, direction); }
    var reach = vec4f(footprint);
    let joints = pattern == Brick || pattern == Slat || pattern == JadeTile || pattern == ClayTile || pattern == NavyTile;
    if (!has(detailed) && select(isRaised(pattern, true), joints, movingSurface)) { reach = reachOf(n, view, footprint); }
    if (hasVariation(pattern) && (footprint < 0.6 || f == Oak)) {
        var corner = vec2f(0);
        if (room != nowhere) { corner = floorCorner(room); }
        let change = i32(variation(pattern, point, room != nowhere, corner, select(reach, vec4f(1e-5), has(detailed)), width, real) * min(0.05 / footprint, 1.0));
        if (pattern == Marble || pattern == Porcelain) { polish = 1 + 0.012 * f32(change); }
        if (change != 0 || f == Grass) {
            s.colour = greyed(decoded(clamp(channels(skin.paint) + change, vec3i(0), vec3i(255))) * 0.86, 0.1);
            if (f == Grass) { s.colour = mix(skin.tone, greyed(s.colour, 0.25) * 0.46, 1 - eased(0.2, 0.6, footprint)); }
            if (pattern == Road) { s.colour *= 0.62; }
        }
    }
    if (f == Grass) { s.colour = lawn(s.colour, p, footprint); }
    if (f == Cement) { s.colour = mix(s.colour, cementColour(p.xy, footprint), min(0.12 / footprint, 1.0)); }
    if (f == Brick && footprint < 0.2) {
        let row = p.z / 0.36;
        let u = (p.x + p.y) / 0.94 + f32(whole(row) & 1) * 0.5;
        let blur = footprint / 0.36;
        let joint = max(groove(vec3f(u), 0.01, 0.01 + blur * 0.4).x, groove(vec3f(row), 0.026, 0.01 + blur).x);
        s.colour = mix(s.colour, vec3f(0.5, 0.46, 0.4), joint * 0.55 * (1 - footprint * 5));
    }
    if (!movingSurface) { r = raisedAt(select(pattern, Varnish, f == Varnish), point, n, room, footprint, reach, width, direction, real); }
    s.normal = r.normal;
    s.plain = r.plain;
    s.hollow = r.hollow;
    s.raised = r.raised;
    s.spread += r.spread;
    var texel = vec4f(0);
    if (real) {
        let b = basis(n);
        let floored = (f == Oak || tileSide(f) > 0) && isFloor(p, n, room);
        var corner = vec2f(0);
        if (floored) { corner = floorCorner(room); }
        let at = placed(f, p, b.across, b.up, n, direction, floored, corner);
        texel = scannedAt(scan, at, n, view, fine);
        var lean = scan.lean * vec2f(dot(texel.xy, at.across), dot(texel.xy, at.up));
        if (!movingSurface && scan.layer == 2) {
            let other = crossed(p, b.across, b.up, n);
            if (other.share > 0) {
                let more = scannedAt(scan, other.placing, n, view, fine);
                lean = mix(lean, scan.lean * vec2f(dot(more.xy, other.placing.across), dot(more.xy, other.placing.up)), other.share);
                texel = mix(texel, more, other.share);
            }
        }
        s.normal = normalize(r.normal + b.across * lean.x + b.up * lean.y);
        let turned = s.normal - r.plain;
        s.raised = footprint < 0.25 && dot(turned, turned) > 4e-5;
        s.colour *= 1 + select(vec3f(1), vec3f(0.85, 1, 1.25), scan.layer == 0) * (scan.tone * texel.z);
        texel.w *= scan.rough;
    } else if (f == Varnish) { s.colour *= lacqueredPores(point, width); }
    let dark = has(night);
    switch (f) {
        case Lamp: {
            var gain = 1.0;
            if (room != nowhere) { gain = roomRow(room).gain; }
            s.glow = skin.tone * vec3f(1, 0.82, 0.6) * (gain * select(4.2, 2.6, dark));
        }
        case Glass, TintedGlass: {
            if (f == Glass) { s.colour = vec3f(0.93, 0.96, 0.955); }
            s.body = GlassBody;
            s.shine = 0.04;
            s.rough = 0;
        }
        case Mirror: { s.body = MirrorBody; }
        case Window: {
            s.body = WindowBody;
            s.shine = 0.2;
            s.rough = 0;
            let fold = 0.5 + 0.5 * sin((p.x + p.y) * 19.477874);
            if (dark) { s.glow = vec3f(0.42, 0.2562, 0.1134) * (0.38 + 0.5 * unit((p.z - floor(p.z * 0.1) * 10) * 0.13) + 0.16 * fold); }
            else { s.colour = vec3f(0.13, 0.14, 0.145) + vec3f(0.17, 0.16, 0.145) * fold; }
        }
        case Frosted: {
            s.shine = 0.05;
            s.rough = 0.35;
            if (dark) { s.glow = vec3f(0.24, 0.168, 0.0912); }
        }
        case Steel, Satin: {
            s.body = MetalBody;
            s.rough = 0.27;
            s.colour *= r.hollow;
        }
        case Blade: {
            s.body = LeafBody;
            s.shine = 0.035;
            s.rough = 0.42;
        }
        case Fabric, Carpet, Knit, Linen: { s.body = ClothBody; }
        default: {
            let g = glossOf(f);
            s.shine = g.x * polish * min(r.hollow, 1.0);
            s.rough = select(g.y, clamp(g.y + (1 - r.hollow) * 0.3, 0.3, 0.39), f == Oak || f == Timber);
            if (real) {
                s.rough = banded(s.rough * (1 + texel.w), g.y);
                s.shine *= 1 - 0.6 * texel.w;
            }
        }
    }
    return s;
}

fn fresnel(base: f32, most: f32, cosine: f32) -> f32 {
    let f = 1 - unit(cosine);
    let g = f * f;
    return base + (most - base) * g * g * f;
}

fn specular(view: vec3f, light: vec3f, n: vec3f, rough: f32, base: f32) -> f32 {
    let h = unitOr(view + light, n);
    let a = rough * rough * rough * rough;
    let nh = unit(dot(n, h));
    let nl = unit(dot(n, light));
    let nv = unit(dot(n, view));
    let d = nh * nh * (a - 1) + 1;
    let visible = 0.5 / (nl * sqrt(nv * nv * (1 - a) + a) + nv * sqrt(nl * nl * (1 - a) + a) + 1e-6);
    return a / (3.1415927 * d * d + 1e-9) * visible * fresnel(base, 1, dot(view, h));
}
