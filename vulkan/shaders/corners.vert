#version 460
#define RASTER
#include "types.glsl"
#include "math.glsl"

layout(location = 0) flat out uint mark;

const float nearPlane = 0.01, reach = 1200, growth = 1.0 / 64;

vec3 seen(vec3 corner) {
    vec3 q = corner - v.eye.place;
    float side = has(fan) ? v.eye.sine : -v.eye.sine, along = has(fan) ? q.x * v.eye.sine - q.y * v.eye.cosine : q.x * v.eye.sine + q.y * v.eye.cosine;
    float x = q.x * v.eye.cosine + q.y * side, y = along * v.eye.rise - q.z * v.eye.run, deep = along * v.eye.run + q.z * v.eye.rise;
    return vec3(x, y, has(fan) ? deep : 300 - deep);
}

vec2 toward(vec3 own, vec3 other) {
    vec2 way = has(fan) ? other.xy * own.z - own.xy * other.z : other.xy - own.xy;
    float size = dot(way, way);
    return size > 0 ? way / sqrt(size) : vec2(0);
}

vec3 grown(vec3 own, vec3 next, vec3 last) {
    vec2 a = toward(own, next), b = toward(own, last);
    float turn = abs(a.x * b.y - a.y * b.x);
    if (turn == 0) return own;
    vec2 shift = -(a + b) * (growth / (v.eye.scale * max(turn, 0.001)));
    vec3 facing = cross(next - own, last - own);
    if (!has(fan)) return facing.z == 0 ? own : own + vec3(shift, -dot(facing.xy, shift) / facing.z);
    float level = dot(facing, own), before = 1 / own.z, change = level == 0 ? before : dot(facing.xy, shift) / level;
    return abs(change) < 0.5 * before ? vec3(own.xy * before + shift, 1) / (before + change) : own;
}

void main() {
    bool part = gl_InstanceIndex != 0;
    uint index = gl_VertexIndex, triangle = index / 3, first = triangle * 3;
    mark = (triangle + 1) | (part ? movingMark : 0);
    if (filtered && ((part ? v.movingTags : v.tags).at[triangle].x & canopyFace) != 0) {
        gl_Position = vec4(0, 0, -1, 1);
        return;
    }
    Corners list = part ? v.movingCorners : v.corners;
    vec3 own = seen(list.at[index].xyz);
    if (!has(fan) || own.z > nearPlane) own = grown(own, seen(list.at[first + (index + 1) % 3].xyz), seen(list.at[first + (index + 2) % 3].xyz));
    vec2 size = vec2(v.eye.size), middle = v.eye.offset + 0.5 - v.jitter;
    float lift = part ? sharedPlane : 0;
    if (has(fan)) gl_Position = vec4(2 * (own.xy * v.eye.scale + middle * own.z) / size - own.z, nearPlane * (1 + lift / max(own.z, nearPlane)), own.z);
    else gl_Position = vec4(2 * (own.xy * v.eye.scale + middle) / size - 1, 1 - (own.z - lift) / reach, 1);
}
