struct Display {
    size: vec2f,
    offset: vec2f,
    origin: vec4f,
    across: vec4f,
    down: vec4f,
    backdrop: vec4f
}

@group(0) @binding(0) var<uniform> display: Display;
@group(0) @binding(1) var<storage, read> picture: array<u32>;

@vertex fn corner(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
    let corners = array(vec2f(-1, -1), vec2f(3, -1), vec2f(-1, 3));
    return vec4f(corners[index], 0, 1);
}

fn pixel(p: vec2u) -> vec4f {
    return unpack4x8unorm(picture[p.y * u32(display.size.x) + p.x]).bgra;
}

@fragment fn show(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let at = position.xy - display.offset - 0.5;
    let projected = display.origin.xyz + at.x * display.across.xyz + at.y * display.down.xyz;
    let source = clamp(projected.xy / projected.z, vec2f(0), display.size - 1);
    let low = vec2u(source);
    let share = fract(source);
    var color = pixel(low);
    if (any(share != vec2f(0))) {
        let high = min(low + 1, vec2u(display.size) - 1);
        let upper = mix(color, pixel(vec2u(high.x, low.y)), share.x);
        let lower = mix(pixel(vec2u(low.x, high.y)), pixel(high), share.x);
        color = mix(upper, lower, share.y);
    }
    if (color.a == 1.0) { return color; }
    let shade = display.backdrop;
    let row = floor((position.y - shade.x) / shade.w) / ceil(shade.y / shade.w);
    let bright = floor(vec3f(235, 240, 236) + vec3f(14, 9, 9) * row);
    let dark = vec3f(floor(44 - 12 * row)) + vec3f(0, 1, 4);
    return vec4f(color.rgb + select(bright, dark, shade.z > 0) * ((1 - color.a) / 255), 1);
}
