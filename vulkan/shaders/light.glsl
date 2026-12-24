bool holds(Room r, vec3 p) { return p.x > r.x && p.y > r.y && p.x < r.x + r.width && p.y < r.y + r.depth && p.z > r.base - 0.6 && p.z < r.base + r.height - 0.4; }

uint roomAt(vec3 p, uint guess) {
    if (guess != nowhere && holds(v.roomRows.at[guess], p)) return guess;
    for (uint i = 0; i < v.rooms; ++i) if (holds(v.roomRows.at[i], p)) return i;
    return nowhere;
}

vec4 leaning(vec3 p, uint room) {
    uint r = roomAt(p, room);
    Grid g = v.gridRows.at[r == nowhere ? 0 : r + 1];
    vec3 last = vec3(uvec3(g.wide, g.deep, g.high) - 1u), at = clamp((p - g.start) / g.step, vec3(0), last), cell = max(min(floor(at), last - 1), 0), part = at - cell;
    uint base = g.first + (uint(cell.z) * g.deep + uint(cell.y)) * g.wide + uint(cell.x);
    vec4 sum = vec4(0);
    for (uint i = 0; i < 8; ++i) {
        uint k = base + ((i >> 2) * g.deep + ((i >> 1) & 1)) * g.wide + (i & 1);
        vec3 share = mix(1 - part, part, bvec3(i & 1, i & 2, i & 4));
        sum += vec4(v.probes.at[k].lean) * (share.x * share.y * share.z * float(v.probes.at[k].weight));
    }
    return sum;
}

vec3 stored(vec3 surface, vec3 n, uint room) {
    uint r = roomAt(surface + n * 0.3, room);
    Grid g = v.gridRows.at[r == nowhere ? 0 : r + 1];
    vec3 last = vec3(uvec3(g.wide, g.deep, g.high) - 1u);
    vec3 at = clamp((surface + n * (0.34 * min(g.step.x, 1.5)) - g.start) / g.step, vec3(0), last);
    vec3 cell = max(min(floor(at), last - 1), 0), part = at - cell, rest = 1 - part, away = surface - g.start - cell * g.step, square = n * n, sum = vec3(0);
    uvec3 side = uvec3(n.x > 0 ? 0 : 1, n.y > 0 ? 2 : 3, n.z > 0 ? 4 : 5), toward = uvec3(away.x < 0 ? 1 : 0, away.y < 0 ? 3 : 2, away.z < 0 ? 5 : 4);
    uint base = g.first + (uint(cell.z) * g.deep + uint(cell.y)) * g.wide + uint(cell.x);
    float total = 0;
    for (uint i = 0; i < 8; ++i) {
        bvec3 far = bvec3(i & 1, i & 2, i & 4);
        uint k = base + ((i >> 2) * g.deep + ((i >> 1) & 1)) * g.wide + (i & 1);
        vec3 d = away - mix(vec3(0), g.step, far), share = mix(rest, part, far);
        vec3 reach = vec3(float(v.probes.at[k].reach[far.x ? 1 : toward.x]), float(v.probes.at[k].reach[far.y ? 3 : toward.y]), float(v.probes.at[k].reach[far.z ? 5 : toward.z]));
        vec3 seen = clamp(1 - (abs(d) - reach - 0.15) * 3, 0.002, 1.0);
        float weight = share.x * share.y * share.z * float(v.probes.at[k].weight) * clamp(dot(d, n) * -4, 0.002, 1.0) * seen.x * seen.y * seen.z;
        sum += (vec3(v.probes.at[k].light[side.x]) * square.x + vec3(v.probes.at[k].light[side.y]) * square.y + vec3(v.probes.at[k].light[side.z]) * square.z) * weight;
        total += weight;
    }
    return total > 0 ? sum / total : vec3(0);
}
