const float contactReach = 1.5, leastContact = 0.14, halfTurn = 1.5707963;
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

float nearAcos(float value) {
    float a = abs(value);
    float part = (1.5707963 - 0.156583 * a) * sqrt(max(1.0 - a, 0.0));
    return value < 0 ? 3.1415927 - part : part;
}

float openingFast(float rise, float side, float cosLean, float sinLean) {
    float across = 2 * rise * sqrt(max(1.0 - rise * rise, 0.0)) * side;
    return (cosLean * (2 - 2 * rise * rise) + sinLean * (2 * side * nearAcos(rise) - across)) * 0.25;
}

float contactAt(uint i, uvec2 cell, bool quick, uint slices) {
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
    vec2 bounds = vec2(e.size);
    float invReach = 1.0 / (0.7 * contactReach);
    float angleStep = 2 * halfTurn / slices;
    for (uint slice = 0; slice < slices; ++slice) {
        float angle = (slice + turn) * angleStep;
        vec2 way = vec2(cos(angle), sin(angle));
        vec3 along = right * way.x + down * way.y;
        along -= view * dot(along, view);
        vec3 axis = normalize(cross(along, view)), flattened = n - axis * dot(n, axis);
        float size = length(flattened);
        if (size < 1e-4) continue;
        float cosLean = clamp(dot(flattened, view) / size, -1.0, 1.0);
        float sinLean = sqrt(max(1.0 - cosLean * cosLean, 0.0)) * (dot(flattened, along) < 0 ? -1 : 1);
        for (int side = -1; side <= 1; side += 2) {
            float lowest = -side * sinLean, highest = lowest;
            for (uint k = 0; k < contactSteps; ++k) {
                float part = (k + start) * 0.25;
                vec2 at = center + way * (side * max(part * part * radius, k + 1.0));
                if (any(lessThan(at, vec2(0))) || any(greaterThanEqual(at, bounds))) break;
                uvec2 u = uvec2(at);
                vec4 other = seenPlace(u.y * e.size.x + u.x, quick);
                if (other.w <= 0) continue;
                vec3 away = other.xyz - p;
                float far = length(away);
                highest = max(highest, mix(lowest, dot(away, view) / max(far, 1e-4), unit((contactReach - far) * invReach)));
            }
            sum += size * openingFast(clamp(highest, -1.0, 1.0), float(side), cosLean, sinLean);
        }
    }
    return mix(1, unit(sum / slices), fade);
}

float contactAt(uvec2 cell, bool quick) { return contactAt(pixelOf(cell), cell, quick, t.count); }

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

float grounded(float contact) { float hidden = 1 - contact; return contact * (1 - 0.7 * hidden * hidden); }

float sightedFar(uint i, bool quick) {
    float far = quick ? farOf(liveWord(2, i)) : v.places.at[i].w;
    return far > 0 ? far : 1e6;
}
float sightedFar(uint i) { return sightedFar(i, t.first != 0); }
