vec2 tiling(uint f) { return f == JadeTile ? vec2(0.245, 1.09) : f == NavyTile ? vec2(0.52, 0.52) : f == Brick ? vec2(0.94, 0.36) : vec2(0.65, 0.65); }

float tileSide(uint f) {
    switch (f) {
        case Stone: case Chip: return 1.9685039;
        case Marble: case Porcelain: case Granite: return 2.6246719;
        case Kota: return 1.8372703;
        case Terracotta: return 0.98425197;
        case Cement: return 0.656168;
        default: return 0;
    }
}

uint baseOf(uint f) {
    switch (f) {
        case Carpet: case Knit: case Linen: return Fabric;
        case Varnish: case Bark: case Wicker: return Timber;
        case Leather: return Plaster;
        case Soil: return Road;
        default: return f;
    }
}

bool isRaised(uint f, bool floored) {
    const uint low = 1u << Oak | 1u << Stone | 1u << Fabric | 1u << Timber | 1u << Grass | 1u << Brick | 1u << JadeTile | 1u << ClayTile | 1u << NavyTile | 1u << Ashlar | 1u << TileRoofAlongX | 1u << TileRoofAlongY
        | 1u << ZincRoofAlongX | 1u << ZincRoofAlongY | 1u << Slat | 1u << Steel | 1u << Plaster | 1u << Road | 1u << Granite;
    return f < 32 ? ((low >> f) & 1u) != 0 || (floored && tileSide(f) > 0) : f <= Herringbone || f == Siding || f == Shingles;
}

float shown(float cells, float footprint) { return 1 - eased(0.25, 0.8, cells * footprint); }

vec3 seam(vec3 t, float size, float width, float soft, float footprint) {
    float blur = soft + footprint;
    return groove(t / size, width / size, blur / size) * min((width + soft) / (width + blur) * 1.2, 1.0);
}

vec3 beads(vec3 u, vec3 s) {
    vec3 low = floor(s), a = fract(u + (low - floor(low * 0.5) * 2) * 0.5), b = s - low;
    return 16 * a * (1 - a) * b * (1 - b);
}

float herringboneEdge(float x, float y) {
    float u = (x + y) * 1.8130943, w = (y - x) * 1.8130943;
    int i = whole(u), j = whole(w), k = clamp((i - j) - 10 * int(floor(float(i - j) * 0.1)), 0, 9);
    bool lies = k < 5;
    float across = lies ? w - j : u - i, along = (lies ? u : w) - (lies ? i - k : j + k - 9);
    return min(min(across, 1 - across), min(along, 5 - along)) * 0.5515433;
}

vec4 grain(vec3 across, vec3 along, float footprint) {
    float fine = shown(118, footprint), broad = shown(44, footprint);
    vec3 pore = smoothed(0.62, 0.92, noise(across * 118, along * 2.6)) * fine, ridge = (noise(across * 44, along * 0.9) - 0.5) * broad;
    return vec4(ridge * 0.0022 + (noise(across * 9, along * 0.35) - 0.5) * 0.003 - pore * 0.002, ridge.x * 0.16 - pore.x * 0.22);
}

vec2 floorCorner(uint room) { return vec2(v.roomRows.at[room].x, v.roomRows.at[room].y) - vec2(v.roomRows.at[room].floorStart & 0xffff, v.roomRows.at[room].floorStart >> 16) / 512; }

vec4 relief(uint f, vec3 x, vec3 y, vec3 z, bool floored, vec2 corner, float footprint) {
    vec3 along = x + y;
    vec4 h = vec4(0);
    switch (f) {
        case Brick: {
            vec3 low = floor(z / 0.36), u = along + (low - floor(low * 0.5) * 2) * 0.47;
            vec3 joint = max(seam(u, 0.94, 0.008, 0.019, footprint), seam(z, 0.36, 0.008, 0.018, footprint)), rough = (layered(along * 20, z * 20, 2) - 0.375) * shown(40, footprint);
            return vec4(rough * 0.009 - joint * 0.022, rough.x * 0.3 - joint.x * 0.25);
        }
        case JadeTile: case ClayTile: case NavyTile: {
            vec2 size = tiling(f);
            vec3 joint = max(seam(along, size.x, 0.004, 0.022, footprint), seam(z, size.y, 0.004, 0.022, footprint));
            return vec4((noise(along * 3.4 + floor(along / size.x) * 5, z * 3.4 + floor(z / size.y) * 7) - 0.5) * 0.0014 - joint * 0.012, joint.x * -0.3);
        }
        case Ashlar: {
            vec3 u = along + floor(z * 0.91) * 1.1025641;
            vec3 joint = max(seam(u, 2.5641026, 0.01, 0.031, footprint), seam(z, 1.0989011, 0.009, 0.024, footprint)), rough = (layered(along * 9, z * 9, 3) - 0.44) * shown(27, footprint);
            return vec4(rough * 0.014 - joint * 0.02, rough.x * 0.3 - joint.x * 0.35);
        }
        case Oak: {
            h = grain(x, y, footprint);
            if (!floored) return h;
            vec3 board = floor((x - corner.x) / 0.75), turn = board - floor(board / 3) * 3;
            vec3 joint = max(seam(x - corner.x - 0.014, 0.75, 0.014, 0.012, footprint), seam(y - corner.y - 1.012 - turn * 2.6, 8.3, 0.012, 0.012, footprint));
            return h - vec4(joint * 0.005, joint.x * 0.25);
        }
        case Timber: return grain(along, z, footprint);
        case Slat: {
            vec3 strip = fract(along * 6.35), top = smoothed(0.2, 0.3, strip) * (1 - smoothed(0.95, 1.0, strip)) - 1;
            float near = shown(18, footprint);
            return vec4(top * (0.03 * near), top.x * 0.3 * near) + grain(along, z, footprint) * 0.6;
        }
        case TileRoofAlongX: case TileRoofAlongY: {
            vec3 row = z * 3.12, u = (f == TileRoofAlongX ? x : y) * 1.65, rough = (noise(along * 16, z * 16) - 0.5) * shown(16, footprint);
            u = u - floor(u) - 0.5;
            vec3 dome = sqrt(max(0.26 - u * u, 0.0));
            return vec4(dome * 0.12 + (1 - row + floor(row)) * 0.05 + rough * 0.008, dome.x * 0.5 - 0.22 + rough.x * 0.2);
        }
        case ZincRoofAlongX: case ZincRoofAlongY: {
            vec3 u = (f == ZincRoofAlongX ? x : y) * 0.735;
            return vec4((1 - smoothed(0.02, 0.06, abs(u - floor(u + 0.5)))) * 0.09, 0);
        }
        case Fabric: {
            vec3 u = x + z, s = y - z;
            float near = shown(100, footprint);
            vec3 slub = (noise(u * 23, s * 37) - 0.5) * shown(37, footprint);
            h = vec4((noise(u * 4, s * 4) - 0.5) * 0.004 + (noise(u * 11, s * 11) - 0.5) * 0.002 + slub * 0.0022, slub.x * 0.14);
            if (near <= 0) return h;
            vec3 yarn = (beads(u * 32, s * 64) - 0.44) * near;
            return h + vec4(yarn * 0.0042, yarn.x * 0.28);
        }
        case Plaster: {
            vec3 s = z + (x - y) * 0.45, fine = (layered(along * 21, s * 21, 2) - 0.375) * shown(42, footprint);
            return vec4((layered(along * 3.6, s * 3.6, 2) - 0.375) * 0.007 + fine * 0.0024, fine.x * 0.08);
        }
        case Grass: {
            vec3 tuft = (layered(x * 9, y * 9, 3) - 0.44) * shown(9, footprint), blade = (noise(x * 46, y * 46) - 0.5) * shown(46, footprint);
            return vec4(tuft * 0.06 + blade * 0.018, tuft.x * 0.7 + blade.x * 0.4);
        }
        case Road: {
            vec3 rough = (layered(x * 24, y * 24, 2) - 0.375) * shown(48, footprint);
            return vec4(rough * 0.014, rough.x * 0.3);
        }
        case Siding: {
            vec3 row = z * 2, board = floor(row), lap = seam(z + 0.024, 0.5, 0.012, 0.02, footprint), joint = seam(along + board * 4.7, 12, 0.004, 0.006, footprint);
            vec3 fine = (noise(along * 2.2, z * 64) - 0.5) * shown(64, footprint);
            return vec4((board - row) * (0.045 * shown(4, footprint)) - lap * 0.016 - joint * 0.006 + fine * 0.0014, fine.x * 0.06 - lap.x * 0.45 - joint.x * 0.25);
        }
        case Shingles: {
            vec3 row = z * 2.4, course = floor(row), u = x + (course - floor(course * 0.5) * 2) * 0.5 + noise(course, vec3(3)) * 0.16;
            vec3 lap = seam(z + 0.022, 0.41666667, 0.012, 0.02, footprint), slot = seam(u, 1, 0.01, 0.012, footprint), grit = (layered(x * 60, z * 60, 2) - 0.375) * shown(120, footprint);
            return vec4((course - row) * (0.02 * shown(4.8, footprint)) - lap * 0.01 - slot * 0.014 + grit * 0.004, grit.x * 0.3 - lap.x * 0.45 - slot.x * 0.4);
        }
        case Steel: return vec4((noise(along * 1.4, z * 150) - 0.5) * (0.0011 * shown(150, footprint)), 0);
        case Stone: {
            vec3 fine = (noise(along * 38, (y + z) * 38) - 0.5) * shown(38, footprint);
            h = vec4((layered(along * 4, (y + z) * 4, 2) - 0.375) * 0.004 + fine * 0.0022, fine.x * 0.08);
            break;
        }
        case Granite: h.xyz = (noise(along * 70, (y + z) * 70) - 0.5) * (0.0009 * shown(70, footprint)); break;
        case Kota: {
            vec3 cleft = (layered(x * 5, (y + z) * 5, 3) - 0.44) * shown(20, footprint);
            h = vec4(cleft * 0.008, cleft.x * 0.2);
            break;
        }
        case Terracotta: {
            vec3 fine = (layered(along * 34, (y + z) * 34, 2) - 0.375) * shown(68, footprint);
            h = vec4((noise(along * 6, (y + z) * 6) - 0.5) * 0.007 + fine * 0.0034, fine.x * 0.16);
            break;
        }
        case Cement: h.xyz = (noise(x * 34, y * 34) - 0.5) * (0.0016 * shown(34, footprint)); break;
        case Concrete: {
            vec3 pit = smoothed(0.86, 0.96, noise(x * 31 + z * 31, y * 31 + 5)) * shown(40, footprint), fine = (noise(along * 40, (y + z) * 40) - 0.5) * shown(40, footprint);
            return vec4((layered(along * 3, (y + z) * 3, 3) - 0.44) * 0.007 + fine * 0.0016 - pit * 0.004, fine.x * 0.06 - pit.x * 0.16);
        }
        case Herringbone: {
            vec3 joint;
            for (int i = 0; i < 3; ++i) joint[i] = 1 - eased(0.008, 0.02 + footprint, herringboneEdge(x[i], y[i]));
            joint *= shown(24, footprint);
            return vec4(joint * -0.005, joint.x * -0.2);
        }
    }
    float side = tileSide(f);
    if (!floored || side == 0) return h;
    bool fired = f == Terracotta;
    float strip = f == Cement ? 0.002 : side > 2.6 ? 0.0065 : 0.014, soft = fired ? 0.035 : 0.012;
    vec2 from = f == Cement ? vec2(0) : corner + strip;
    vec3 joint = max(seam(x - from.x, side, strip, soft, footprint), seam(y - from.y, side, strip, soft, footprint));
    return h - vec4(joint * (fired ? 0.012 : 0.005), joint.x * (fired ? 0.3 : 0.16));
}

vec3 laid(vec3 p, vec3 n) {
    float lean = length(n.xy);
    return lean < 0.05 ? vec3(p.x, 0, p.y) : vec3((p.y * n.x - p.x * n.y) / lean, 0, p.z / lean);
}

vec3 folded(vec3 p, vec3 n) { return vec3(mix(p.xy, -p.xy, greaterThan(n.xy * n.z, vec2(0.01))), p.z); }

vec3 grainCoordinates(vec3 p, uint direction) {
    uint axis = direction >= 128u ? direction & 63u : (direction & 31u) << 1;
    float depth = direction >= 128u ? p.z : 0;
    if (axis == 0u) return vec3(p.y, depth, p.x);
    if (axis == 32u) return vec3(p.x, depth, p.y);
    float angle = float(axis) * 0.0490873852;
    float s = sin(angle), c = cos(angle);
    return vec3(p.y * c - p.x * s, depth, p.x * c + p.y * s);
}

struct Raised { vec3 normal, plain; float hollow; bool raised; };

Raised raisedAt(uint f, vec3 p, vec3 n, uint room, float footprint, uint direction) {
    Raised r = Raised(n, n, 1, false);
    bool floored = room != nowhere && n.z > 0.9 && p.z < v.roomRows.at[room].base + 0.1;
    if (footprint > 0.25 || !isRaised(f, floored)) return r;
    Basis b = basis(n);
    vec2 corner = floored ? floorCorner(room) : vec2(0);
    float size = max(footprint, 0.0025);
    vec3 a = b.across * size, c = b.up * size;
    if (direction != 0u) a = grainCoordinates(a, direction), c = grainCoordinates(c, direction);
    else if (f == Shingles) a = laid(a, n), c = laid(c, n);
    vec4 height = relief(f, p.x + vec3(0, a.x, c.x), p.y + vec3(0, a.y, c.y), p.z + vec3(0, a.z, c.z), floored, corner, footprint);
    vec2 slope = clamp((height.yz - height.x) / size, -0.8, 0.8);
    r.normal = normalize(n - b.across * slope.x - b.up * slope.y);
    r.hollow = clamp(1 + height.w, 0.45, 1.2);
    r.raised = true;
    return r;
}

bool hasVariation(uint f) {
    const uint low = 1u << Oak | 1u << Stone | 1u << Chip | 1u << Fabric | 1u << Timber | 1u << Grass | 1u << Marble | 1u << Brick | 1u << JadeTile | 1u << ClayTile | 1u << NavyTile | 1u << Ashlar | 1u << TileRoofAlongX
        | 1u << TileRoofAlongY | 1u << ZincRoofAlongX | 1u << ZincRoofAlongY | 1u << Slat | 1u << Plaster | 1u << Road | 1u << Porcelain | 1u << Granite;
    return f < 32 ? ((low >> f) & 1u) != 0 : (f <= Herringbone && f != Cement) || f == Siding || f == Shingles;
}

float cloud(vec2 p, vec4 scales, vec4 shares) { return dot(noise(p.x * scales, p.y * scales) - 0.5, shares); }

float tileTone(vec2 p, vec2 corner, float size, int spread) {
    vec2 at = (p - corner) / size;
    return int(hash(whole(at.x), whole(at.y)) & uint(spread * 2 - 1)) - spread;
}

float herringboneTone(float x, float y) {
    float u = (x + y) * 1.8130943, w = (y - x) * 1.8130943;
    int i = whole(u), j = whole(w), k = (i - j) - 10 * int(floor(float(i - j) * 0.1));
    k = clamp(k, 0, 9);
    bool lies = k < 5;
    int start = lies ? i - k : j + k - 9;
    float across = lies ? w - j : u - i, along = (lies ? u : w) - start;
    float edge = min(min(across, 1 - across), min(along, 5 - along));
    if (edge < 0.014) return -42;
    uint seed = hash(start, lies ? j * 2 : i * 2 + 1);
    float shift = float((seed >> 8) & 255);
    vec2 grain = noise(across * vec2(3, 24) + shift, along * vec2(0.34, 0.43)) - 0.5;
    return (int(seed & 15) - 7) * 1.7 + grain.x * 12 + grain.y * 15 - unit(1 - edge * 22) * 9;
}

vec3 cementColour(vec2 p, float footprint) {
    vec2 at = abs(fract(p * 1.524) - 0.5);
    float soft = 1 / (0.012 + footprint * 1.524), corner = length(0.5 - at), high = max(at.x, at.y), low = min(at.x, at.y);
    float star = min(high, (high + low) * 0.70710678) - 0.19, ring = abs(corner - 0.26) - 0.045, petal = 0.5 - high + low - 0.09;
    float ink = unit(0.5 - min(min(star, ring), petal) * soft), accent = unit(0.5 - min(length(at) - 0.085, corner - 0.1) * soft);
    return mix(mix(vec3(0.71, 0.66, 0.56), vec3(0.05, 0.112, 0.14), ink), vec3(0.38, 0.118, 0.065), accent);
}

float variation(uint f, vec3 p, bool roomed, vec2 corner) {
    float x = p.x, y = p.y, z = p.z;
    switch (f) {
        case Plaster: return float(int(hash(whole((x + y) * 71), whole((z + (x - y) * 0.45) * 74)) & 7) - 4);
        case Grass: case Road: {
            vec2 n = noise(x * vec2(0.19, 1.28), y * vec2(0.19, 1.28)) - 0.5;
            float speckle = int(hash(whole(x * 63), whole(y * 64)) & 31) - 16;
            return f == Grass ? n.x * 21 + n.y * 10 + speckle / 3 : n.x * 9 + n.y * 4 + speckle * 0.25;
        }
        case Fabric: return (int(hash(int((x + z) * 62), int((y - z) * 62)) & 31) - 16) * 0.25;
        case Oak: case Timber: {
            float along = f == Oak ? y : z, across = f == Oak ? x : x + y, offset = 0;
            if (f == Oak && roomed) {
                int board = whole((across - corner.x) / 0.75);
                float shift = (board - board / 3 * 3) * 2.6;
                uint seed = hash(board, whole((along - corner.y - 1 - shift) / 8.3));
                offset = int(seed & 15) - 7;
                across += float((seed >> 11) & 255) * 0.063;
            }
            vec2 wide = noise(across * vec2(1.3, 7.8), along * vec2(0.53, 0.86));
            float grain = across + 0.065 * wide.x + 0.012 * wide.y;
            vec2 fine = noise(grain * vec2(24, 91), along * vec2(0.73, 1.3));
            return offset + (wide.x - 0.5) * 9 + (fine.x - 0.5) * 13 + (fine.y - 0.5) * 13;
        }
        case Marble: {
            float length = x + y * 0.61 + z * 0.82, cross = y + z * 1.13 - x * 0.54;
            float vein = length * 0.44 + abs(fract(cross * 0.54) - 0.5) * 0.29 + abs(fract(cross * 0.99) - 0.5) * 0.095;
            float away = abs(fract(vein) - 0.5), grain = int(hash(int(length * 67), int(cross * 41)) & 7) - 4;
            return grain - unit(1 - away * 55) * 18 - unit(1 - away * 11) * 10;
        }
        case Brick: case JadeTile: case ClayTile: case NavyTile: {
            vec2 size = tiling(f);
            float u = x + y, row = floor(z / size.y);
            if (f == Brick && (int(row) & 1) != 0) u += size.x * 0.5;
            float column = floor(u / size.x), a = u - column * size.x, b = z - row * size.y;
            float edge = min(min(a, size.x - a), min(b, size.y - b));
            if (edge < 0.006) return f == Brick ? 26 : 64;
            return (int(hash(int(column), int(row)) & 15) - 7) + unit(1 - edge * 51) * 18;
        }
        case Slat: {
            float strip = (x + y) * 6.35, across = fract(strip);
            if (across < 0.195) return -78;
            if (across < 0.255) return -28;
            if (across > 0.938) return 18;
            return int(hash(int(strip * 14), int(z * 4)) & 7) - 4 + int(hash(whole(strip), 0) & 31) - 16;
        }
        case Ashlar: {
            float row = floor(z * 0.91), u = (x + y) * 0.39 + row * 0.43;
            if (abs(fract(u) - 0.5) > 0.493 || abs(z * 0.91 - row - 0.5) > 0.484) return -22;
            return int(hash(int(u * 98), int(z * 52)) & 15) - 8 + int(hash(int(row), whole(u)) & 31) - 16;
        }
        case TileRoofAlongX: case TileRoofAlongY: {
            float row = z * 3.12, u = (f == TileRoofAlongX ? x : y) * 1.65, s = fract(row);
            float edge = s < 0.087 ? -28 : s > 0.88 ? 7 : 0;
            return (int(hash(whole(u), whole(row)) & 15) - 15) + abs(fract(u) - 0.5) * 32 + edge;
        }
        case ZincRoofAlongX: case ZincRoofAlongY: {
            float u = (f == ZincRoofAlongX ? x : y) * 0.735, seam = fract(u);
            return seam < 0.035 ? 36 : seam < 0.085 ? -21 : int(hash(whole(u), 0) & 7) - 3;
        }
        case Siding: {
            int board = whole(z * 2);
            return int(hash(board, whole((x + y + board * 4.7) / 12)) & 7) - 4 + cloud(vec2(x + y, z), vec4(0.31, 1.7, 0, 0), vec4(6, 3, 0, 0));
        }
        case Shingles: {
            int course = whole(z * 2.4);
            float u = x + (course & 1) * 0.5 + noise(vec2(course), vec2(3)).x * 0.16;
            return (int(hash(whole(u), course) & 31) - 16) * 0.8 + (int(hash(whole(x * 90), whole(z * 90)) & 15) - 8) + cloud(vec2(x, z), vec4(0.17, 0.83, 0, 0), vec4(8, 5, 0, 0));
        }
        case Porcelain: return cloud(p.xy, vec4(0.7, 2.6, 0, 0), vec4(9, 5, 0, 0));
        case Concrete: return cloud(p.xy, vec4(0.45, 1.9, 8, 0), vec4(17, 13, 6, 0));
        case Kota: return tileTone(p.xy, corner, 1.8372703, 8) + cloud(p.xy, vec4(0.8, 3.1, 11, 0), vec4(18, 11, 5, 0));
        case Terracotta: return tileTone(p.xy, corner, 0.98425197, 16) + cloud(p.xy, vec4(4.6, 17, 0, 0), vec4(18, 9, 0, 0));
        case Granite: {
            uint speck = hash(whole((x + z) * 110), whole((y + z) * 110)) & 7;
            return (speck == 0 ? 44 : speck < 3 ? -24 : speck == 3 ? 18 : 0) + cloud(p.xy + z, vec4(2.4, 15, 0, 0), vec4(10, 26, 0, 0));
        }
        case Herringbone: return herringboneTone(x, y);
        case Stone: case Chip: {
            int a = int((x + z) * 71), b = int((y + z) * 71);
            uint speck = hash(a / 4, b / 4);
            if (f == Chip && (speck & 15) < 2 && (a & 3) != 0 && (b & 3) != 0) return (speck & 16) != 0 ? -66 : 33;
            return int(hash(a, b) & 7) - 4;
        }
        default: return 0;
    }
}

struct Surface { vec3 normal, plain, colour, glow; float rough, shine, hollow; uint body; bool raised; };

vec2 glossOf(uint f) {
    switch (f) {
        case Enamel: return vec2(0.055, 0.04);
        case Polished: return vec2(0.05, 0.07);
        case Glazed: return vec2(0.055, 0.05);
        case Oak: return vec2(0.04, 0.36);
        case Timber: case Slat: return vec2(0.04, 0.42);
        case Marble: return vec2(0.05, 0.08);
        case Chip: return vec2(0.045, 0.24);
        case Stone: return vec2(0.04, 0.34);
        case Porcelain: return vec2(0.045, 0.22);
        case Granite: return vec2(0.05, 0.07);
        case Kota: return vec2(0.045, 0.2);
        case Terracotta: return vec2(0.04, 0.4);
        case Cement: return vec2(0.042, 0.3);
        case Concrete: return vec2(0.04, 0.28);
        case Herringbone: return vec2(0.04, 0.33);
        case JadeTile: case ClayTile: case NavyTile: return vec2(0.055, 0.09);
        case ZincRoofAlongX: case ZincRoofAlongY: return vec2(0.16, 0.42);
        case Plain: case Siding: return vec2(0.035, 0.46);
        case Leather: return vec2(0.042, 0.42);
        case CarPaint: case Ceramic: return vec2(0.055, 0.05);
        case Rubber: case Paper: return vec2(0.035, 0.6);
        case Plastic: return vec2(0.045, 0.25);
        case Varnish: return vec2(0.05, 0.1);
        case Wicker: return vec2(0.035, 0.5);
        default: return vec2(0, 1);
    }
}

vec3 curved(Rounding r, vec3 p, vec3 straight) {
    vec3 curvature = vec3(r.third, uintBitsToFloat(r.thirdWord));
    if (curvature.z == 0 && abs(straight.z) > 0.99) return straight;
    vec2 lean = vec2(uintBitsToFloat(r.firstWord), uintBitsToFloat(r.secondWord));
    vec3 away = p - r.first - vec3(lean * (p.z - r.first.z), 0);
    vec3 n = (away - clamp(away, -r.second, r.second)) * curvature;
    vec3 turned = n - vec3(0, 0, dot(lean, n.xy));
    float size = dot(turned, turned);
    return size < 1e-9 ? straight : turned * ((dot(turned, straight) < 0 ? -1 : 1) / sqrt(size));
}

struct Rounded { vec3 place, normal; };

Rounded bent(Rounding r, vec3 p, vec3 straight) {
    float s = unit(dot(p, r.first) + r.third.x), t = unit(dot(p, r.second) + r.third.y);
    vec3 normal = cross(r.first, r.second);
    float size = 1 / max(dot(normal, normal), 1e-24), both = r.thirdWord == noNormal ? 0 : s * t;
    vec3 across = cross(r.second, normal) * size, up = cross(normal, r.first) * size;
    vec3 a = unpackedNormal(r.firstWord), b = unpackedNormal(r.secondWord), c = unpackedNormal(r.thirdWord), d = unpackedNormal(r.lastWord);
    vec3 low = across * s + up * t, high = low - up;
    vec4 shares = vec4(1 - s - t + both, s - both, both, t - both);
    vec4 rises = shares * abs(vec4(dot(low, a), dot(low - across, b), dot(high - across, c), dot(high, d)));
    vec3 sum = a * shares.x + b * shares.y + c * shares.z + d * shares.w, lift = a * rises.x + b * rises.y + c * rises.z + d * rises.w;
    float side = dot(sum, straight) < 0 ? -1 : 1;
    return Rounded(p + lift * side, unitOr(sum * side, straight));
}

vec3 lawn(vec3 c, vec3 p, float fine) {
    vec3 n = noise(vec3(p.x * 0.23, p.x * 0.9, p.x * 3.7 + p.y), vec3(p.y * 0.23 + 7, p.y * 0.9 + 3, p.y * 3.7 - p.x));
    return mix(mix(c, c * vec3(1.32, 1.12, 0.78), n.x * 0.6 + n.y * 0.4), c * vec3(0.7, 0.86, 0.72), mix(0.25, n.z * 0.5, fine));
}

Surface leafSurface(Skin skin, vec3 p, vec3 n) {
    Foliage leaf = v.leaves.at[skin.link >> 12];
    vec3 away = p - leaf.center;
    float x = dot(away, leaf.across) / dot(leaf.across, leaf.across), y = dot(away, leaf.up) / dot(leaf.up, leaf.up);
    vec2 at = (vec2(x, y) * 0.5 + 0.5) * 192;
    float tone = 0;
    if (all(greaterThanEqual(at, vec2(0))) && all(lessThan(at, vec2(192)))) {
        uint i = (leaf.pattern * 192 + uint(at.y)) * 192 + uint(at.x);
        tone = float((v.patterns.at[i >> 2] >> (8 * (i & 3))) & 255) / 200;
    }
    vec3 lean = n * 0.55 + unitOr(leaf.across, vec3(1, 0, 0)) * (x * 0.75 + (tone - 0.6) * 0.7) + unitOr(leaf.up, vec3(0, 0, 1)) * (y * 0.65) + vec3(0, 0, 0.4);
    vec3 shade = linear(skin.paint) * (0.34 + 0.66 * tone * tone);
    n = unitOr(lean, n);
    return Surface(n, n, leaf.blossom != 0 ? shade * 0.8 : greyed(shade, 0.16) * vec3(0.68, 0.82, 0.52), vec3(0), 1, 0, 1, LeafBody, false);
}

Surface surfaceOf(Skin skin, vec3 p, vec3 n, float footprint) {
    uint finish = skin.paint >> 24, direction = finish >= 64u ? finish : 0u;
    uint f = finish;
    if (direction != 0u) f = (direction >= 128u ? direction >= 192u : direction >= 96u) ? Varnish : Timber;
    uint pattern = baseOf(f), room = skin.link & 0xfff;
    vec3 point = direction != 0u ? grainCoordinates(p, direction) : f == Shingles ? laid(p, n) : f == Granite ? folded(p, n) : p;
    if (f == Leaf) return leafSurface(skin, p, n);
    Surface s = Surface(n, n, skin.tone, vec3(0), 1, 0, 1, MatteBody, false);
    if (hasVariation(pattern) && (footprint < 0.6 || f == Oak)) {
        vec2 corner = room == nowhere ? vec2(0) : floorCorner(room);
        float grain = has(detailed) && (pattern == Plaster || pattern == Fabric) ? 0.008 : 0.05;
        int change = int(variation(pattern, point, room != nowhere, corner) * min(grain / footprint, 1.0));
        if (change != 0 || f == Grass) {
            s.colour = greyed(decoded(clamp(channels(skin.paint) + change, 0, 255)) * 0.86, 0.1);
            if (f == Grass) s.colour = mix(skin.tone, lawn(greyed(s.colour, 0.25) * 0.46, p, shown(3.7, footprint)), 1 - eased(0.2, 0.6, footprint));
            if (pattern == Road) s.colour *= 0.62;
        }
    }
    if (f == Cement) s.colour = mix(s.colour, cementColour(p.xy, footprint), min(0.12 / footprint, 1.0));
    if (f == Brick && footprint < 0.2) {
        float row = p.z / 0.36, u = (p.x + p.y) / 0.94 + (whole(row) & 1) * 0.5, blur = footprint / 0.36;
        float joint = max(groove(u, 0.01, 0.01 + blur * 0.4), groove(row, 0.026, 0.01 + blur));
        s.colour = mix(s.colour, vec3(0.5, 0.46, 0.4), joint * 0.55 * (1 - footprint * 5));
    }
    Raised r = raisedAt(f == Varnish ? Varnish : pattern, point, n, room, footprint, direction);
    s.normal = r.normal;
    s.plain = r.plain;
    s.hollow = r.hollow;
    s.raised = r.raised;
    bool dark = has(night);
    switch (f) {
        case Lamp: s.glow = skin.tone * vec3(1, 0.82, 0.6) * ((room == nowhere ? 1 : v.roomRows.at[room].gain) * (dark ? 2.6 : 4.2)); break;
        case Glass: s.colour = vec3(0.93, 0.96, 0.955);
        case TintedGlass: s.body = GlassBody; s.shine = 0.04; s.rough = 0; break;
        case Mirror: s.body = MirrorBody; break;
        case Window: {
            s.body = WindowBody;
            s.shine = 0.2;
            s.rough = 0;
            float fold = 0.5 + 0.5 * sin((p.x + p.y) * 19.477874);
            if (dark) s.glow = vec3(0.42, 0.2562, 0.1134) * (0.38 + 0.5 * unit((p.z - floor(p.z * 0.1) * 10) * 0.13) + 0.16 * fold);
            else s.colour = vec3(0.13, 0.14, 0.145) + vec3(0.17, 0.16, 0.145) * fold;
            break;
        }
        case Frosted: s.shine = 0.05; s.rough = 0.35; if (dark) s.glow = vec3(0.24, 0.168, 0.0912); break;
        case Steel: case Satin: s.body = MetalBody; s.rough = 0.27; break;
        default: { vec2 g = glossOf(f); s.shine = g.x; s.rough = g.y; }
    }
    return s;
}

float fresnel(float base, float most, float cosine) { float f = 1 - unit(cosine), g = f * f; return base + (most - base) * g * g * f; }

float specular(vec3 view, vec3 light, vec3 n, float rough, float base) {
    vec3 h = unitOr(view + light, n);
    float a = rough * rough * rough * rough, nh = unit(dot(n, h)), nl = unit(dot(n, light)), nv = unit(dot(n, view));
    float d = nh * nh * (a - 1) + 1;
    float visible = 0.5 / (nl * sqrt(nv * nv * (1 - a) + a) + nv * sqrt(nl * nl * (1 - a) + a) + 1e-6);
    return a / (3.1415927 * d * d + 1e-9) * visible * fresnel(base, 1, dot(view, h));
}
