struct Taps { sum: vec4f, square: f32, total: f32, mean: f32, tolerance: f32 }
struct Light { soft: vec3f, gloss: vec3f }
struct Tally { light: vec3f, albedo: vec3f, sky: vec3f, cover: f32, shade: f32, solid: bool }
struct Recall { over: f32, held: vec4f, weight: f32 }

var<workgroup> found: atomic<u32>;
var<workgroup> firstEdge: u32;

const besideEdge = array<vec2i, 4>(vec2i(1, 0), vec2i(-1, 0), vec2i(0, 1), vec2i(0, -1));

fn differs(n: vec3f, near: f32, before: f32, m: vec3f, far: f32, after: f32) -> bool {
    if (near < 0 || far < 0) { return (near < 0) != (far < 0); }
    let threshold = select(0.3 * (before + after) + 0.02, 0.1 * (before + after) + 0.004, has(detailed));
    return abs(near - far) > 0.02 * near + 0.02 || abs(before - after) > threshold || dot(n, m) < select(0.86, 0.96, has(detailed));
}

fn brightness(i: u32) -> f32 { return luminance(parted(liveWord(0, i)) + parted(liveWord(1, i))); }

fn isEdge(at: vec2u) -> bool {
    if (any(at >= t.threads)) { return false; }
    let size = vec2i(v.eye.size);
    let i = at.y * v.eye.size.x + at.x;
    let normal = normalAt(i);
    let near = farOf(liveWord(2, i));
    let before = brightness(i);
    for (var k = 0u; k < 4; k++) {
        let u = vec2i(at) + besideEdge[k];
        if (any(u < vec2i(0)) || any(u >= size)) { continue; }
        let j = u32(u.y) * v.eye.size.x + u32(u.x);
        if (differs(normal, near, before, normalAt(j), farOf(liveWord(2, j)), brightness(j))) { return true; }
    }
    return false;
}

fn edgeMask(i: u32, state: u32, at: vec2u, count: u32) -> u32 {
    let kind = select(0, state & samplingMask, has(fan));
    if (kind == plateSample) { return plateBoundary; }
    if (count != 1) { return 0; }
    put(v.leans, i, 0);
    let depth = farOf(state);
    let tolerance = select(0.5, max(0.02, depth * 0.014), has(fan));
    var mask = 0u;
    for (var axis = 0u; axis < 2; axis++) {
        if (at[axis] + 1 >= v.eye.size[axis]) { continue; }
        let other = liveWord(2, i + select(v.eye.size.x, 1, axis == 0));
        let next = select(0, other & samplingMask, has(fan));
        if (next == plateSample) { continue; }
        if (kind != next) { mask |= select(verticalTrim | verticalBoundary, horizontalTrim | horizontalBoundary, axis == 0); }
        else if (abs(depth - farOf(other)) > tolerance) { mask |= select(verticalBoundary, horizontalBoundary, axis == 0); }
    }
    return mask;
}

fn settlePixel(at: vec2u) {
    let n = pixelCount();
    let y = at.y * v.film.x;
    let i = y + at.x;
    let place = four(v.places, 4 * i);
    let soft = four(v.planes, 4 * (2 * n + i));
    let gloss = four(v.planes, 4 * (3 * n + i));
    let count = number(v.planes, 4 * i + 3);
    let seen = place.w > 0;
    var glossy = false;
    let size = 1.6 / v.eye.scale * select(1.0, place.w, seen && has(fan));
    var matte = averaged(soft);
    if (!seen) { matte = vec3f(number(v.planes, 4 * (5 * n + i) + 3) / max(count - number(v.planes, 4 * (n + i) + 3), 1.0)); }
    for (var k = 0u; k < 8; k++) {
        let column = (at.x & ~7u) + k;
        if (column < v.film.x && number(v.planes, 4 * (3 * n + y + column) + 3) > 0) { glossy = true; }
    }
    let contact = contactNear(at, false);
    var shine = matte;
    if (!seen) { shine = vec3f(0); } else if (gloss.w > 0) { shine = averaged(gloss); }
    putReceived(t.to, i, vec4f(matte / contact, 0), vec4f(shine, 0));
    putGuide(i, Guide(place.xyz, word(v.normals, i), inverseSqrt(max(select(count, soft.w, seen), 1.0)) * select(-1.0, 1.0, seen), select(-size, size, glossy)));
    putNumber(v.contacts, i, contact);
}

fn started(c: vec4f, first: bool, doubt: f32) -> Taps {
    let mean = luminance(c.xyz);
    let spread = select(c.w * (2 + doubt * 12), mean * doubt * 12, first);
    return Taps(c * 4, mean * mean * 4, 4, mean, 1 / (spread + mean * select(0.006, 0.3 / f32(v.coarse), t.first != 0) + 1e-5));
}

fn add(taps: ptr<function, Taps>, c: vec4f, away: f32, share: f32) {
    let other = luminance(c.xyz);
    let apart = (other - (*taps).mean) * (*taps).tolerance;
    var fade = 1 + (away + apart * apart) * 0.25;
    fade *= fade;
    let weight = share / (fade * fade);
    (*taps).sum += c * weight;
    (*taps).square += other * other * weight;
    (*taps).total += weight;
}

fn finished(taps: Taps, first: bool, doubt: f32) -> vec4f {
    let c = taps.sum / taps.total;
    let middle = luminance(c.xyz);
    return vec4f(c.xyz, select(c.w * 0.55, min(sqrt(max(taps.square / taps.total - middle * middle, 0.0)), middle * doubt * 2.5), first));
}

fn guideNormal(i: u32) -> vec3f { return unpackedNormal(word(v.guides, 6 * i + 3)); }
fn guidePlace(i: u32) -> vec3f { return triple(v.guides, 6 * i); }

fn spreadAt(i: u32, n: vec3f) -> vec2f { return vec2f(select(0.0, softAt(t.source, i).w, dot(n, guideNormal(i)) > 0.9), glossAt(t.source, i).w); }

fn spreadNear(at: vec2u, n: vec3f) -> vec2f {
    let low = max(at, vec2u(t.step)) - t.step;
    let high = min(at + t.step, v.film - 1);
    let row = at.y * v.film.x;
    return (spreadAt(row + low.x, n) + spreadAt(row + high.x, n) + spreadAt(low.y * v.film.x + at.x, n) + spreadAt(high.y * v.film.x + at.x, n)) * 0.25;
}

fn cellsAlong(p: vec3f, way: vec3f) -> vec2f {
    let e = v.eye;
    let away = p - e.place;
    let along = away.x * e.sine - away.y * e.cosine;
    let moved = way.x * e.sine - way.y * e.cosine;
    let seen = vec2f(away.x * e.cosine + away.y * e.sine, along * e.rise - away.z * e.run);
    let turned = vec2f(way.x * e.cosine + way.y * e.sine, moved * e.rise - way.z * e.run);
    let stride = turned * (along * e.run + away.z * e.rise) - seen * (moved * e.run + way.z * e.rise);
    return stride / max(length(stride), 1e-6);
}

fn smoothPixel(at: vec2u) {
    let o = at.y * v.film.x + at.x;
    let g = guideAt(o);
    let n = unpackedNormal(g.normal);
    let p = g.place;
    let first = t.step == 1 && t.count == 0;
    let glossy = g.reach > 0;
    let reach = 1 / (abs(g.reach) * f32(t.step) + 0.004);
    let doubt = abs(g.doubt);
    var matte = softAt(t.source, o);
    var shine = glossAt(t.source, o);
    let rough = t.first != 0 && v.coarse > 2;
    if (!first && (glossy || rough)) {
        let near = spreadNear(at, n);
        if (rough) { matte.w = max(matte.w, near.x); }
        shine.w = max(shine.w, near.y);
    }
    var soft = started(matte, first, doubt);
    var gloss = soft;
    if (glossy) { gloss = started(shine, first, doubt); }
    if (first) { gloss.tolerance = 0; }
    var matched = 0.0;
    for (var y = -1; y <= 1; y++) {
        for (var x = -1; x <= 1; x++) {
            let u = vec2i(at) + vec2i(x, y) * i32(t.step);
            if ((x == 0 && y == 0) || any(u < vec2i(0)) || any(u >= vec2i(v.film))) { continue; }
            let k = u32(u.y) * v.film.x + u32(u.x);
            var turn = dot(n, guideNormal(k));
            if (turn <= 0) { continue; }
            let away = abs(dot(n, guidePlace(k) - p)) * reach;
            turn *= turn;
            turn *= turn;
            turn *= turn;
            let share = turn * turn * select(1.0, 2.0, x == 0 || y == 0);
            if (away < 1) { matched += share; }
            add(&soft, softAt(t.source, k), away, share);
            if (glossy) { add(&gloss, glossAt(t.source, k), away, share); }
        }
    }
    if (matched < 7 && v.coarse > 1 && has(fan) && g.doubt > 0) {
        var level = vec3f(1, 0, 0);
        if (abs(n.z) <= 0.9) { level = normalize(vec3f(n.y, -n.x, 0)); }
        let across = cellsAlong(p, level);
        let up = cellsAlong(p, cross(n, level));
        for (var k = 0; k < 16; k++) {
            let far = (k & 7) - 4;
            let u = vec2i(round(vec2f(at) + select(up, across, k < 8) * f32(select(far + 1, far, far < 0) * i32(t.step))));
            if (any(u < vec2i(0)) || any(u >= vec2i(v.film))) { continue; }
            let c = u32(u.y) * v.film.x + u32(u.x);
            let away = abs(dot(n, guidePlace(c) - p)) * reach * f32(t.step);
            if (away > 1 || dot(n, guideNormal(c)) < 0.97) { continue; }
            add(&soft, softAt(t.source, c), away, 2);
            if (glossy) { add(&gloss, glossAt(t.source, c), away, 2); }
        }
    }
    matte = finished(soft, first, doubt);
    shine = matte;
    if (glossy) { shine = finished(gloss, first, doubt); }
    putReceived(t.to, o, matte, shine);
}

fn keepPixel(at: vec2u) {
    let i = at.y * t.step * v.film.x + at.x * t.step;
    let o = 8 * (at.y * (v.film.x / t.step) + at.x);
    let g = guideAt(i);
    putTriple(v.trails, o, g.place);
    put(v.trails, o + 3, g.normal);
    putHalfFour(v.trails, o + 4, vec4f(softAt(t.source, i).xyz, select(-1, 1 / (g.doubt * g.doubt), g.doubt > 0)));
    putHalfFour(v.trails, o + 6, vec4f(glossAt(t.source, i).xyz, number(v.contacts, i) * select(-1.0, 1.0, g.reach > 0)));
}

fn groundedAt(i: u32) -> f32 { return grounded(number(v.contacts, i)); }

fn unsampled(at: vec2u, place: vec3f, n: vec3f) -> vec3f { return stored(place, n, nowhere) * contactFrom(at.y * v.eye.size.x + at.x, at, live, 4); }

fn facingShare(facing: f32) -> f32 {
    var turn = facing * facing;
    turn *= turn;
    turn *= turn;
    return turn * turn;
}

fn nearby(at: vec2u, place: vec4f, n: vec3f) -> Light {
    if (v.coarse == 1) {
        let c = at.y * v.film.x + at.x;
        return Light(softAt(t.source, c).xyz * groundedAt(c), glossAt(t.source, c).xyz);
    }
    let q = (vec2f(at) - vec2f(v.shift)) / f32(v.coarse);
    let low = floor(q);
    let part = q - low;
    var soft = vec3f(0);
    var gloss = vec3f(0);
    var total = 0.0;
    var contact = 0.0;
    for (var k = 0u; k < 4; k++) {
        let u = vec2i(low) + vec2i(vec2u(k & 1, k >> 1));
        var weight = select(1 - part.x, part.x, (k & 1) != 0) * select(1 - part.y, part.y, (k >> 1) != 0);
        if (weight == 0 || any(u < vec2i(0)) || any(u >= vec2i(v.film))) { continue; }
        let c = u32(u.y) * v.film.x + u32(u.x);
        let g = guideAt(c);
        let turn = dot(unpackedNormal(g.normal), n);
        let rest = 2.01 - abs(dot(g.place - place.xyz, n)) / (abs(g.reach) + 0.004);
        if (turn < 0.5 || rest <= 0) { continue; }
        weight *= facingShare(turn) * rest;
        soft += softAt(t.source, c).xyz * weight;
        gloss += glossAt(t.source, c).xyz * weight;
        contact += groundedAt(c) * weight;
        total += weight;
    }
    let support = 1.93;
    let detailWidth = 0.077;
    let close = select(has(detailed), place.w * f32(v.coarse) < v.eye.scale * detailWidth, has(fan));
    if (live && total < support && place.w > 0 && close) {
        let proximity = select(1.0, 1 - smoothstep(0.039, detailWidth, place.w * f32(v.coarse) / v.eye.scale), has(fan));
        let missing = proximity * clamp((support - total) * 1.3, 0.0, 1.0);
        let uncovered = total == 0;
        var adjacent = vec3f(0);
        var available = 0.0;
        var occlusion = 0.0;
        let span = select(1, 5, uncovered && has(detailed));
        for (var y = -span; y <= span + 1; y++) {
            for (var x = -span; x <= span + 1; x++) {
                let u = vec2i(low) + vec2i(x, y);
                if (any(u < vec2i(0)) || any(u >= vec2i(v.film))) { continue; }
                let c = u32(u.y) * v.film.x + u32(u.x);
                let g = guideAt(c);
                if (g.doubt < 0) { continue; }
                let delta = g.place - place.xyz;
                let height = dot(delta, n);
                let reach = abs(g.reach);
                let distance = max(length(delta), 0.0001);
                let cover = max(0.0, 1 - distance / (3 * reach + 0.004));
                occlusion = max(occlusion, (height / distance - 0.02) * cover);
                let rest = 2.01 - abs(height) / (reach + 0.004);
                if (rest <= 0) { continue; }
                let turn = dot(unpackedNormal(g.normal), n);
                let d = vec2f(u) - q;
                var weight = missing * rest / (1 + dot(d, d));
                if (turn < 0.5) {
                    if (total == 0 && turn > -0.9) {
                        adjacent += softAt(t.source, c).xyz * (groundedAt(c) * weight);
                        available += weight;
                    }
                    continue;
                }
                weight *= facingShare(turn);
                soft += softAt(t.source, c).xyz * weight;
                gloss += glossAt(t.source, c).xyz * weight;
                contact += groundedAt(c) * weight;
                total += weight;
            }
        }
        let dim = select(1.0, 1 - 0.38 * occlusion * missing, total == 0);
        soft *= dim;
        if (total == 0 && available > 0) {
            soft = adjacent * (dim / available);
            gloss = soft;
            total = 1;
            contact = 1;
        }
        if (uncovered && total > 0 && proximity < 1) {
            let base = unsampled(at, place.xyz, n);
            soft = mix(base, soft * (contact / (total * total)), proximity);
            gloss = mix(base, gloss / total, proximity);
            total = 1;
            contact = 1;
        }
    }
    if (total > 0) { return Light(soft * (contact / (total * total)), gloss / total); }
    if (place.w < 0) { return Light(vec3f(1), vec3f(0)); }
    let light = unsampled(at, place.xyz, n);
    return Light(light, light);
}

fn leaned(at: vec2u, lean: u32, solid: f32, albedo: vec3f, shine: vec3f) -> Light {
    var sum = Light(vec3f(0), vec3f(0));
    var total = 0.0;
    var weighted = 0.0;
    var other = 0.0;
    for (var k = 0u; k < 5; k++) {
        var share = max(solid - other, select(0.0, 1.0, total == 0));
        if (k < 4) { share = f32((lean >> (8 * k)) & 255); }
        if (share <= 0) { continue; }
        other += share;
        var u = at;
        if (k == 0) { u.x -= min(at.x, 1); }
        if (k == 1) { u.x = min(at.x + 1, v.eye.size.x - 1); }
        if (k == 2) { u.y -= min(at.y, 1); }
        if (k == 3) { u.y = min(at.y + 1, v.eye.size.y - 1); }
        let i = u.y * v.eye.size.x + u.x;
        let place = placeOf(i);
        if (place.w <= 0) { continue; }
        let light = nearby(u, place, normalAt(i));
        let weight = share * rangeWeight(desk.exposure * luminance(albedo * light.soft + shine * light.gloss));
        sum.soft += light.soft * weight;
        sum.gloss += light.gloss * weight;
        total += share;
        weighted += weight;
    }
    if (weighted == 0) { return sum; }
    total = min(total, 1.0) / weighted;
    return Light(sum.soft * total, sum.gloss * total);
}

fn tallyOf(at: vec2u, gain: vec3f, calm: f32) -> Tally {
    let x = load(at.y * v.eye.size.x + at.x);
    let count = max(x.sharp.w, 1e-3);
    let part = x.cover.w;
    if (part == 0) {
        var shade = x.open.w / count;
        if (!(live && has(fan))) { shade = nearby(at, x.place, x.normal).soft.x; }
        return Tally(vec3f(0), vec3f(0), vec3f(0), 0, shade, false);
    }
    let albedo = x.cover.xyz / part;
    let shine = x.shine.xyz / part;
    var e = Light(vec3f(0), vec3f(0));
    if (x.place.w > 0) {
        if (x.lean == 0) { e = nearby(at, x.place, x.normal); }
        else { e = leaned(at, x.lean, part, albedo, shine); }
    } else if (luminance(albedo + shine) != 0) {
        if (x.soft.w > 0) {
            e.soft = averaged(x.soft);
            e.gloss = e.soft;
            if (x.gloss.w > 0) { e.gloss = averaged(x.gloss); }
        } else { e = leaned(at, 0x01010101, 0, albedo, shine); }
    }
    var shade = 1.0;
    if (part < count) {
        if (live || x.place.w > 0) { shade = x.open.w / (count - part); }
        else { shade = nearby(at, x.place, x.normal).soft.x; }
    }
    return Tally(x.sharp.xyz * gain / part + albedo * greyed(e.soft * gain, calm) + shine * greyed(e.gloss * gain, calm), albedo, x.open.xyz / part, part / count, shade, x.open.x == 0);
}

const fixedPoint = 1024.0;
const neutrality = 0.19;

fn samplePixel(k: u32) {
    let at = k * t.step;
    let y = tallyOf(vec2u(at % t.count, at / t.count) + (v.eye.size - vec2u(t.count, t.first)) / 2, vec3f(1), 0);
    var bare = y.light;
    if (luminance(y.albedo) > 0) { bare = y.light / max(y.albedo, vec3f(0.03)); }
    putHalfFour(v.readings, 4 * k, vec4f(y.light, 0));
    putHalfFour(v.readings, 4 * k + 2, vec4f(bare, select(0.0, 1.0, y.solid)));
    if (!y.solid) { return; }
    let c = max(bare, vec3f(0)) / (luminance(bare) + 0.02);
    for (var i = 0u; i < 3; i++) { atomicAdd(&desk.sum[i], u32(c[i] * fixedPoint + 0.5)); }
    atomicAdd(&desk.count, 1u);
}

fn sortReading(k: u32) {
    let light = halfFour(v.readings, 4 * k);
    let bare = halfFour(v.readings, 4 * k + 2);
    if (bare.w == 0) { return; }
    let value = sqrt(max(luminance(light.xyz * desk.balance) * luminance(bare.xyz) * 0.34, 0.0));
    atomicAdd(&desk.levels[u32(clamp((log2(value + 1e-5) + 14) * 6, 0.0, 127.0))], 1u);
}

fn blurHazeCell(at: vec2u) {
    let size = t.threads;
    let half = size.x * size.y;
    let source = select(0, half, t.step != 0);
    let along = select(vec2i(1, 0), vec2i(0, 1), t.step != 0);
    let i = at.y * size.x + at.x;
    let far = halfFour(t.to, 2 * (source + i)).w;
    var total = 0.0;
    var sum = vec3f(0);
    for (var k = -2; k <= 2; k++) {
        let u = vec2u(clamp(vec2i(at) + along * k, vec2i(0), vec2i(size) - 1));
        let c = halfFour(t.to, 2 * (source + u.y * size.x + u.x));
        let weight = select(1.0, 0.5, abs(k) == 2) / (0.05 + abs(c.w - far) / far);
        sum += c.xyz * weight;
        total += weight;
    }
    putHalfFour(t.to, 2 * (half - source + i), vec4f(sum / total, far));
}

fn hazeAt(at: vec2u, far: f32) -> vec3f {
    let size = (v.film + 1) / 2;
    let u = max((vec2f(at) - vec2f(v.shift)) / f32(2 * v.coarse), vec2f(0));
    let low = min(vec2u(u), size - 1);
    let high = min(low + 1, size - 1);
    let part = u - vec2f(low);
    var sum = vec3f(0);
    var total = 0.0;
    for (var k = 0u; k < 4; k++) {
        let c = halfFour(t.to, 2 * (select(low.y, high.y, k > 1) * size.x + select(low.x, high.x, (k & 1) != 0)));
        let weight = (select(1 - part.x, part.x, (k & 1) != 0) * select(1 - part.y, part.y, k > 1) + 0.001) / (0.02 + abs(c.w - far) / far);
        sum += c.xyz * weight;
        total += weight;
    }
    return sum / total;
}

fn lineTable() -> vec2u {
    if (t.step == 0) { return v.lines; }
    return select(v.fresh, v.places, t.step == 1);
}
fn lineAt(i: u32) -> vec4f { return halfFour(lineTable(), 2 * i); }

fn spreadOf(far: f32) -> f32 { return clamp(abs(1 / far - desk.focus) * t.strength * v.eye.scale - 0.5, 0.0, 0.007 * f32(v.eye.size.y)); }

fn blurFocusCell(at: vec2u) {
    let size = v.eye.size;
    let i = at.y * size.x + at.x;
    let far = sightedFar(i, false);
    let own = spreadOf(far);
    var reach = own;
    let most = 0.007 * f32(size.y);
    for (var k = 0u; k < 8; k++) {
        let angle = circle * (f32(k) + 0.5) / 8;
        let away = most * select(0.4, 0.8, (k & 1) != 0);
        let u = vec2u(clamp(vec2i(at) + vec2i(round(vec2f(cos(angle), sin(angle)) * away)), vec2i(0), vec2i(size) - 1));
        let other = sightedFar(u.y * size.x + u.x, false);
        if (other < far * 0.97) { reach = max(reach, spreadOf(other)); }
    }
    var sum = halfFour(v.lines, 2 * i);
    var total = 1.0;
    if (reach >= 0.5) {
        for (var k = 0u; k < t.count; k++) {
            let angle = f32(k) * 2.3999632;
            let away = reach * sqrt((f32(k) + 0.5) / f32(t.count));
            let u = vec2u(clamp(vec2i(at) + vec2i(round(vec2f(cos(angle), sin(angle)) * away)), vec2i(0), vec2i(size) - 1));
            let j = u.y * size.x + u.x;
            let other = sightedFar(j, false);
            var spread = spreadOf(other);
            if (other > far) { spread = min(spread, own); }
            let weight = unit(spread - away + 1);
            sum += halfFour(v.lines, 2 * j) * weight;
            total += weight;
        }
    }
    putHalfFour(t.to, 2 * i, sum / total);
}

fn graded(light: vec3f) -> vec3f {
    if (t.count == 0) { return light; }
    var c = sqrt(saturate(light * exp2(t.change * vec3f(0.6, 0.05, -0.75))));
    c = mix(c, c * c * (3 - 2 * c), t.goal);
    c = mix(vec3f(luminance(c)), c, t.strength);
    let low = 1 - c;
    c = saturate(c + t.unlit * (low * low * low * vec3f(0.022, 0.03, 0.042) + c * c * low * vec3f(0.05, 0.015, -0.045)));
    return c * c;
}

fn composePixel(at: vec2u) {
    let y = tallyOf(at, desk.balance, neutrality);
    let i = at.y * v.eye.size.x + at.x;
    var light = y.sky + y.light;
    if (t.first != 0) { light += hazeAt(at, sightedFar(i, live)) * desk.balance; }
    let c = light * desk.exposure;
    put(v.lines, 2 * i, halves(c.xy));
    if (has(fan)) {
        put(v.lines, 2 * i + 1, halves(vec2f(c.z, y.cover)));
        return;
    }
    let shares = vec2u(vec2f(unit(y.cover), unit(y.shade)) * 255 + 0.5);
    put(v.lines, 2 * i + 1, (halves(vec2f(c.z, 0)) & 0xffff) | (shares.x << 16) | (shares.y << 24));
}

fn findGlowAt(at: vec2u) {
    var sum = vec3f(0);
    var level = 0.0;
    var count = 0.0;
    for (var y = at.y * 4; y < min(at.y * 4 + 4, v.eye.size.y); y++) {
        for (var x = at.x * 4; x < min(at.x * 4 + 4, v.eye.size.x); x++) {
            let c = lineAt(y * v.eye.size.x + x).xyz;
            let value = luminance(c);
            if (value > 1) { sum += c * (min(value - 1, 7.0) / value); }
            level += log2(clamp(value, 0.01, 2.0));
            count += 1;
        }
    }
    putHalfFour(t.to, 2 * (at.y * t.threads.x + at.x), vec4f(sum / 16, level / count));
}

fn blurGlowAt(at: vec2u) {
    var sum = vec4f(0);
    var total = 0.0;
    let along = select(vec2i(1, 0), vec2i(0, 1), t.step != 0);
    let radius = select(1.0, clamp(v.by, 0.25, 1.0), has(fan) && v.coarse > 1);
    let reach = i32(ceil(9 * radius));
    let scale = -0.035 / (radius * radius);
    for (var i = -reach; i <= reach; i++) {
        let u = vec2i(at) + along * i;
        if (any(u < vec2i(0)) || any(u >= vec2i(t.threads))) { continue; }
        let weight = exp(f32(i * i) * scale);
        sum += halfFour(t.source, 2 * (u32(u.y) * t.threads.x + u32(u.x))) * weight;
        total += weight;
    }
    putHalfFour(t.to, 2 * (at.y * t.threads.x + at.x), sum / total);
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

const localContrast = 0.16;

fn glowAt(x: u32, y: u32, wide: u32) -> vec4f { return halfFour(t.source, 2 * (y * wide + x)); }

fn heldPair(table: vec2u, i: u32) -> vec4f {
    let last = word(table, i + 1);
    return vec4f(unpack2x16unorm(word(table, i)), f32(last & 0xffff) / 65535.0, f32((last >> 16) & 255) / 255.0);
}
fn putHeld(i: u32, c: vec4f, count: u32) {
    put(v.fresh, 2 * i, pack2x16unorm(c.xy));
    put(v.fresh, 2 * i + 1, u32(c.z * 65535 + 0.5) | (u32(c.w * 255 + 0.5) << 16) | (count << 24));
}

fn developPixel(at: vec2u) {
    let size = (v.eye.size + 3) / 4;
    let i = at.y * v.eye.size.x + at.x;
    var line = lineAt(i);
    var veil = 0.0;
    if (!has(fan)) {
        let shares = word(lineTable(), 2 * i + 1);
        line.w = f32((shares >> 16) & 255) / 255.0;
        veil = f32(shares >> 24) / 255.0;
    }
    let u = max(vec2f(at) * 0.25 - 0.375, vec2f(0));
    let low = min(vec2u(u), size - 1);
    let high = min(low + 1, size - 1);
    let part = u - vec2f(low);
    let above = mix(glowAt(low.x, low.y, size.x), glowAt(high.x, low.y, size.x), part.x);
    let below = mix(glowAt(low.x, high.y, size.x), glowAt(high.x, high.y, size.x), part.x);
    let glow = mix(above, below, part.y);
    if (has(fan)) { line = vec4f(line.xyz * exp2(clamp(log2(max(luminance(line.xyz), 0.01)) - glow.w, -3.0, 1.0) * localContrast), line.w); }
    let c = graded(saturate(toned(line.xyz + glow.xyz * 0.14)));
    let ink = 255 * select(1.055 * pow(c, vec3f(1 / 2.4)) - 0.055, 12.92 * c, c <= vec3f(0.0031308)) + dither(at);
    let cover = line.w;
    let most = select((cover + (1 - cover) * select(0.62, 0.4, has(overhead)) * (1 - veil)) * 255 + 0.5, 255.0, cover == 1);
    let seen = vec3u(clamp(ink * cover + 0.5, vec3f(0), vec3f(most)));
    let opaque = u32(most);
    let mode = t.first & 255;
    if (mode >= 2) {
        let now = vec4f(vec4u(seen.zyx, opaque)) / 255.0;
        let whole = mix(heldPair(v.history, 2 * i), now, 1.0 / f32(t.first >> 8));
        putHeld(i, whole, min(t.first >> 4, 255));
        if (mode == 3) { put(t.to, i, pack4x8unorm(whole)); }
        return;
    }
    put(t.to, i, (opaque << 24) | (seen.x << 16) | (seen.y << 8) | seen.z);
    if (mode == 1) {
        put(v.fresh, 2 * i, (seen.z | (seen.y << 16)) * 257);
        put(v.fresh, 2 * i + 1, (seen.x * 257) | (opaque << 16) | (24u << 24));
    }
}

fn split(c: vec4f) -> vec4f { return vec4f(dot(c.xyz, vec3f(0.25, 0.5, 0.25)), 0.5 * (c.x - c.z), dot(c.xyz, vec3f(-0.25, 0.5, -0.25)), c.w); }
fn joinedAgain(c: vec4f) -> vec4f { return vec4f(c.x - c.z + c.y, c.x + c.z, c.x - c.z - c.y, c.w); }

fn heldAt(u: vec2i) -> vec4f {
    let at = vec2u(clamp(u, vec2i(0), vec2i(v.before.size) - 1));
    return heldPair(v.history, 2 * (at.y * v.before.size.x + at.x));
}
fn countAt(at: vec2f) -> f32 {
    let u = vec2u(at);
    return f32(word(v.history, 2 * (u.y * v.before.size.x + u.x) + 1) >> 24) / 16.0;
}
fn isHeld(at: vec2f) -> bool { return all(at >= vec2f(0)) && all(at < vec2f(v.before.size)); }

fn heldNear(p: vec2f) -> vec4f {
    let q = p - 0.5;
    let low = floor(q);
    let f = q - low;
    let a = f * (-0.72 + f * (1.44 - 0.72 * f));
    let b = 1 + f * f * (1.28 * f - 2.28);
    let c = f * (0.72 + f * (1.56 - 1.28 * f));
    let d = f * f * (0.72 * f - 0.72);
    let u = vec2i(low);
    let left = heldAt(u);
    let right = heldAt(u + vec2i(1, 0));
    let down = heldAt(u + vec2i(0, 1));
    let diagonal = heldAt(u + 1);
    let middle = (left * b.x + right * c.x) * b.y + (down * b.x + diagonal * c.x) * c.y;
    let sides = (heldAt(u + vec2i(-1, 0)) * a.x + heldAt(u + vec2i(2, 0)) * d.x) * b.y + (heldAt(u + vec2i(-1, 1)) * a.x + heldAt(u + vec2i(2, 1)) * d.x) * c.y;
    let ends = (heldAt(u + vec2i(0, -1)) * b.x + heldAt(u + vec2i(1, -1)) * c.x) * a.y + (heldAt(u + vec2i(0, 2)) * b.x + heldAt(u + vec2i(1, 2)) * c.x) * d.y;
    return clamp((middle + sides + ends) / (1 - (a.x + d.x) * (a.y + d.y)), min(min(left, right), min(down, diagonal)), max(max(left, right), max(down, diagonal)));
}

fn movedFrom(u: vec2u, i: u32, far: f32) -> vec2f {
    let at = vec2f(u) + v.jitter;
    let r = sight(at);
    let wide = has(fan);
    var p = r.start + r.along * select(far, 5000, far < 0);
    if (!wide) {
        if (far < 0) { p = r.start + r.along * ((v.level - r.start.z) / r.along.z); }
        else { p = triple(v.places, 3 * i); }
    }
    let q = p - v.before.place;
    let sine = v.before.sine;
    let cosine = v.before.cosine;
    let rise = v.before.rise;
    let run = v.before.run;
    let side = select(-sine, sine, wide);
    let along = select(q.x * sine + q.y * cosine, q.x * sine - q.y * cosine, wide);
    let deep = along * run + q.z * rise;
    if (wide && deep < 0.01) { return vec2f(-1e6); }
    return vec2f(q.x * cosine + q.y * side, along * rise - q.z * run) * (v.before.scale / select(1.0, deep, wide)) + v.before.offset - at / v.by;
}

const sharpening = 1.05;

fn recall(source: vec2f, mean: vec4f, spread: vec4f) -> Recall {
    if (!isHeld(source)) { return Recall(0, mean, 0); }
    let held = split(heldNear(source));
    let apart = abs(held - mean) / spread;
    return Recall(max(max(apart.x, apart.y), max(apart.z, apart.w)), held, min(countAt(source), v.held));
}

fn unevenness(state: u32) -> f32 { return f32((state >> 6) & 127) / 127.0; }
fn unevennessAt(i: u32) -> f32 { return unevenness(liveWord(2, i)); }
fn inkAt(i: u32) -> vec4f { return unpack4x8unorm(word(t.source, i)); }

fn turnPixel(at: vec2u, center: vec2f) -> bool {
    let d = sight(center).along;
    let along = d.x * v.before.sine - d.y * v.before.cosine;
    let deep = along * v.before.run + d.z * v.before.rise;
    if (deep <= 0) { return false; }
    let source = vec2f(d.x * v.before.cosine + d.y * v.before.sine, along * v.before.rise - d.z * v.before.run) * (v.before.scale / deep) + v.before.offset;
    if (!isHeld(source)) { return false; }

    let past = heldNear(source);
    let point = center - v.jitter;
    let f = fract(point);
    let low = vec2i(floor(point));
    let last = vec2i(v.eye.size) - 1;
    let a = vec2u(clamp(low, vec2i(0), last));
    let b = vec2u(clamp(low + 1, vec2i(0), last));
    let first = a.y * v.eye.size.x + a.x;
    let second = a.y * v.eye.size.x + b.x;
    let third = b.y * v.eye.size.x + a.x;
    let fourth = b.y * v.eye.size.x + b.x;
    let p = inkAt(first);
    let q = inkAt(second);
    let r = inkAt(third);
    let s = inkAt(fourth);
    let mean = (p + q + r + s) * 0.25;
    let contrast = abs(p - q) + abs(p - r) + abs(s - q) + abs(s - r);
    let delta = min(f, 1 - f);
    let edge = unit(max(contrast.x, max(contrast.y, contrast.z)) * 6);
    let trust = mix(0.4, exp(-10 * dot(delta, delta)), edge);
    let factor = mix(f, 1 / (1 + exp(10 * (1 - 2 * f))), edge);
    let current = mix(mix(p, q, factor.x), mix(r, s, factor.x), factor.y);
    let count = countAt(source);
    let uneven = max(max(unevennessAt(first), unevennessAt(second)), max(unevennessAt(third), unevennessAt(fourth)));
    let strength = max(mix(0.1, 3.0, edge), uneven * min(count, 12.0));
    let whole = mix(past, current, trust / (trust + strength));
    let crisp = clamp(whole + (whole - mean) * 0.6 * edge * (1 - uneven), min(min(p, q), min(r, min(s, whole))), max(max(p, q), max(r, max(s, whole))));
    let i = at.y * t.threads.x + at.x;
    putHeld(i, whole, u32(min((max(count, 1.5) + trust) * 16 + 0.5, 255.0)));
    put(t.to, i, pack4x8unorm(crisp));
    return true;
}

fn putCrisp(at: vec2u, crisp: vec4f) {
    let c = saturate(joinedAgain(crisp));
    put(t.to, at.y * t.threads.x + at.x, pack4x8unorm(vec4f(min(c.xyz + dither(at) / 255, vec3f(c.w)), c.w)));
}

fn walkPixel(at: vec2u, center: vec2f) {
    let last = vec2i(v.eye.size) - 1;
    let base = vec2i(floor(center));
    var near: array<vec4f, 9>;
    var mean = vec4f(0);
    var square = vec4f(0);
    var low = vec4f(1e9);
    var high = vec4f(-1e9);
    var closest = 1e30;
    var far = -1.0;
    var uneven = 0.0;
    var leading = vec2u(0);
    for (var k = 0; k < 9; k++) {
        let u = vec2u(clamp(base + vec2i(k % 3, k / 3) - 1, vec2i(0), last));
        let i = u.y * v.eye.size.x + u.x;
        let c = split(inkAt(i));
        if (k % 2 == 0) {
            let state = liveWord(2, i);
            let distant = farOf(state);
            let order = select(distant, 1e20, distant < 0);
            uneven = max(uneven, unevenness(state));
            if (order < closest) {
                closest = order;
                far = distant;
                leading = u;
            }
        }
        near[k] = c;
        mean += c;
        square += c * c;
        low = min(low, c);
        high = max(high, c);
    }
    var up = vec2f(near[2].x + 2 * near[5].x + near[8].x - near[0].x - 2 * near[3].x - near[6].x, near[6].x + 2 * near[7].x + near[8].x - near[0].x - 2 * near[1].x - near[2].x);
    let steep = length(up);
    let edge = smoothstep(0.02, 0.3, steep);
    up /= max(steep, 1e-5);
    var sharp = vec4f(0);
    var broad = vec4f(0);
    let offset = vec2f(base) + v.jitter - center;
    let x = vec3f(-1, 0, 1) + offset.x;
    let y = vec3f(-1, 0, 1) + offset.y;
    let columns = exp(-6 * x * x);
    let rows = exp(-6 * y * y);
    var total = 0.0;
    var wide = 0.0;
    var trust = 0.0;
    for (var k = 0; k < 9; k++) {
        let away = vec2f(x[k % 3], y[k / 3]);
        let across = dot(away, up);
        let weight = columns[k % 3] * rows[k / 3];
        sharp += near[k] * weight;
        total += weight;
        trust = max(trust, weight);
        let share = exp((1.5 * edge - 2) * dot(away, away) - 4 * edge * across * across);
        broad += near[k] * share;
        wide += share;
    }
    sharp /= total;
    broad /= wide;
    mean /= 9;
    let spread = sqrt(max(square / 9 - mean * mean, vec4f(0))) * 1.25 + 0.002;
    low = max(low, mean - spread);
    high = min(high, mean + spread);
    let source = vec2f(at) + 0.5 + movedFrom(leading, leading.y * v.eye.size.x + leading.x, far);
    var weight = 0.0;
    var held = vec4f(0);
    if (v.held > 0 && isHeld(source)) {
        let count = countAt(source);
        weight = max(1.5 + 0.4 * min(count, 2.5), uneven * min(count, 12.0));
        let past = split(heldNear(source));
        held = clamp(past, low - 0.25 * uneven, high + 0.25 * uneven);
        let apart = abs(past - held) / spread;
        let parallax = distance(v.eye.place, v.before.place) * v.before.scale / closest;
        weight /= (1 + max(apart.x, max(apart.y, apart.z)) * 2) * (1 + parallax * parallax / 4096);
    }
    let share = trust * weight / (weight + 0.7);
    let whole = (held * weight + sharp * share + broad * 0.3) / (weight + share + 0.3);
    putHeld(at.y * t.threads.x + at.x, saturate(joinedAgain(whole)), u32(min((weight + trust) * 16 + 0.5, 255.0)));
    putCrisp(at, clamp(whole + (whole - mean) * 0.4 * (1 - uneven), min(low, whole), max(high, whole)));
}

fn resolvePixel(at: vec2u) {
    let center = (vec2f(at) + 0.5) * v.by;
    let near = min(vec2u(center), v.eye.size - 1);
    let own = near.y * v.eye.size.x + near.x;
    let state = liveWord(2, own);
    let plate = has(fan) && (state & samplingMask) == plateSample;
    if (!plate && t.first != 0) {
        if (turnPixel(at, center)) { return; }
    }
    if (!plate && t.step == 2) {
        walkPixel(at, center);
        return;
    }
    let base = vec2i(floor(center - v.jitter));
    let last = vec2i(v.eye.size) - 1;
    var corners: array<vec4f, 4>;
    var sum = vec4f(0);
    var mean = vec4f(0);
    var square = vec4f(0);
    var around = vec4f(0);
    var low = vec4f(1);
    var high = vec4f(-1);
    var total = 0.0;
    var wide = 0.0;
    var trust = 0.0;
    var closest = 1e30;
    var far = -1.0;
    var leading = vec2u(0);
    for (var y = 0; y <= 1; y++) {
        for (var x = 0; x <= 1; x++) {
            let u = vec2u(clamp(base + vec2i(x, y), vec2i(0), last));
            let i = u.y * v.eye.size.x + u.x;
            let beside = liveWord(2, i);
            let c = split(inkAt(i));
            corners[2 * y + x] = c;
            let distant = farOf(beside);
            let order = select(distant, 1e20, distant < 0);
            if (order < closest) {
                closest = order;
                far = distant;
                leading = u;
            }
            let away = vec2f(base + vec2i(x, y)) + select(v.jitter, vec2f(0.5), (beside & 8) != 0) - center;
            let weight = exp(-10.0 * dot(away, away));
            let broad = exp(-0.7 * dot(away, away));
            around += c * broad;
            wide += broad;
            low = min(low, c);
            high = max(high, c);
            sum += c * weight;
            total += weight;
            trust = max(trust, weight);
            mean += c;
            square += c * c;
        }
    }
    let o = at.y * t.threads.x + at.x;
    if (high.x == 0 && !has(fan)) {
        let shade = u32(255 * around.w / wide + 0.5);
        put(v.fresh, 2 * o, 0);
        put(v.fresh, 2 * o + 1, (shade << 16) | (24u << 24));
        put(t.to, o, shade << 24);
        return;
    }
    sum /= total;
    var trim = false;
    if (plate) {
        let f = center - vec2f(near);
        let cell = select(0u, 1u, f.x >= 0.5) + select(0u, 2u, f.y >= 0.5);
        let gains = unpack4x8unorm(liveWord(4, own));
        sum = split(inkAt(own));
        sum = vec4f(sum.xyz * (gains[cell] * 2.5), sum.w);
        low = min(low, sum);
        high = max(high, sum);
        trust = 1;
    } else if (t.step != 0 && all(base >= vec2i(0)) && all(base < last)) {
        let i = u32(base.y) * v.eye.size.x + u32(base.x);
        var start = word(v.leans, i);
        var right = word(v.leans, i + 1);
        var bottom = word(v.leans, i + v.eye.size.x);
        trim = ((start | right | bottom) & (horizontalTrim | verticalTrim)) != 0;
        start &= 65535;
        right = (right >> 8) & 255;
        bottom &= 255;
        if ((start | right | bottom) != 0) {
            let f = center - v.jitter - vec2f(base);
            var first = vec2f(vec2u(start & 255, start >> 8)) / 256.0;
            var second = vec2f(vec2u(bottom, right)) / 256.0;
            let inside = mix(first, second, f.yx);
            let both = (first != vec2f(0)) & (second != vec2f(0));
            first = select(first, inside, both);
            second = select(second, inside, both);
            let a = select(saturate((f - first) / v.by + 0.5), f, first == vec2f(0));
            let b = select(saturate((f - second) / v.by + 0.5), f, second == vec2f(0));
            let share = mix(a, b, f.yx);
            let rows = mix(mix(corners[0], corners[1], a.x), mix(corners[2], corners[3], b.x), share.y);
            let columns = mix(mix(corners[0], corners[2], a.y), mix(corners[1], corners[3], b.y), share.x);
            sum = (rows + columns) * 0.5;
            trust = 1.0;
        }
    }
    mean *= 0.25;
    let spread = sqrt(max(square * 0.25 - mean * mean, vec4f(0))) * 1.25 + 0.002;
    var held = mean;
    var weight = 0.0;
    if (v.held > 0) {
        var kept = recall(vec2f(at) + 0.5 + movedFrom(leading, leading.y * v.eye.size.x + leading.x, far), mean, spread);
        if ((state & 0x8000) != 0 && abs(farOf(state) - far) < 0.02 * far) {
            let other = recall(vec2f(at) + 0.5 + movedFrom(near, own, farOf(state) + bitcast<f32>(liveWord(3, own))), mean, spread);
            if (other.weight > 0 && other.over < kept.over) { kept = other; }
        }
        held = kept.held;
        weight = kept.weight;
        if (kept.over > 1.6) { held = mean + (held - mean) * 1.6 / kept.over; }
    }
    weight = min(weight, select(select(select(1.2, 1.0, t.step != 0), 0.33, plate), 0.25, trim));
    let amount = select(select(select(sharpening, 0.6, t.step != 0), 0.24, plate), 0.0, trim);
    let whole = (held * weight + sum * trust) / (weight + trust);
    putHeld(o, saturate(joinedAgain(whole)), u32(min((weight + trust) * 16 + 0.5, 255.0)));
    putCrisp(at, clamp(whole + (whole - around / wide) * amount, min(low, whole), max(high, whole)));
}

fn averagePixel(at: vec2u) {
    let i = at.y * t.threads.x + at.x;
    let whole = mix(heldPair(v.history, 2 * i), heldPair(v.fresh, 2 * i), 1.0 / f32(t.count));
    putHeld(i, whole, min(t.count * 16, 255));
    if (t.step != 0) { put(t.to, i, pack4x8unorm(whole)); }
}

@compute @workgroup_size(8, 8) fn findEdges(@builtin(global_invocation_id) id: vec3u, @builtin(local_invocation_index) local: u32) {
    let at = id.xy;
    let i = at.y * v.eye.size.x + at.x;
    var mask = 0u;
    if (all(at < t.threads)) { mask = edgeMask(i, liveWord(2, i), at, t.count); }
    var edge = mask != 0;
    if (!edge && t.count == 0) { edge = isEdge(at); }
    var place = 0u;
    if (edge) { place = atomicAdd(&found, 1u); }
    workgroupBarrier();
    if (local == 0) {
        let count = atomicLoad(&found);
        if (count > 0) { firstEdge = atomicAdd(&desk.edges, count); }
    }
    workgroupBarrier();
    if (edge) { put(v.edges, firstEdge + place, i | mask); }
}
@compute @workgroup_size(64) fn countEdges(@builtin(global_invocation_id) at: vec3u) {
    if (at.x != 0) { return; }
    desk.groups = array<u32, 3>(min((atomicLoad(&desk.edges) + 63) / 64, 65535), 1, 1);
}
@compute @workgroup_size(8, 8) fn settle(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { settlePixel(at.xy); } }
@compute @workgroup_size(8, 8) fn smoothLight(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { smoothPixel(at.xy); } }
@compute @workgroup_size(8, 8) fn keep(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { keepPixel(at.xy); } }
@compute @workgroup_size(64) fn sampleLight(@builtin(global_invocation_id) at: vec3u) { if (at.x < t.threads.x) { samplePixel(at.x); } }
@compute @workgroup_size(64) fn balanceLight(@builtin(global_invocation_id) at: vec3u) {
    if (at.x != 0) { return; }
    var sum: vec3f;
    for (var i = 0u; i < 3; i++) { sum[i] = f32(atomicExchange(&desk.sum[i], 0u)) / fixedPoint; }
    let size = luminance(sum);
    if (size <= 0) { return; }
    var gain = log2(size / max(sum, vec3f(1e-9))) * t.strength;
    gain = exp2(gain + vec3f(1, -2, 1) * (0.17 * (gain.y - 0.5 * (gain.x + gain.z))));
    desk.balance = mix(desk.balance, gain / luminance(gain), t.change);
}
@compute @workgroup_size(64) fn sortLight(@builtin(global_invocation_id) at: vec3u) { if (at.x < t.threads.x) { sortReading(at.x); } }
@compute @workgroup_size(64) fn exposeLight(@builtin(global_invocation_id) at: vec3u) {
    if (at.x != 0) { return; }
    let count = f32(atomicExchange(&desk.count, 0u));
    let low = count * 0.12;
    let high = count * 0.9;
    var seen = 0.0;
    var part = 0.0;
    var level = 0.0;
    for (var i = 0u; i < 128; i++) {
        let held = f32(atomicExchange(&desk.levels[i], 0u));
        let taken = min(seen + held, high) - max(seen, low);
        seen += held;
        if (taken <= 0) { continue; }
        level += taken * (f32(i) + 0.5);
        part += taken;
    }
    var chosen = 1.0;
    if (!has(overhead)) {
        chosen = t.unlit;
        if (part > 0) { chosen = t.goal / (exp2(level / part / 6 - 14) + 1e-4); }
    }
    desk.exposure += (chosen - desk.exposure) * t.change;
    atomicStore(&desk.edges, 0u);
}
@compute @workgroup_size(32, 2) fn compose(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { composePixel(at.xy); } }
@compute @workgroup_size(8, 8) fn findGlow(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { findGlowAt(at.xy); } }
@compute @workgroup_size(8, 8) fn blurGlow(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { blurGlowAt(at.xy); } }
@compute @workgroup_size(32, 2) fn develop(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { developPixel(at.xy); } }
@compute @workgroup_size(32, 2) fn resolve(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { resolvePixel(at.xy); } }
@compute @workgroup_size(8, 8) fn findContact(@builtin(global_invocation_id) at: vec3u) {
    if (all(at.xy < t.threads)) { putNumber(t.to, at.y * v.film.x + at.x, contactFrom(pixelOf(at.xy), at.xy, t.first != 0, t.count)); }
}
@compute @workgroup_size(8, 8) fn blurHaze(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { blurHazeCell(at.xy); } }
@compute @workgroup_size(64) fn findFocus(@builtin(global_invocation_id) at: vec3u) {
    if (at.x != 0) { return; }
    var sum = 0.0;
    var total = 0.0;
    for (var y = -4; y <= 4; y++) {
        for (var x = -4; x <= 4; x++) {
            let u = vec2u(vec2f(v.eye.size) * (0.5 + 0.03 * vec2f(vec2i(x, y))));
            let weight = exp(-0.12 * f32(x * x + y * y));
            sum += weight / sightedFar(u.y * v.eye.size.x + u.x, false);
            total += weight;
        }
    }
    desk.focus = sum / total;
}
@compute @workgroup_size(8, 8) fn blurFocus(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { blurFocusCell(at.xy); } }
@compute @workgroup_size(32, 2) fn average(@builtin(global_invocation_id) at: vec3u) { if (all(at.xy < t.threads)) { averagePixel(at.xy); } }
