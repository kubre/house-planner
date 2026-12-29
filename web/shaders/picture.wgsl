struct Pixel { sharp: vec4f, cover: vec4f, soft: vec4f, gloss: vec4f, shine: vec4f, open: vec4f, place: vec4f, normal: vec3f, lean: u32, beyond: f32 }

fn pixelCount() -> u32 { return v.eye.size.x * v.eye.size.y; }
fn liveWord(row: u32, i: u32) -> u32 { return word(v.planes, row * pixelCount() + i); }
fn setLiveWord(row: u32, i: u32, value: u32) { put(v.planes, row * pixelCount() + i, value); }

fn joined(light: vec3f) -> u32 {
    let c = min(light, vec3f(32000));
    let peak = max(most3(c), 2e-5);
    let power = (bitcast<i32>(peak) >> 23) - 126;
    let bits = min(vec3u(max(c, vec3f(0)) * bitcast<f32>((136 - power) << 23) + 0.5), vec3u(511));
    return bits.x | (bits.y << 9) | (bits.z << 18) | (u32(power + 16) << 27);
}
fn parted(packed: u32) -> vec3f { return vec3f(vec3u(packed & 511, (packed >> 9) & 511, (packed >> 18) & 511)) * bitcast<f32>(((packed >> 27) + 102) << 23); }
fn farOf(state: u32) -> f32 { return unpack2x16float(state).y; }

fn livePlace(i: u32) -> vec4f {
    let far = farOf(liveWord(2, i));
    if (far < 0) { return vec4f(0, 0, 0, far); }
    return vec4f(triple(v.places, 3 * i), far);
}
fn placeOf(i: u32) -> vec4f {
    if (live) { return livePlace(i); }
    return four(v.places, 4 * i);
}

fn edgeSamples() -> u32 { return select(3u, 5u, has(detailed)); }

fn load(i: u32) -> Pixel {
    var x: Pixel;
    x.normal = normalAt(i);
    x.place = placeOf(i);
    if (live) {
        let state = liveWord(2, i);
        let count = select(1, edgeSamples(), (state & 8) != 0);
        x.sharp = vec4f(parted(liveWord(0, i)), f32(count));
        x.cover = vec4f(parted(liveWord(1, i)), f32(state & 7));
        if ((state & 16) != 0) { x.shine = vec4f(parted(liveWord(3, i)), 0); }
        if ((state & 32) != 0) { x.open = vec4f(parted(liveWord(4, i)), 0); }
        x.open.w = f32((state >> 6) & 511) / 102.0;
        if ((state & 0x8000) != 0) { x.beyond = bitcast<f32>(liveWord(3, i)); }
        if (count > 1) { x.lean = word(v.leans, i); }
        return x;
    }
    let n = pixelCount();
    x.sharp = four(v.planes, 4 * i);
    x.cover = four(v.planes, 4 * (n + i));
    x.soft = four(v.planes, 4 * (2 * n + i));
    x.gloss = four(v.planes, 4 * (3 * n + i));
    x.shine = four(v.planes, 4 * (4 * n + i));
    x.open = four(v.planes, 4 * (5 * n + i));
    x.lean = word(v.leans, i);
    return x;
}
