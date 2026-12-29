@vertex
fn shadowCorner(@builtin(vertex_index) index: u32, @builtin(instance_index) instance: u32) -> @builtin(position) vec4f {
    let part = instance != 0;
    if (index / 3 >= select(v.plain, v.movingPlain, part)) {
        let skip = clearFaces | shaftFace | leafFace | select(0u, canopyFace, has(overhead) || !has(ceilings));
        if ((tagOf(part, index / 3).x & skip) != 0) { return vec4f(0, 0, -1, 1); }
    }
    let p = triple(select(v.corners, v.movingCorners, part), 4 * index);
    return vec4f(sunPosition(p), 1);
}
