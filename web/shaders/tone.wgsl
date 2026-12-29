fn graded(light: vec3f) -> vec3f {
    if (t.count == 0) { return light; }
    var c = sqrt(saturate(light * exp2(t.change * vec3f(0.6, 0.05, -0.75))));
    c = mix(c, c * c * (3 - 2 * c), t.goal);
    c = mix(vec3f(luminance(c)), c, t.strength);
    let low = 1 - c;
    c = saturate(c + t.unlit * (low * low * low * vec3f(0.022, 0.03, 0.042) + c * c * low * vec3f(0.05, 0.015, -0.045)));
    return c * c;
}

fn filmic(c: vec3f) -> vec3f { return c * (0.5966 * c + 0.0249) / (c * (0.5855 * c + 0.0716) + 0.14); }

fn toned(light: vec3f) -> vec3f {
    let c = max(greyed(light, -0.12), vec3f(0));
    let each = filmic(c);
    let peak = max(most3(c), 1e-4);
    let top = filmic(vec3f(peak)).x;
    let bleached = 1 - 1 / (0.2 * max(peak - 1.6, 0.0) + 1);
    return mix(mix(each, c * (top / peak), 0.2 + 0.4 * top), top * vec3f(1, 0.99, 0.97), bleached);
}

fn dither(at: vec2u) -> f32 {
    var grain = at.x * 0x6c8e9cf5u + at.y * 0xba369649u;
    grain = (grain ^ (grain >> 15)) * 0x85ebca6bu;
    grain ^= grain >> 13;
    return (f32(grain & 1023) - 511.5) / 1023;
}

fn developedInk(light: vec3f, at: vec2u) -> vec3f {
    let c = graded(saturate(toned(light)));
    return 255 * select(1.055 * pow(c, vec3f(1 / 2.4)) - 0.055, 12.92 * c, c <= vec3f(0.0031308)) + dither(at);
}
