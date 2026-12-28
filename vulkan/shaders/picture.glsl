struct Ray { vec3 from, along; };

Ray sight(vec2 at) {
    vec2 p = (at - v.eye.offset) / v.eye.scale;
    float sine = v.eye.sine, cosine = v.eye.cosine, rise = v.eye.rise, run = v.eye.run;
    if (has(fan)) {
        float along = run + p.y * rise;
        return Ray(v.eye.place, normalize(vec3(cosine * p.x + along * sine, sine * p.x - along * cosine, rise - p.y * run)));
    }
    float along = p.y * rise + 300 * run;
    return Ray(v.eye.place + vec3(p.x * cosine + along * sine, along * cosine - p.x * sine, 300 * rise - p.y * run), vec3(-run * sine, -run * cosine, -rise));
}

struct Pixel { vec4 sharp, cover, soft, gloss, shine, open, place; vec3 normal; uint lean; float beyond; };

uint pixelCount() { return v.eye.size.x * v.eye.size.y; }
uint liveWord(uint row, uint i) { return Words(v.planes).at[row * pixelCount() + i]; }
void setLiveWord(uint row, uint i, uint word) { Words(v.planes).at[row * pixelCount() + i] = word; }

uint joined(vec3 c) {
    c = min(c, 32000);
    float peak = max(most3(c), 2e-5);
    int power = (floatBitsToInt(peak) >> 23) - 126;
    uvec3 bits = min(uvec3(max(c, 0) * intBitsToFloat((136 - power) << 23) + 0.5), 511u);
    return bits.x | bits.y << 9 | bits.z << 18 | uint(power + 16) << 27;
}
vec3 parted(uint from) { return vec3(from & 511, (from >> 9) & 511, (from >> 18) & 511) * intBitsToFloat((int(from >> 27) + 102) << 23); }
float farOf(uint state) { return unpackHalf2x16(state).y; }

vec4 placeOf(uint i) {
    if (!live) return v.places.at[i];
    float far = farOf(liveWord(2, i));
    return far < 0 ? vec4(0, 0, 0, far) : vec4(Places(v.places).at[i], far);
}

uint edgeSamples() { return has(detailed) ? 5u : 3u; }

Pixel load(uint i) {
    Pixel x;
    x.normal = unpackedNormal(v.normals.at[i]);
    x.place = placeOf(i);
    x.beyond = 0;
    if (live) {
        uint state = liveWord(2, i), count = (state & 8) != 0 ? edgeSamples() : 1u;
        x.sharp = vec4(parted(liveWord(0, i)), count);
        x.cover = vec4(parted(liveWord(1, i)), state & 7);
        x.soft = vec4(0);
        x.gloss = vec4(0);
        x.shine = (state & 16) != 0 ? vec4(parted(liveWord(3, i)), 0) : vec4(0);
        x.open = vec4((state & 32) != 0 ? parted(liveWord(4, i)) : vec3(0), ((state >> 6) & 511) / 102.0);
        x.beyond = (state & 0x8000) != 0 ? uintBitsToFloat(liveWord(3, i)) : 0;
        x.lean = count > 1 ? v.leans.at[i] : 0;
        return x;
    }
    uint n = pixelCount();
    x.sharp = v.planes.at[i];
    x.cover = v.planes.at[n + i];
    x.soft = v.planes.at[2 * n + i];
    x.gloss = v.planes.at[3 * n + i];
    x.shine = v.planes.at[4 * n + i];
    x.open = v.planes.at[5 * n + i];
    x.lean = v.leans.at[i];
    return x;
}
