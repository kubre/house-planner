const float contactReach = 1.5, leastContact = 0.2, halfTurn = 1.5707963;
const uint contactSteps = 4;

vec4 seenPlace(uint i, bool quick) {
    if (!quick) return v.places.at[i];
    float far = farOf(liveWord(2, i));
    return far < 0 ? vec4(0, 0, 0, far) : vec4(Places(v.places).at[i], far);
}

uint pixelOf(uvec2 cell) {
    uvec2 u = min(cell * v.coarse + v.shift, v.eye.size - 1);
    return u.y * v.eye.size.x + u.x;
}

float opening(float horizon, float lean) { return (cos(lean) + 2 * horizon * sin(lean) - cos(2 * horizon - lean)) * 0.25; }

float contactAt(uvec2 cell, bool quick) {
    uint i = pixelOf(cell);
    vec4 place = seenPlace(i, quick);
    if (place.w <= 0) return 1;
    Eye e = v.eye;
    bool wide = has(fan);
    float radius = min(contactReach * e.scale / (wide ? place.w : 1), 0.2 * e.size.y), fade = eased(1.5, 5, radius / v.coarse);
    if (fade == 0) return 1;
    vec3 p = place.xyz, n = unpackedNormal(v.normals.at[i]), view = wide ? normalize(e.place - p) : vec3(e.run * e.sine, e.run * e.cosine, e.rise);
    vec3 right = vec3(e.cosine, wide ? e.sine : -e.sine, 0), down = vec3(e.rise * e.sine, wide ? -e.rise * e.cosine : e.rise * e.cosine, -e.run);
    uint order = (cell.x & 3) * 4 + (cell.y & 3);
    float turn = fract(float((order * 7 + 3) & 15) / 16 + t.step * 0.618034), start = fract(float((order * 11 + 5) & 15) / 16 + t.step * 0.754878) + 0.03, sum = 0;
    vec2 center = vec2(i % e.size.x, i / e.size.x) + (has(detailed) ? 0.5 : 0.0);
    for (uint slice = 0; slice < t.count; ++slice) {
        float angle = (slice + turn) * 2 * halfTurn / t.count;
        vec2 way = vec2(cos(angle), sin(angle));
        vec3 along = right * way.x + down * way.y;
        along -= view * dot(along, view);
        vec3 axis = normalize(cross(along, view)), flattened = n - axis * dot(n, axis);
        float size = length(flattened);
        if (size < 1e-4) continue;
        float lean = acos(clamp(dot(flattened, view) / size, -1.0, 1.0)) * (dot(flattened, along) < 0 ? -1 : 1);
        for (int side = -1; side <= 1; side += 2) {
            float lowest = cos(lean + side * halfTurn), highest = lowest;
            for (uint k = 0; k < contactSteps; ++k) {
                float part = (k + start) / contactSteps;
                vec2 at = center + way * (side * max(part * part * radius, k + 1.0));
                if (any(lessThan(at, vec2(0))) || any(greaterThanEqual(at, vec2(e.size)))) break;
                uvec2 u = uvec2(at);
                vec4 other = seenPlace(u.y * e.size.x + u.x, quick);
                if (other.w <= 0) continue;
                vec3 away = other.xyz - p;
                float far = length(away);
                highest = max(highest, mix(lowest, dot(away, view) / max(far, 1e-4), unit((contactReach - far) / (0.7 * contactReach))));
            }
            float horizon = side * acos(clamp(highest, -1.0, 1.0));
            horizon = lean + clamp(horizon - lean, -halfTurn, halfTurn);
            sum += size * opening(horizon, lean);
        }
    }
    return mix(1, unit(sum / t.count), fade);
}

float contactNear(uvec2 cell, Words from, bool quick) {
    uint i = pixelOf(cell);
    vec4 place = seenPlace(i, quick);
    if (place.w <= 0) return 1;
    vec3 n = unpackedNormal(v.normals.at[i]);
    float reach = 1 / (3 * v.coarse / v.eye.scale * (has(fan) ? place.w : 1) + 0.004), sum = 0, total = 0;
    int end = has(detailed) ? 1 : 2;
    for (int y = -1; y <= end; ++y) {
        for (int x = -1; x <= end; ++x) {
            ivec2 u = ivec2(cell) + ivec2(x, y);
            if (any(lessThan(u, ivec2(0))) || any(greaterThanEqual(u, ivec2(v.film)))) continue;
            uint j = pixelOf(uvec2(u));
            vec4 other = seenPlace(j, quick);
            if (other.w <= 0) continue;
            float weight = max(1 - abs(dot(n, other.xyz - place.xyz)) * reach, 0.0) * max(dot(n, unpackedNormal(v.normals.at[j])) - 0.5, 0.0) + ((x | y) == 0 ? 0.01 : 0);
            if (has(detailed)) weight *= (x == 0 ? 2 : 1) * (y == 0 ? 2 : 1);
            sum += float(Veils(from).at[uint(u.y) * v.film.x + uint(u.x)]) * weight;
            total += weight;
        }
    }
    return max(sum / total, leastContact);
}

float sightedFar(uint i, bool quick) {
    float far = quick ? farOf(liveWord(2, i)) : v.places.at[i].w;
    return far > 0 ? far : 1e6;
}
float sightedFar(uint i) { return sightedFar(i, t.first != 0); }
