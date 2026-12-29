const gpuCalls = ['state', 'room', 'reserve', 'address', 'release', 'write_rows', 'write_words', 'write_bytes', 'read', 'begin', 'build', 'reserve_marks', 'rasterize', 'bind', 'give', 'run', 'run_counted', 'submit', 'outcome']

const requestGpu = async () => {
    try {
        const adapter = await navigator.gpu?.requestAdapter({powerPreference: 'high-performance'})
        if (!adapter || adapter.info.isFallbackAdapter) return null
        const size = Math.min(2 ** 30, adapter.limits.maxStorageBufferBindingSize, adapter.limits.maxBufferSize)
        const requiredFeatures = ['timestamp-query'].filter(name => adapter.features.has(name))
        return await adapter.requestDevice({requiredFeatures, requiredLimits: {maxStorageBufferBindingSize: size, maxBufferSize: size}})
    } catch { return null }
}

const buildTree = (corners, count) => {
    const most = 16, travel = 1.2, least = 6
    const starts = new Uint32Array(count), sizes = new Uint8Array(count), boxes = new Float32Array(6 * count)
    let items = 0
    for (let i = 0; i < count; i++) {
        const a = 12 * i, b = a + 12
        const paired = i + 1 < count && corners[b + 4] === corners[a + 8] && corners[b + 5] === corners[a + 9] && corners[b + 6] === corners[a + 10]
            && corners[b + 8] === corners[a + 4] && corners[b + 9] === corners[a + 5] && corners[b + 10] === corners[a + 6]
        const at = 6 * items
        for (let k = 0; k < 3; k++) {
            const x = corners[a + k], y = corners[a + 4 + k], z = corners[a + 8 + k], w = paired ? corners[b + k] : x
            boxes[at + k] = Math.min(x, y, z, w)
            boxes[at + 3 + k] = Math.max(x, y, z, w)
        }
        starts[items] = i
        sizes[items++] = paired ? 2 : 1
        if (paired) i++
    }
    const order = new Uint32Array(items), centers = new Float32Array(3 * items)
    const numbers = new Float32Array(16 * items), words = new Uint32Array(numbers.buffer)
    const bins = new Float64Array(8 * most), costs = new Float64Array(most)
    const ranges = new Uint32Array(4 * 64), spans = new Float64Array(6 * 64)
    const root = spans.subarray(0, 6).fill(Infinity, 0, 3).fill(-Infinity, 3, 6)
    for (let i = 0; i < items; i++) {
        order[i] = i
        for (let k = 0; k < 3; k++) {
            const center = centers[3 * i + k] = boxes[6 * i + k] + boxes[6 * i + 3 + k]
            root[k] = Math.min(root[k], center)
            root[3 + k] = Math.max(root[3 + k], center)
        }
    }
    ranges.set([0, 0, items, 0])
    let waiting = 1, nodes = 1
    while (waiting) {
        waiting--
        const node = ranges[4 * waiting], start = ranges[4 * waiting + 1], end = ranges[4 * waiting + 2], depth = ranges[4 * waiting + 3]
        const span = 6 * waiting, x = spans[span + 3] - spans[span], y = spans[span + 4] - spans[span + 1], z = spans[span + 5] - spans[span + 2]
        const axis = x >= y && x >= z ? 0 : y >= z ? 1 : 2, low = spans[span + axis], wide = axis === 0 ? x : axis === 1 ? y : z
        const length = end - start, used = Math.min(most, 2 * length), scale = wide > 0 ? used * 0.99999 / wide : 0
        for (let at = 0; at < 8 * used; at += 8) {
            bins[at] = bins[at + 1] = bins[at + 2] = Infinity
            bins[at + 3] = bins[at + 4] = bins[at + 5] = -Infinity
            bins[at + 6] = 0
        }
        for (let i = start; i < end; i++) {
            const item = order[i], from = 6 * item, at = 8 * ((centers[3 * item + axis] - low) * scale | 0)
            const a = boxes[from], b = boxes[from + 1], c = boxes[from + 2], d = boxes[from + 3], e = boxes[from + 4], f = boxes[from + 5]
            if (a < bins[at]) bins[at] = a
            if (b < bins[at + 1]) bins[at + 1] = b
            if (c < bins[at + 2]) bins[at + 2] = c
            if (d > bins[at + 3]) bins[at + 3] = d
            if (e > bins[at + 4]) bins[at + 4] = e
            if (f > bins[at + 5]) bins[at + 5] = f
            bins[at + 6] += sizes[item]
        }
        let a = Infinity, b = Infinity, c = Infinity, d = -Infinity, e = -Infinity, f = -Infinity, triangles = 0
        for (let bin = used - 1; bin >= 0; bin--) {
            const at = 8 * bin
            if (bins[at + 6]) {
                a = Math.min(a, bins[at]); b = Math.min(b, bins[at + 1]); c = Math.min(c, bins[at + 2])
                d = Math.max(d, bins[at + 3]); e = Math.max(e, bins[at + 4]); f = Math.max(f, bins[at + 5])
                triangles += bins[at + 6]
            }
            costs[bin] = triangles ? ((d - a) * (e - b) + (e - b) * (f - c) + (f - c) * (d - a)) * triangles : Infinity
        }
        const at = 8 * node
        numbers[at] = a; numbers[at + 1] = b; numbers[at + 2] = c
        numbers[at + 4] = d; numbers[at + 5] = e; numbers[at + 6] = f
        const area = costs[0] / triangles
        let split = 0
        const left = 6 * waiting, right = left + 6
        if (scale && depth + 32 - Math.clz32(length) < 30) {
            let best = triangles > least ? Infinity : costs[0] - travel * area, chosen = 0, seen = 0
            a = b = c = Infinity
            d = e = f = -Infinity
            for (let bin = 0; bin < used - 1; bin++) {
                const at = 8 * bin
                if (!bins[at + 6]) continue
                a = Math.min(a, bins[at]); b = Math.min(b, bins[at + 1]); c = Math.min(c, bins[at + 2])
                d = Math.max(d, bins[at + 3]); e = Math.max(e, bins[at + 4]); f = Math.max(f, bins[at + 5])
                seen += bins[at + 6]
                const cost = ((d - a) * (e - b) + (e - b) * (f - c) + (f - c) * (d - a)) * seen + costs[bin + 1]
                if (cost < best) { best = cost; chosen = bin + 1 }
            }
            if (chosen) {
                spans[left] = spans[left + 1] = spans[left + 2] = spans[right] = spans[right + 1] = spans[right + 2] = Infinity
                spans[left + 3] = spans[left + 4] = spans[left + 5] = spans[right + 3] = spans[right + 4] = spans[right + 5] = -Infinity
                let i = start, j = end - 1
                while (i <= j) {
                    const item = order[i], from = 3 * item, first = ((centers[from + axis] - low) * scale | 0) < chosen
                    if (first) i++
                    else { order[i] = order[j]; order[j--] = item }
                    const to = first ? left : right, p = centers[from], q = centers[from + 1], r = centers[from + 2]
                    if (p < spans[to]) spans[to] = p
                    if (q < spans[to + 1]) spans[to + 1] = q
                    if (r < spans[to + 2]) spans[to + 2] = r
                    if (p > spans[to + 3]) spans[to + 3] = p
                    if (q > spans[to + 4]) spans[to + 4] = q
                    if (r > spans[to + 5]) spans[to + 5] = r
                }
                split = i
            }
        } else if (triangles > least && length > 1) {
            order.subarray(start, end).sort((a, b) => centers[3 * a + axis] - centers[3 * b + axis])
            split = start + (length >> 1)
            spans.copyWithin(right, left, left + 6)
        }
        words[at + 3] = split ? nodes : start
        words[at + 7] = split ? 0 : length
        if (!split) continue
        const top = 4 * waiting
        ranges[top] = nodes; ranges[top + 1] = start; ranges[top + 2] = split; ranges[top + 3] = depth + 1
        ranges[top + 4] = nodes + 1; ranges[top + 5] = split; ranges[top + 6] = end; ranges[top + 7] = depth + 1
        waiting += 2
        nodes += 2
    }
    const faces = new Uint32Array(count), firsts = new Uint32Array(items + 1)
    let placed = 0
    for (let i = 0; i < items; i++) {
        firsts[i] = placed
        const item = order[i]
        for (let k = 0; k < sizes[item]; k++) faces[placed++] = starts[item] + k
    }
    firsts[items] = placed
    for (let at = 0; at < 8 * nodes; at += 8) {
        const start = words[at + 3], length = words[at + 7]
        if (!length) continue
        words[at + 3] = firsts[start]
        words[at + 7] = firsts[start + length] - firsts[start]
    }
    return {nodes: numbers.subarray(0, 8 * nodes), words, faces}
}

const packTriangles = (corners, faces) => {
    const rows = new Float32Array(12 * faces.length), words = new Uint32Array(rows.buffer)
    for (let i = 0; i < faces.length; i++) {
        const from = 12 * faces[i], to = 12 * i
        for (let k = 0; k < 3; k++) {
            const corner = corners[from + k]
            rows[to + k] = corner
            rows[to + 4 + k] = corners[from + 4 + k] - corner
            rows[to + 8 + k] = corners[from + 8 + k] - corner
        }
        words[to + 3] = faces[i]
    }
    return rows
}

const refitTree = ({nodes, words, faces}, corners) => {
    for (let at = nodes.length - 8; at >= 0; at -= 8) {
        const first = words[at + 3], count = words[at + 7]
        for (let k = 0; k < 3; k++) {
            let low = Infinity, high = -Infinity
            if (count) for (let i = first; i < first + count; i++) for (let from = 12 * faces[i] + k, end = from + 12; from < end; from += 4) {
                low = Math.min(low, corners[from])
                high = Math.max(high, corners[from])
            } else {
                low = Math.min(nodes[8 * first + k], nodes[8 * first + 8 + k])
                high = Math.max(nodes[8 * first + 4 + k], nodes[8 * first + 12 + k])
            }
            nodes[at + k] = low
            nodes[at + 4 + k] = high
        }
    }
}

const createRanges = end => {
    const free = [{at: 256, size: end - 256}]
    return {
        take: size => {
            const i = free.findIndex(range => range.size >= size)
            if (i < 0) return 0
            const {at} = free[i]
            if (free[i].size === size) free.splice(i, 1)
            else free[i] = {at: at + size, size: free[i].size - size}
            return at
        },
        give: (at, size) => {
            let i = free.findIndex(range => range.at > at)
            if (i < 0) i = free.length
            free.splice(i, 0, {at, size})
            for (const k of [i, i - 1]) if (k >= 0 && k + 1 < free.length && free[k].at + free[k].size === free[k + 1].at) free[k].size += free.splice(k + 1, 1)[0].size
        }
    }
}

const createArena = (device, initial) => {
    const {maxStorageBufferBindingSize: limit} = device.limits
    const usage = GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_SRC | GPUBufferUsage.COPY_DST
    const blocks = new Map(), addresses = createRanges(2 ** 32)
    const arena = {buffer: device.createBuffer({size: initial, usage}), blocks}
    let places = createRanges(initial), held = 256
    const pack = size => {
        const {buffer} = arena, encoder = device.createCommandEncoder()
        arena.buffer = device.createBuffer({size, usage})
        places = createRanges(size)
        for (const block of blocks.values()) {
            const from = block.at
            block.at = places.take(block.size)
            encoder.copyBufferToBuffer(buffer, from, arena.buffer, block.at, block.size)
        }
        device.queue.submit([encoder.finish()])
        buffer.destroy()
    }
    const roomy = size => Math.min(limit, Math.max(initial, Math.ceil(1.5 * size / 65536) * 65536))
    const reserve = wanted => {
        const size = Math.ceil(wanted / 256) * 256
        let at = places.take(size)
        if (!at) {
            if (held + size > limit) return 0
            pack(Math.max(arena.buffer.size, roomy(held + size)))
            at = places.take(size)
        }
        const address = addresses.take(size)
        blocks.set(address, {at, size})
        held += size
        return address
    }
    const release = address => {
        const block = blocks.get(address)
        if (!block) return
        blocks.delete(address)
        addresses.give(address, block.size)
        places.give(block.at, block.size)
        held -= block.size
    }
    const place = address => {
        for (const [start, {at, size}] of blocks) if (address >= start && address < start + size) return at + address - start
        return 0
    }
    const trim = () => { if (arena.buffer.size > 2 * roomy(held)) pack(roomy(held)) }
    return Object.assign(arena, {room: () => limit - held, reserve, release, place, trim})
}

const readTextures = pack => {
    const words = new Uint32Array(pack, 0, 14)
    if (words[0] !== 0x31545048) throw new Error('Unknown texture pack')
    return [2, 8].map(at => {
        const [form, width, height, layers, levels, start] = words.subarray(at)
        return {format: form ? 'rgb9e5ufloat' : 'rgba8snorm', size: [width, height, layers], levels, start}
    })
}

const startGraphics = (device, buffer, wake) => {
    if (!device) return {calls: Object.fromEntries(gpuCalls.map(name => ['gpu_' + name, () => 0]))}
    const possible = 1, ready = 2, complete = 4, textured = 8
    const viewSlot = 768, taskSlot = 256, deskSize = 576, deskWord = 118, tableWords = [...Array(28).keys(), 29, 30].map(k => 80 + 2 * k), taskWords = [8, 10], structureWord = 148, deskGroups = 532, deskBalance = 544, header = 512, mostStamps = 62
    const names = ['bake', 'expose', 'exposeLive', 'findEdges', 'countEdges', 'refineEdges', 'gatherLight', 'settle', 'smoothLight', 'keep', 'sampleLight', 'sampleLight', 'balanceLight', 'sortLight', 'exposeLight', 'compose', 'compose', 'findGlow', 'blurGlow', 'develop', 'resolve', 'findContact', 'findHaze', 'blurHaze', 'drawDust', 'findFocus', 'blurFocus', 'average']
    const rays = new Set([0, 1, 2, 5, 6, 22, 24]), live = new Set([2, 5, 6, 11, 16]), still = new Set([1, 7, 10, 15])
    const lines = new Set([0, 4, 5, 10, 11, 12, 13, 14, 24, 25]), strips = new Set([15, 16, 19, 20, 27])
    const develop = 19, average = 27
    const {queue} = device
    let state = possible

    const fail = message => {
        if (!state) return
        console.error(message)
        state = 0
        flights.forEach(flight => { flight.seconds ??= -2 })
        wake()
    }
    device.lost.then(({message}) => fail(message))
    device.onuncapturederror = ({error}) => fail(error.message)

    const visible = GPUShaderStage.COMPUTE
    const buffers = [['uniform', true], ['uniform', true], ['uniform', true], ['storage'], ['read-only-storage'], ['storage']]
    const computeLayout = device.createBindGroupLayout({entries: [
        ...buffers.map(([type, hasDynamicOffset = false], binding) => ({binding, visibility: visible, buffer: {type, hasDynamicOffset}})),
        {binding: 6, visibility: visible, texture: {sampleType: 'uint'}},
        ...[7, 8].map(binding => ({binding, visibility: visible, texture: {viewDimension: '2d-array'}})),
        ...[9, 10].map(binding => ({binding, visibility: visible, sampler: {}}))
    ]})
    const drawn = GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT
    const drawingLayout = device.createBindGroupLayout({entries: [
        {binding: 0, visibility: drawn, buffer: {type: 'uniform', hasDynamicOffset: true}},
        {binding: 1, visibility: drawn, buffer: {type: 'read-only-storage'}}
    ]})
    const layoutOf = layout => device.createPipelineLayout({bindGroupLayouts: [layout]})
    const modules = Object.fromEntries(Object.entries(shaders).map(([name, code]) => [name, device.createShaderModule({label: name, code})]))
    const pipelines = [], drawings = []
    const compile = async kernel => {
        const module = modules[rays.has(kernel) ? 'rays' : 'film'], constants = {live: live.has(kernel), marked: kernel === 2}
        pipelines[kernel] = await device.createComputePipelineAsync({label: names[kernel], layout: computeLayouts, compute: {module, entryPoint: names[kernel], constants}})
    }
    const compileDrawing = async filtered => {
        const module = modules.marks, constants = {filtered}
        drawings[filtered] = await device.createRenderPipelineAsync({
            layout: layoutOf(drawingLayout), vertex: {module, entryPoint: 'placeCorner', constants},
            fragment: {module, entryPoint: 'cover', constants, targets: [{format: 'r32uint'}]},
            depthStencil: {format: 'depth32float', depthWriteEnabled: true, depthCompare: 'greater'}
        })
    }
    const computeLayouts = layoutOf(computeLayout)
    const kernels = [...names.keys()]
    Promise.all([...kernels.filter(kernel => !still.has(kernel)).map(compile), compileDrawing(0), compileDrawing(1)]).then(() => {
        if (state) state |= ready
        wake()
        return Promise.all([...still].map(compile))
    }).then(() => {
        if (state) state |= complete
        wake()
    }).catch(error => fail(error.message))

    const memory = createArena(device, 64 * 2 ** 20), trees = createArena(device, 16 * 2 ** 20)
    const desk = device.createBuffer({size: deskSize, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_SRC | GPUBufferUsage.COPY_DST})
    const groups = device.createBuffer({size: 12, usage: GPUBufferUsage.INDIRECT | GPUBufferUsage.COPY_DST})
    let scans = device.createTexture({size: [1, 1, 1], format: 'rgba8unorm', usage: GPUTextureUsage.TEXTURE_BINDING}).createView({dimension: '2d-array'}), skies = scans
    const repeated = device.createSampler({addressModeU: 'repeat', addressModeV: 'repeat', magFilter: 'linear', minFilter: 'linear', mipmapFilter: 'linear', maxAnisotropy: 8})
    const heavens = device.createSampler({addressModeU: 'repeat', magFilter: 'linear', minFilter: 'linear', mipmapFilter: 'linear'})
    const stamps = device.features.has('timestamp-query') && device.createQuerySet({type: 'timestamp', count: mostStamps})
    const stamped = stamps && device.createBuffer({size: 8 * mostStamps, usage: GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC})
    let uniforms = device.createBuffer({size: 65536, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST})
    let marks, depths, bound = []

    const structures = new Map(), stores = new Map(), readable = new Set(), rows = new Map(), flights = new Map(), pictures = new Map(), balances = new Map(), spare = []
    let next = 1, open

    const bytes = (at, length) => new Uint8Array(buffer(), Number(at), Number(length))
    const copied = (at, length) => new Uint32Array(buffer(), Number(at), Number(length)).slice()
    const writeAt = size => (contents, at, length) => { if (state) queue.writeBuffer(memory.buffer, memory.place(contents), buffer(), Number(at), size * Number(length)) }
    const settle = staging => {
        staging.unmap()
        spare.push(staging)
        if (spare.length > 3) spare.shift().destroy()
    }
    const forget = address => {
        const picture = pictures.get(address)
        if (!picture) return
        pictures.delete(address)
        settle(picture.staging)
    }
    const free = handle => {
        const address = stores.get(handle)
        if (address) {
            stores.delete(handle)
            memory.release(address)
            readable.delete(address)
            rows.delete(address)
            forget(address)
            return
        }
        const structure = structures.get(handle)
        if (!structure) return
        structures.delete(handle)
        trees.release(structure.address)
    }
    const place = (structure, corners) => {
        const {nodes, faces} = structure.tree, size = nodes.byteLength + 48 * faces.length
        structure.address ??= trees.reserve(size)
        if (!structure.address) return false
        structure.split = nodes.byteLength
        const at = trees.place(structure.address)
        queue.writeBuffer(trees.buffer, at, nodes)
        queue.writeBuffer(trees.buffer, at + structure.split, packTriangles(corners, faces))
        return true
    }
    const push = (words, slot, addressed = [], structures = []) => {
        const at = open.used
        open.used += slot
        open.uniforms.push({at: at / 4, words, addressed, structures})
        return at
    }
    const viewed = () => {
        if (open.viewAt < 0) {
            open.viewAt = push(open.view, viewSlot, tableWords, [...open.structures])
        }
        return open.viewAt
    }
    const task = (width, height) => {
        const words = new Uint32Array(14)
        words.set(open.task)
        words.set([width, height], 12)
        return push(words, taskSlot, taskWords)
    }
    const groupsOf = () => {
        const parts = [memory.buffer, trees.buffer, uniforms, marks, scans, skies]
        if (bound.parts?.every((part, i) => part === parts[i])) return bound
        const sized = (part, size) => ({buffer: part, size})
        const resources = [sized(uniforms, 608), sized(uniforms, 64), sized(uniforms, 768), {buffer: memory.buffer}, {buffer: trees.buffer}, {buffer: desk}, marks.createView(), scans, skies, repeated, heavens]
        const entries = list => list.map((resource, binding) => ({binding, resource}))
        bound = {
            parts, compute: device.createBindGroup({layout: computeLayout, entries: entries(resources)}),
            drawing: device.createBindGroup({layout: drawingLayout, entries: entries([resources[0], resources[3]])})
        }
        return bound
    }
    const reserveMarks = (width, height) => {
        if (marks?.width === width && marks.height === height) return
        marks?.destroy()
        depths?.destroy()
        const usage = GPUTextureUsage.RENDER_ATTACHMENT
        marks = device.createTexture({size: [width, height], format: 'r32uint', usage: usage | GPUTextureUsage.TEXTURE_BINDING})
        depths = device.createTexture({size: [width, height], format: 'depth32float', usage})
    }
    const upload = ({uniforms: parts, used}) => {
        if (uniforms.size < used + 768) {
            uniforms.destroy()
            uniforms = device.createBuffer({size: 2 * (used + 768), usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST})
        }
        const words = new Uint32Array(used / 4)
        for (const {at, words: values, addressed, structures: handles} of parts) {
            words.set(values, at)
            for (const k of addressed) words[at + k] = memory.place(values[k])
            handles.forEach((handle, i) => {
                const structure = structures.get(handle)
                if (!structure) return
                const start = trees.place(structure.address)
                words.set([start / 16, (start + structure.split) / 16], at + structureWord + 2 * i)
            })
        }
        queue.writeBuffer(uniforms, 0, words)
    }
    const stagingOf = size => {
        const i = spare.findIndex(staging => staging.size >= size && staging.size <= 2 * size + 65536)
        return i < 0 ? device.createBuffer({size, usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST}) : spare.splice(i, 1)[0]
    }
    const encode = work => {
        if (!marks) reserveMarks(1, 1)
        upload(work)
        const {compute, drawing} = groupsOf(), encoder = device.createCommandEncoder(), address = work.view[deskWord], deskPlace = memory.place(address)
        encoder.copyBufferToBuffer(memory.buffer, deskPlace, desk, 0, deskSize)
        let pass, used = 0
        const timed = () => {
            if (!stamps || used === mostStamps) return {}
            used += 2
            return {timestampWrites: {querySet: stamps, beginningOfPassWriteIndex: used - 2, endOfPassWriteIndex: used - 1}}
        }
        const finish = () => { pass?.end(); pass = null }
        for (const step of work.steps) {
            if (step.solids) {
                finish()
                const drawn = encoder.beginRenderPass({
                    ...timed(),
                    colorAttachments: [{view: marks.createView(), clearValue: [0, 0, 0, 0], loadOp: 'clear', storeOp: 'store'}],
                    depthStencilAttachment: {view: depths.createView(), depthClearValue: 0, depthLoadOp: 'clear', depthStoreOp: 'discard'}
                })
                drawn.setBindGroup(0, drawing, [step.view])
                for (const filtered of [0, 1]) {
                    drawn.setPipeline(drawings[filtered])
                    step.solids.forEach(([opaque, count], part) => {
                        const [first, length] = filtered ? [opaque, count - opaque] : [0, opaque]
                        if (count && length) drawn.draw(3 * length, 1, 3 * first, part)
                    })
                }
                drawn.end()
                continue
            }
            if (step.counted) {
                finish()
                encoder.copyBufferToBuffer(desk, deskGroups, groups, 0, 12)
            }
            pass ??= encoder.beginComputePass(timed())
            pass.setPipeline(pipelines[step.kernel])
            pass.setBindGroup(0, compute, [step.view, step.task, step.passes])
            if (step.counted) pass.dispatchWorkgroupsIndirect(groups, 0)
            else pass.dispatchWorkgroups(...step.groups)
        }
        finish()
        encoder.copyBufferToBuffer(desk, 0, memory.buffer, deskPlace, deskSize)
        const picture = work.picture, staging = stagingOf(header + (picture?.size ?? 0))
        encoder.copyBufferToBuffer(desk, deskBalance, staging, 0, 16)
        if (used) {
            encoder.resolveQuerySet(stamps, 0, used, stamped, 0)
            encoder.copyBufferToBuffer(stamped, 0, staging, 16, 8 * used)
        }
        if (picture) encoder.copyBufferToBuffer(memory.buffer, memory.place(picture.address), staging, header, picture.size)
        queue.submit([encoder.finish()])
        return {address, picture, staging, used}
    }
    const receive = async (flight, {address, picture, staging, used}, started) => {
        try { await staging.mapAsync(GPUMapMode.READ, 0, header + (picture?.size ?? 0)) } catch { return }
        const front = staging.getMappedRange(0, header), times = [...new BigUint64Array(front, 16, used)].map(Number)
        balances.set(address + deskBalance, new Uint32Array(front, 0, 4).slice())
        const measured = (Math.max(...times) - Math.min(...times)) / 1e9
        flight.seconds = measured > 0 ? measured : (performance.now() - started) / 1000
        if (picture && readable.has(picture.address)) {
            forget(picture.address)
            pictures.set(picture.address, {staging, words: new Uint32Array(staging.getMappedRange(header, picture.size))})
        } else settle(staging)
        wake()
    }

    const showTextures = async pack => {
        const images = readTextures(pack)
        device.pushErrorScope('validation')
        device.pushErrorScope('out-of-memory')
        const textures = images.map(({format, size, levels, start}) => {
            const texture = device.createTexture({size, format, mipLevelCount: levels, usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST})
            const [width, height, layers] = size
            for (let mipLevel = 0, offset = start; mipLevel < levels; mipLevel++) {
                const across = Math.max(width >> mipLevel, 1), down = Math.max(height >> mipLevel, 1)
                queue.writeTexture({texture, mipLevel}, pack, {offset, bytesPerRow: 4 * across, rowsPerImage: down}, [across, down, layers])
                offset += 4 * across * down * layers
            }
            return texture
        })
        const errors = await Promise.all([device.popErrorScope(), device.popErrorScope()])
        if (!state || errors.some(Boolean)) {
            textures.forEach(texture => texture.destroy())
            return false
        }
        [scans, skies] = textures.map(texture => texture.createView({dimension: '2d-array'}))
        state |= textured
        return true
    }

    const calls = {
        gpu_state: () => state,
        gpu_room: () => state && memory.room(),
        gpu_reserve: (size, reads) => {
            if (!state) return 0
            const at = memory.reserve(size)
            if (!at) return 0
            if (reads) readable.add(at)
            stores.set(++next, at)
            return next
        },
        gpu_address: handle => stores.get(handle),
        gpu_release: handle => {
            if (open?.id === handle) {
                open.released.forEach(free)
                open = null
            } else if (open?.steps.length) open.released.push(handle)
            else if (!flights.delete(handle)) free(handle)
        },
        gpu_write_rows: (contents, at, length) => {
            contents >>>= 0
            writeAt(16)(contents, at, length)
            if (memory.blocks.has(contents)) rows.set(contents, new Float32Array(buffer(), Number(at), 4 * Number(length)).slice())
        },
        gpu_write_words: (contents, at, length) => writeAt(4)(contents >>> 0, at, length),
        gpu_write_bytes: (contents, at, length) => writeAt(1)(contents >>> 0, at, length),
        gpu_read: (contents, at, length) => {
            contents >>>= 0
            const words = balances.get(contents) ?? pictures.get(contents)?.words
            if (words?.length) new Uint32Array(buffer(), Number(at), Number(length)).set(words.subarray(0, Number(length)))
        },
        gpu_begin: () => {
            if (!state) return 0
            memory.trim()
            trees.trim()
            open = {id: ++next, steps: [], uniforms: [], used: 0, structures: [0, 0], viewAt: -1, passesAt: 0, released: []}
            return next
        },
        gpu_build: (store, count, moves, before) => {
            const corners = rows.get(stores.get(store))
            if (!corners) return 0
            const earlier = structures.get(before)
            if (earlier) refitTree(earlier.tree, corners)
            const structure = earlier ?? {tree: buildTree(corners, count)}
            if (!place(structure, corners)) return 0
            if (!moves) structure.tree = null
            if (earlier) return before
            next++
            structures.set(next, structure)
            return next
        },
        gpu_reserve_marks: (width, height) => {
            reserveMarks(width, height)
            return true
        },
        gpu_rasterize: (at, length, ...counts) => {
            const view = push(copied(at, length), viewSlot, tableWords)
            open.steps.push({solids: [counts.slice(0, 2), counts.slice(2)], view})
        },
        gpu_bind: (index, handle) => {
            open.structures[index - 2] = handle
            open.viewAt = -1
        },
        gpu_give: (index, at, length) => {
            const words = copied(at, length)
            if (index === 0) { open.view = words; open.viewAt = -1 }
            else if (index === 1) open.task = words
            else open.passesAt = push(words, 768)
        },
        gpu_run: (kernel, width, height) => {
            const [across, down] = lines.has(kernel) ? [64, 1] : strips.has(kernel) ? [32, 2] : [8, 8]
            open.steps.push({kernel, view: viewed(), task: task(width, height), passes: open.passesAt, groups: [Math.ceil(width / across), Math.ceil(height / down)]})
            const address = open.task[10], shown = kernel === develop ? (open.task[2] & 255) !== 2 : kernel !== average || open.task[1] !== 0
            if (readable.has(address) && shown) open.picture = {address, size: 4 * width * height}
        },
        gpu_run_counted: kernel => open.steps.push({kernel, view: viewed(), task: task(0xffffffff, 1), passes: open.passesAt, counted: true}),
        gpu_submit: () => {
            const work = open, flight = {}, started = performance.now()
            open = null
            flights.set(work.id, flight)
            if (!state) flight.seconds = -2
            else receive(flight, encode(work), started)
            work.released.forEach(free)
            rows.clear()
        },
        gpu_outcome: id => {
            const {seconds = -1} = flights.get(id) ?? {seconds: -2}
            if (seconds !== -1) flights.delete(id)
            return seconds
        }
    }
    return {calls, showTextures}
}
