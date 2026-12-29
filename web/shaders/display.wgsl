struct Display {
    size: vec2f,
    offset: vec2f,
    origin: vec3f,
    moving: f32,
    across: vec3f,
    blend: f32,
    down: vec4f,
    backdrop: vec4f
}

@group(0) @binding(0) var<uniform> display: Display;
@group(0) @binding(1) var<storage, read> picture: array<u32>;
@group(0) @binding(2) var<storage, read> raster: array<u32>;

@vertex fn corner(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
    let corners = array(vec2f(-1, -1), vec2f(3, -1), vec2f(-1, 3));
    return vec4f(corners[index], 0, 1);
}

fn pixel(p: vec2u) -> vec4f {
    return unpack4x8unorm(picture[p.y * u32(display.size.x) + p.x]).bgra;
}

fn movingPixel(at: vec2i) -> vec4f {
    let p = clamp(at, vec2i(0), vec2i(display.size) - 1);
    return unpack4x8unorm(raster[p.y * i32(display.size.x) + p.x]).bgra;
}

fn brightness(c: vec4f) -> f32 {
    return dot(c.rgb, vec3f(0.25, 0.625, 0.125));
}

fn edgeEnd(at: vec2i, across: vec2i, along: vec2i, middle: f32, threshold: f32, first: f32) -> vec2f {
    let start = first * 0.5 - middle;
    if (abs(start) >= threshold) { return vec2f(1, start); }
    for (var step = 2; step <= 8; step *= 2) {
        let p = at + step * along;
        let delta = 0.5 * (brightness(movingPixel(p)) + brightness(movingPixel(p + across))) - middle;
        if (abs(delta) >= threshold) { return vec2f(f32(step), delta); }
    }
    return vec2f(12, 0);
}

fn antialiased(at: vec2i) -> vec4f {
    let center = movingPixel(at);
    let y = brightness(center);
    let left = brightness(movingPixel(at - vec2i(1, 0)));
    let right = brightness(movingPixel(at + vec2i(1, 0)));
    let up = brightness(movingPixel(at - vec2i(0, 1)));
    let down = brightness(movingPixel(at + vec2i(0, 1)));
    let high = max(y, max(max(left, right), max(up, down)));
    let low = min(y, min(min(left, right), min(up, down)));
    let range = high - low;
    if (range < max(0.03125, high * 0.095)) { return center; }
    let nw = brightness(movingPixel(at + vec2i(-1, -1)));
    let ne = brightness(movingPixel(at + vec2i(1, -1)));
    let sw = brightness(movingPixel(at + vec2i(-1, 1)));
    let se = brightness(movingPixel(at + vec2i(1, 1)));
    let rows = abs(nw + sw - 2 * left) + 2 * abs(up + down - 2 * y) + abs(ne + se - 2 * right);
    let columns = abs(nw + ne - 2 * up) + 2 * abs(left + right - 2 * y) + abs(sw + se - 2 * down);
    let horizontal = rows >= columns;
    let axis = select(vec2i(1, 0), vec2i(0, 1), horizontal);
    let negative = select(left, up, horizontal);
    let positive = select(right, down, horizontal);
    let reverse = abs(negative - y) > abs(positive - y);
    let across = select(axis, -axis, reverse);
    let other = movingPixel(at + across);
    let gradient = brightness(other) - y;
    if (abs(gradient) < range * 0.4) { return center; }
    let middle = y + gradient * 0.5;
    let threshold = abs(gradient) * 0.25;
    let forward = select(down + select(se, sw, reverse), right + select(se, ne, reverse), horizontal);
    let backward = select(up + select(ne, nw, reverse), left + select(sw, nw, reverse), horizontal);
    let a = edgeEnd(at, across, axis.yx, middle, threshold, forward);
    let b = edgeEnd(at, across, -axis.yx, middle, threshold, backward);
    let nearest = select(a, b, b.x < a.x);
    let coverage = select(0.0, 0.5 - nearest.x / (a.x + b.x), nearest.y * gradient > 0);
    let average = (2 * (left + right + up + down) + nw + ne + sw + se) / 12;
    let subpixel = smoothstep(0.13, 1, abs(average - y) / range);
    return mix(center, other, max(coverage, 0.75 * subpixel * subpixel));
}

@fragment fn show(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let at = position.xy - display.offset - 0.5;
    let projected = display.origin + at.x * display.across + at.y * display.down.xyz;
    let source = clamp(projected.xy / projected.z, vec2f(0), display.size - 1);
    let low = vec2u(source);
    let share = fract(source);
    var color: vec4f;
    if (display.moving > 0) {
        color = antialiased(vec2i(round(source)));
    } else {
        color = pixel(low);
        if (any(share != vec2f(0))) {
            let high = min(low + 1, vec2u(display.size) - 1);
            let upper = mix(color, pixel(vec2u(high.x, low.y)), share.x);
            let lower = mix(pixel(vec2u(low.x, high.y)), pixel(high), share.x);
            color = mix(upper, lower, share.y);
        }
        if (display.blend > 0) { color = mix(color, antialiased(vec2i(round(source))), display.blend); }
    }
    if (color.a == 1.0) { return color; }
    let shade = display.backdrop;
    let row = floor((position.y - shade.x) / shade.w) / ceil(shade.y / shade.w);
    let bright = floor(vec3f(235, 240, 236) + vec3f(14, 9, 9) * row);
    let dark = vec3f(floor(44 - 12 * row)) + vec3f(0, 1, 4);
    return vec4f(color.rgb + select(bright, dark, shade.z > 0) * ((1 - color.a) / 255), 1);
}
