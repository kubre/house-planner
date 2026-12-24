bool has(uint flag) { return (v.flags & flag) != 0; }
float unit(float x) { return clamp(x, 0.0, 1.0); }
float most3(vec3 c) { return max(c.x, max(c.y, c.z)); }
float luminance(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
vec3 unitOr(vec3 a, vec3 other) { float size = dot(a, a); return size > 1e-12 ? a / sqrt(size) : other; }
vec3 greyed(vec3 c, float part) { return mix(c, vec3(luminance(c)), part); }
vec3 nudge(vec3 p, vec3 n) { return p + n * (0.0009 + most3(abs(p)) * 4e-6); }
float eased(float low, float high, float value) { float x = unit((value - low) / (high - low)); return x * x * (3 - 2 * x); }
vec3 averaged(vec4 c) { return c.w > 0 ? c.xyz / c.w : vec3(0); }
float bearing(float y, float x) { return x == 0 && y == 0 ? 0.0 : atan(y, x); }

ivec3 channels(uint paint) { return ivec3((paint >> 16) & 255, (paint >> 8) & 255, paint & 255); }
vec3 decoded(ivec3 c) {
    vec3 x = vec3(c) / 255;
    return mix(pow((x + 0.055) / 1.055, vec3(2.4)), x / 12.92, lessThanEqual(x, vec3(0.04045)));
}
vec3 linear(uint paint) { return decoded(channels(paint)); }

vec2 folded(vec2 p) { return (1 - abs(p.yx)) * mix(vec2(-1), vec2(1), greaterThanEqual(p, vec2(0))); }
uint packedNormal(vec3 n) {
    if (n == vec3(0)) return noNormal;
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    return packSnorm2x16(n.z >= 0 ? n.xy : folded(n.xy));
}
vec3 unpackedNormal(uint from) {
    if (from == noNormal) return vec3(0);
    vec2 p = unpackSnorm2x16(from);
    vec3 n = vec3(p, 1 - abs(p.x) - abs(p.y));
    if (n.z < 0) n.xy = folded(n.xy);
    return normalize(n);
}

uint hash(uint a, uint b) {
    uint x = a * 1821285621u + b * 3124139593u;
    x = (x ^ (x >> 15)) * 2246822507u;
    return x ^ (x >> 13);
}
uint hash(int a, int b) { return hash(uint(a), uint(b)); }
int whole(float x) { return int(floor(x)); }

#define NOISE(T, I, U) \
T corner(U a, U b) { \
    U x = a * 1821285621u + b * 3124139593u; \
    x = (x ^ (x >> 15)) * 2246822507u; \
    return T((x ^ (x >> 13)) & 255u); \
} \
T noise(T x, T y) { \
    T left = floor(x), low = floor(y), p = x - left, q = y - low; \
    U a = U(I(left)), b = U(I(low)); \
    p = p * p * (3 - 2 * p); \
    q = q * q * (3 - 2 * q); \
    return mix(mix(corner(a, b), corner(a + 1u, b), p), mix(corner(a, b + 1u), corner(a + 1u, b + 1u), p), q) / 255; \
}
NOISE(float, int, uint)
NOISE(vec2, ivec2, uvec2)
NOISE(vec3, ivec3, uvec3)
NOISE(vec4, ivec4, uvec4)

#define LAYERED(T) \
T layered(T x, T y, uint octaves) { \
    T sum = T(0); \
    float weight = 0.5; \
    for (uint i = 0; i < octaves; ++i) { \
        sum += noise(x, y) * weight; \
        T turned = 0.8 * x - 0.6 * y; \
        y = (0.6 * x + 0.8 * y) * 2.03; \
        x = turned * 2.03; \
        weight *= 0.5; \
    } \
    return sum; \
} \
T smoothed(float low, float high, T x) { T s = clamp((x - low) / (high - low), T(0), T(1)); return s * s * (3 - 2 * s); } \
T groove(T x, float width, float soft) { return smoothed(0.5 - width - soft, 0.5 - width, abs(x - floor(x) - 0.5)); }
LAYERED(float)
LAYERED(vec3)

struct Basis { vec3 across, up; };

Basis basis(vec3 n) {
    float way = n.z < 0 ? -1 : 1, f = -1 / (way + n.z), g = n.x * n.y * f;
    return Basis(vec3(1 + way * n.x * n.x * f, way * g, -way * n.x), vec3(g, way + n.y * n.y * f, -n.y));
}
vec3 disc(Basis b, float radius, float turn) { return b.across * (radius * cos(circle * turn)) + b.up * (radius * sin(circle * turn)); }

vec3 hemisphere(vec3 n, vec2 u) { return disc(basis(n), sqrt(u.x), u.y) + n * sqrt(max(1 - u.x, 0.0)); }

vec3 glossyDirection(vec3 view, vec3 n, float rough, vec2 u) {
    float alpha = rough * rough;
    Basis b = basis(n);
    vec3 seen = normalize(vec3(alpha * dot(view, b.across), alpha * dot(view, b.up), dot(view, n)));
    float level = dot(seen.xy, seen.xy);
    vec3 side = level > 1e-9 ? vec3(-seen.y, seen.x, 0) / sqrt(level) : vec3(1, 0, 0);
    float radius = sqrt(u.x), x = radius * cos(circle * u.y), w = 0.5 * (1 + seen.z);
    float y = (1 - w) * sqrt(max(1 - x * x, 0.0)) + w * radius * sin(circle * u.y);
    vec3 h = side * x + cross(seen, side) * y + seen * sqrt(max(1 - x * x - y * y, 0.0));
    vec3 local = normalize(vec3(alpha * h.xy, max(h.z, 1e-5)));
    vec3 facing = b.across * local.x + b.up * local.y + n * local.z;
    return facing * (2 * dot(view, facing)) - view;
}

float rangeWeight(float value) {
    float part = 1 / (1 + 0.5 * value);
    return part * part;
}

uint mixed(uint x) {
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return x ^ (x >> 16);
}
uint scramble(uint from, uint seed) {
    uint x = bitfieldReverse(from);
    x ^= x * 0x3d20adeau;
    x += seed;
    x *= (seed >> 16) | 1u;
    x ^= x * 0x05526c56u;
    x ^= x * 0x53a22864u;
    return bitfieldReverse(x);
}
vec2 unitPair(uvec2 bits) { return vec2(bits >> 8) / 16777216; }
vec2 chance(uint index, uint dimension) {
    uint seed = mixed(0x51ed270bu + 0x9e3779b9u * (dimension + 1u)), i = scramble(index, seed), second = 0;
    uint first = bitfieldReverse(i);
    for (uint s = 0x80000000u; i != 0; i >>= 1, s ^= s >> 1) if ((i & 1u) != 0) second ^= s;
    return unitPair(uvec2(scramble(first, mixed(seed ^ 0xa511e9b3u)), scramble(second, mixed(seed ^ 0x63d83595u))));
}
