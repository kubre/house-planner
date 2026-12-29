const gpuCalls = ['state', 'room', 'reserve', 'address', 'release', 'write_rows', 'write_words', 'write_bytes', 'read', 'mapped', 'present', 'begin', 'build', 'reserve_marks', 'rasterize', 'bind', 'give', 'run', 'run_counted', 'submit', 'outcome']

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
    const binsPerAxis = 8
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
    const bins = new Float64Array(8 * binsPerAxis), costs = new Float64Array(binsPerAxis)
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
    const faces = new Uint32Array(count)
    let waiting = 1, nodes = 1, placed = 0
    while (waiting) {
        waiting--
        const node = ranges[4 * waiting], start = ranges[4 * waiting + 1], end = ranges[4 * waiting + 2], depth = ranges[4 * waiting + 3]
        const span = 6 * waiting, x = spans[span + 3] - spans[span], y = spans[span + 4] - spans[span + 1], z = spans[span + 5] - spans[span + 2]
        const axis = x >= y && x >= z ? 0 : y >= z ? 1 : 2, low = spans[span + axis], wide = axis === 0 ? x : axis === 1 ? y : z
        const length = end - start, at = 8 * node
        const scale = wide > 0 ? binsPerAxis * 0.99999 / wide : 0
        const balanced = !scale || depth + 32 - Math.clz32(length) >= 30
        const binned = length > 12 && !balanced
        let chosen = binsPerAxis / 2
        let a = Infinity, b = Infinity, c = Infinity, d = -Infinity, e = -Infinity, f = -Infinity
        if (!binned) {
            for (let i = start; i < end; i++) {
                const from = 6 * order[i]
                a = Math.min(a, boxes[from]); b = Math.min(b, boxes[from + 1]); c = Math.min(c, boxes[from + 2])
                d = Math.max(d, boxes[from + 3]); e = Math.max(e, boxes[from + 4]); f = Math.max(f, boxes[from + 5])
            }
        } else {
            for (let at = 0; at < 8 * binsPerAxis; at += 8) {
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
            let triangles = 0
            for (let bin = binsPerAxis - 1; bin >= 0; bin--) {
                const at = 8 * bin
                if (bins[at + 6]) {
                    a = Math.min(a, bins[at]); b = Math.min(b, bins[at + 1]); c = Math.min(c, bins[at + 2])
                    d = Math.max(d, bins[at + 3]); e = Math.max(e, bins[at + 4]); f = Math.max(f, bins[at + 5])
                    triangles += bins[at + 6]
                }
                costs[bin] = triangles ? ((d - a) * (e - b) + (e - b) * (f - c) + (f - c) * (d - a)) * triangles : Infinity
            }
        }
        numbers[at] = a; numbers[at + 1] = b; numbers[at + 2] = c
        numbers[at + 4] = d; numbers[at + 5] = e; numbers[at + 6] = f
        if (binned) {
            let best = Infinity, seen = 0
            a = b = c = Infinity
            d = e = f = -Infinity
            for (let bin = 0; bin < binsPerAxis - 1; bin++) {
                const at = 8 * bin
                if (!bins[at + 6]) continue
                a = Math.min(a, bins[at]); b = Math.min(b, bins[at + 1]); c = Math.min(c, bins[at + 2])
                d = Math.max(d, bins[at + 3]); e = Math.max(e, bins[at + 4]); f = Math.max(f, bins[at + 5])
                seen += bins[at + 6]
                const cost = ((d - a) * (e - b) + (e - b) * (f - c) + (f - c) * (d - a)) * seen + costs[bin + 1]
                if (cost < best) { best = cost; chosen = bin + 1 }
            }
        }
        if (length <= 3) {
            words[at + 3] = placed
            for (let i = start; i < end; i++) {
                const item = order[i]
                faces[placed++] = starts[item]
                if (sizes[item] === 2) faces[placed++] = starts[item] + 1
            }
            words[at + 7] = placed - words[at + 3]
            continue
        }
        const left = span, right = left + 6
        let split
        if (balanced) {
            split = start + (length >> 1)
            spans.copyWithin(right, left, left + 6)
        } else {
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
        words[at + 3] = nodes
        const top = 4 * waiting
        ranges[top] = nodes; ranges[top + 1] = start; ranges[top + 2] = split; ranges[top + 3] = depth + 1
        ranges[top + 4] = nodes + 1; ranges[top + 5] = split; ranges[top + 6] = end; ranges[top + 7] = depth + 1
        waiting += 2
        nodes += 2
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

const buildStructure = (buildTree, packTriangles, refitTree) => {
    onmessage = ({data: {handle, corners, count, moves, previous}}) => {
        const tree = previous ?? buildTree(corners, count)
        if (previous) refitTree(tree, corners)
        const triangles = packTriangles(corners, tree.faces)
        const transfers = [tree.nodes.buffer, triangles.buffer]
        if (moves) transfers.push(tree.faces.buffer)
        postMessage({handle, nodes: tree.nodes, triangles, tree: moves ? tree : null}, transfers)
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
    const [mark, side, width, height] = new Uint32Array(pack, 0, 4)
    const count = 7 * side * side
    if (mark !== 0x32545048 || !side || side > 1024 || !height || width < height || width > 4096 ||
        pack.byteLength !== 16 + 4 * (count + 2 * width * height)) throw new Error('Invalid texture pack')
    const scans = new Int8Array(pack, 16, 4 * count)
    const skies = new Uint32Array(pack, 16 + 4 * count)
    let pixel = 0
    for (let i = 0; i < skies.length; i++) {
        pixel = (pixel + skies[i]) >>> 0
        if (pixel >>> 27 > 20) throw new Error('Invalid sky exponent')
        skies[i] = pixel
    }
    return [
        {format: 'rgba8snorm', size: [side, side, 7], pixels: scans},
        {format: 'rgb9e5ufloat', size: [width, height, 2], pixels: skies}
    ]
}

const skyChannel = (pixel, shift) => ((pixel >>> shift) & 511) << (pixel >>> 27)
const skySum = (a, b, c, d, shift) => skyChannel(a, shift) + skyChannel(b, shift) + skyChannel(c, shift) + skyChannel(d, shift)
const skyAverage = (a, b, c, d) => {
    const red = skySum(a, b, c, d, 0), green = skySum(a, b, c, d, 9), blue = skySum(a, b, c, d, 18)
    const top = Math.max(red, green, blue)
    let shift = Math.max(2, 23 - Math.clz32(top)), half = 1 << (shift - 1)
    if ((top + half) >> shift === 512) { shift++; half *= 2 }
    return ((red + half) >> shift) | (((green + half) >> shift) << 9) | (((blue + half) >> shift) << 18) | ((shift - 2) << 27)
}

const halveTexture = (pixels, width, height, layers) => {
    let target = 0
    const sky = pixels instanceof Uint32Array
    for (let layer = 0; layer < layers; layer++) {
        for (let y = 0; y < Math.max(1, height >> 1); y++) {
            const row = (layer * height + y * 2) * width
            for (let x = 0; x < width >> 1; x++) {
                const a = row + 2 * x, b = height === 1 ? a : a + width
                if (sky) {
                    pixels[target++] = skyAverage(pixels[a], pixels[a + 1], pixels[b], pixels[b + 1])
                } else {
                    for (let k = 0; k < 4; k++) {
                        const sum = pixels[4 * a + k] + pixels[4 * a + 4 + k] + pixels[4 * b + k] + pixels[4 * b + 4 + k]
                        pixels[target++] = (sum + 1 + ((sum >> 2) & 1)) >> 2
                    }
                }
            }
        }
    }
}

const shadowSize = 2048
const sunProjection = (still, moving, sun, plot) => {
    const [x, y, z] = sun
    const length = Math.hypot(x, y)
    const across = length ? [-y / length, x / length, 0] : [1, 0, 0]
    const up = [-z * across[1], z * across[0], length]
    const center = [], radius = []
    for (let i = 0; i < 3; i++) {
        const margin = i === 2 ? Infinity : 9
        const low = Math.max(-margin, Math.min(still[i], moving?.[i] ?? Infinity))
        const high = Math.min(i === 2 ? Infinity : plot[i] + margin, Math.max(still[i + 4], moving?.[i + 4] ?? -Infinity))
        center.push((high + low) / 2)
        radius.push((high - low) / 2)
    }
    const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
    const extent = axis => dot(axis.map(Math.abs), radius) + 0.25
    const row = (axis, scale, offset = 0) => [...axis.map(value => value * scale), offset - dot(axis, center) * scale]
    const width = extent(across), height = extent(up)
    return new Float32Array([...row(across, 1 / width), ...row(up, 1 / height), ...row(sun, -0.5 / extent(sun), 0.5), 2 * Math.max(width, height) / shadowSize])
}

const startGraphics = (device, buffer, wake) => {
    const canvas = document.getElementById('gpu'), context = device && canvas.getContext('webgpu')
    if (!context) return {calls: Object.fromEntries(gpuCalls.map(name => ['gpu_' + name, () => 0]))}
    const possible = 1, ready = 2, complete = 4, textured = 8
    const viewSlot = 768, taskSlot = 256, deskSize = 576, deskWord = 118, tableWords = [...Array(28).keys(), 29, 30].map(k => 80 + 2 * k), taskWords = [8, 10], structureWord = 148, deskGroups = 532, deskBalance = 544, header = 512, mostStamps = 62
    const names = ['bake', 'expose', 'exposeLive', 'findEdges', 'countEdges', 'refineEdges', 'gatherLight', 'settle', 'smoothLight', 'keep', 'sampleLight', 'sampleLight', 'balanceLight', 'sortLight', 'exposeLight', 'compose', 'compose', 'findGlow', 'blurGlow', 'develop', 'resolve', 'findContact', 'findHaze', 'blurHaze', 'drawDust', 'findFocus', 'blurFocus', 'average', 'rasterMove', 'filterProbes', 'meterMove', 'reflectMove']
    const rays = new Set([0, 1, 2, 5, 6, 22, 24, 28, 29, 30, 31]), live = new Set([2, 5, 6, 11, 16]), still = new Set([1, 7, 10, 15])
    const lines = new Set([0, 4, 5, 10, 11, 12, 13, 14, 24, 25, 29]), strips = new Set([15, 16, 19, 20, 27])
    const exposeLive = 2, rasterMove = 28, reflectMove = 31, develop = 19, average = 27, flagsWord = 27, overhead = 16
    const {queue} = device
    const format = navigator.gpu.getPreferredCanvasFormat()
    context.configure({device, format, alphaMode: 'opaque'})
    let state = possible

    const fail = message => {
        if (!state) return
        console.error(message)
        state = 0
        canvas.hidden = true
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
        ...[9, 10].map(binding => ({binding, visibility: visible, sampler: {}})),
        ...[11, 12].map(binding => ({binding, visibility: visible, texture: {sampleType: 'depth'}})),
        {binding: 13, visibility: visible, sampler: {type: 'comparison'}},
        {binding: 14, visibility: visible, buffer: {type: 'uniform'}},
        {binding: 15, visibility: visible, texture: {sampleType: 'uint'}}
    ]})
    const drawn = GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT
    const drawingLayout = device.createBindGroupLayout({entries: [
        {binding: 0, visibility: drawn, buffer: {type: 'uniform', hasDynamicOffset: true}},
        {binding: 1, visibility: drawn, buffer: {type: 'read-only-storage'}},
        {binding: 14, visibility: GPUShaderStage.VERTEX, buffer: {type: 'uniform'}}
    ]})
    const layoutOf = layout => device.createPipelineLayout({bindGroupLayouts: [layout]})
    const modules = Object.fromEntries(Object.entries(shaders).map(([name, code]) => [name, device.createShaderModule({label: name, code})]))
    const display = device.createBuffer({size: 80, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST})
    let presentation
    const compileDisplay = async () => {
        const module = modules.display
        presentation = await device.createRenderPipelineAsync({
            layout: 'auto', vertex: {module, entryPoint: 'corner'},
            fragment: {module, entryPoint: 'show', targets: [{format}]}
        })
    }
    const pipelines = [], drawings = [], movingDrawings = []
    const compile = async kernel => {
        const module = modules[rays.has(kernel) ? 'rays' : 'film'], constants = {live: live.has(kernel), marked: kernel === 2}
        if (rays.has(kernel)) constants.movingSurface = kernel === rasterMove || kernel === reflectMove
        pipelines[kernel] = await device.createComputePipelineAsync({label: names[kernel], layout: computeLayouts, compute: {module, entryPoint: names[kernel], constants}})
    }
    const compileDrawing = async (index, movingView = false) => {
        const module = modules.marks, constants = {filtered: index !== 0, panes: index === 2, movingView}
        const targets = movingView ? [0, 1].map(i => ({format: 'r32uint', writeMask: (i === 1) === constants.panes ? GPUColorWrite.RED : 0})) : [{format: 'r32uint'}]
        const list = movingView ? movingDrawings : drawings
        list[index] = await device.createRenderPipelineAsync({
            layout: layoutOf(drawingLayout), vertex: {module, entryPoint: 'placeCorner', constants},
            fragment: {module, entryPoint: movingView ? 'coverMoving' : 'cover', constants, targets},
            depthStencil: {format: 'depth32float', depthWriteEnabled: !constants.panes, depthCompare: movingView ? 'greater-equal' : 'greater'}
        })
    }
    let shadowPipeline
    const compileShadow = async () => {
        shadowPipeline = await device.createRenderPipelineAsync({
            label: 'sunShadow', layout: layoutOf(drawingLayout), vertex: {module: modules.marks, entryPoint: 'shadowCorner'},
            depthStencil: {format: 'depth32float', depthWriteEnabled: true, depthCompare: 'less', depthBias: 2, depthBiasSlopeScale: 1}
        })
    }
    const computeLayouts = layoutOf(computeLayout)
    const kernels = [...names.keys()]
    Promise.all([...kernels.filter(kernel => !still.has(kernel)).map(compile), compileDrawing(0), compileDrawing(1), ...[0, 1, 2].map(index => compileDrawing(index, true)), compileShadow(), compileDisplay()]).then(() => {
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
    const attachments = GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING
    const shadow = device.createTexture({size: [shadowSize, shadowSize], format: 'depth32float', usage: attachments}).createView()
    const compare = device.createSampler({compare: 'less-equal', minFilter: 'linear', magFilter: 'linear'})
    const projection = device.createBuffer({size: 64, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST})
    let marks, depths, panes, cachedSun, bound = []

    const structures = new Map(), stores = new Map(), readable = new Set(), rows = new Map(), flights = new Map(), pictures = new Map(), balances = new Map(), spare = []
    let next = 1, open
    const source = new Blob([`(${buildStructure})(${buildTree}, ${packTriangles}, ${refitTree})`], {type: 'text/javascript'})
    const url = URL.createObjectURL(source)
    const builder = new Worker(url)
    URL.revokeObjectURL(url)
    builder.onerror = event => fail(event.message)
    builder.onmessage = ({data: {handle, nodes, triangles, tree}}) => {
        const structure = structures.get(handle)
        if (!structure || !state) return
        structure.address ??= trees.reserve(nodes.byteLength + triangles.byteLength)
        if (structure.address) {
            structure.split = nodes.byteLength
            structure.tree = tree
            structure.bounds = new Float32Array(nodes.buffer, nodes.byteOffset, 7).slice()
            if (cachedSun?.still === handle || cachedSun?.moving === handle) cachedSun = null
            const at = trees.place(structure.address)
            queue.writeBuffer(trees.buffer, at, nodes)
            queue.writeBuffer(trees.buffer, at + structure.split, triangles)
        }
        structure.pending.resolve(Boolean(structure.address))
        structure.pending = null
    }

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
        structure.pending?.resolve(false)
        trees.release(structure.address)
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
        const resources = [sized(uniforms, 608), sized(uniforms, 64), sized(uniforms, 768), {buffer: memory.buffer}, {buffer: trees.buffer}, {buffer: desk}, marks.createView(), scans, skies, repeated, heavens, depths.createView(), shadow, compare, {buffer: projection}, panes.createView()]
        const entries = list => list.map((resource, binding) => ({binding, resource}))
        bound = {
            parts, compute: device.createBindGroup({layout: computeLayout, entries: entries(resources)}),
            drawing: device.createBindGroup({layout: drawingLayout, entries: [...entries([resources[0], resources[3]]), {binding: 14, resource: {buffer: projection}}]})
        }
        return bound
    }
    const reserveMarks = (width, height) => {
        if (marks?.width === width && marks.height === height) return
        marks?.destroy()
        depths?.destroy()
        panes?.destroy()
        const texture = format => device.createTexture({size: [width, height], format, usage: attachments})
        marks = texture('r32uint')
        depths = texture('depth32float')
        panes = texture('r32uint')
    }
    const needsShadow = work => {
        const view = work.view, flags = view[27] & (8 | 16 | 32 | 64 | 128)
        if (!(flags & 32)) return false
        const [still, moving] = work.structures
        if (cachedSun && cachedSun.still === still && cachedSun.moving === moving && cachedSun.flags === flags &&
            cachedSun.x === view[24] && cachedSun.y === view[25] && cachedSun.z === view[26]) return false
        const sun = new Float32Array(view.buffer, 24 * 4, 3)
        const plot = new Float32Array(view.buffer, 146 * 4, 2)
        queue.writeBuffer(projection, 0, sunProjection(structures.get(still).bounds, structures.get(moving)?.bounds, sun, plot))
        cachedSun = {still, moving, flags, x: view[24], y: view[25], z: view[26]}
        return true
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
    let animation = 0, lastRaster
    const stopBlend = () => {
        if (animation) cancelAnimationFrame(animation)
        animation = 0
    }
    const encode = work => {
        stopBlend()
        if (work.steps[0]?.solids) reserveMarks(work.view[10], work.view[11])
        else if (!marks) reserveMarks(1, 1)
        upload(work)
        const {compute, drawing} = groupsOf(), encoder = device.createCommandEncoder(), address = work.view[deskWord], deskPlace = memory.place(address)
        encoder.copyBufferToBuffer(memory.buffer, deskPlace, desk, 0, deskSize)
        let pass, used = 0
        const timed = () => {
            if (work.live || !stamps || used === mostStamps) return {}
            used += 2
            return {timestampWrites: {querySet: stamps, beginningOfPassWriteIndex: used - 2, endOfPassWriteIndex: used - 1}}
        }
        const finish = () => { pass?.end(); pass = null }
        for (const step of work.steps) {
            if (step.solids) {
                finish()
                const moving = work.view[60] === 1
                if (moving && needsShadow(work)) {
                    const shade = encoder.beginRenderPass({
                        ...timed(), colorAttachments: [],
                        depthStencilAttachment: {view: shadow, depthClearValue: 1, depthLoadOp: 'clear', depthStoreOp: 'store'}
                    })
                    shade.setPipeline(shadowPipeline)
                    shade.setBindGroup(0, drawing, [step.view])
                    step.solids.forEach(([, count], part) => { if (count) shade.draw(3 * count, 1, 0, part) })
                    shade.end()
                }
                const colors = moving ? [marks, panes] : [marks]
                const drawn = encoder.beginRenderPass({
                    ...timed(),
                    colorAttachments: colors.map(texture => ({view: texture.createView(), loadOp: 'clear', storeOp: 'store'})),
                    depthStencilAttachment: {view: depths.createView(), depthClearValue: 0, depthLoadOp: 'clear', depthStoreOp: moving ? 'store' : 'discard'}
                })
                drawn.setBindGroup(0, drawing, [step.view])
                const list = moving ? movingDrawings : drawings
                for (let index = 0; index < list.length; index++) {
                    drawn.setPipeline(list[index])
                    step.solids.forEach(([opaque, count], part) => {
                        const first = index ? opaque : 0, length = index ? count - opaque : opaque
                        if (length) drawn.draw(3 * length, 1, 3 * first, part)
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
            if (step.kernel === rasterMove) {
                pass.setPipeline(pipelines[reflectMove])
                pass.dispatchWorkgroups(Math.ceil(step.groups[0] / 2), Math.ceil(step.groups[1] / 2))
            }
        }
        finish()
        if (work.steps.length === 2 && work.steps[1].kernel === rasterMove && !work.picture) {
            queue.submit([encoder.finish()])
            return null
        }
        encoder.copyBufferToBuffer(desk, 0, memory.buffer, deskPlace, deskSize)
        const picture = work.picture, prefix = used ? header : 16
        const size = prefix + (picture?.size ?? 0), staging = stagingOf(size)
        encoder.copyBufferToBuffer(desk, deskBalance, staging, 0, 16)
        if (used) {
            encoder.resolveQuerySet(stamps, 0, used, stamped, 0)
            encoder.copyBufferToBuffer(stamped, 0, staging, 16, 8 * used)
        }
        if (picture) encoder.copyBufferToBuffer(memory.buffer, memory.place(picture.address), staging, prefix, picture.size)
        queue.submit([encoder.finish()])
        return {address, picture, staging, used, size, prefix}
    }
    const receive = async (flight, {address, picture, staging, used, size, prefix}, started) => {
        try { await staging.mapAsync(GPUMapMode.READ, 0, size) } catch (error) { return fail(error.message) }
        const front = staging.getMappedRange(0, prefix)
        balances.set(address + deskBalance, new Uint32Array(front, 0, 4).slice())
        let measured = 0
        if (used) {
            const times = new BigUint64Array(front, 16, used)
            measured = Number(times[used - 1] - times[0]) / 1e9
        }
        flight.seconds = measured > 0 ? measured : (performance.now() - started) / 1000
        if (picture && readable.has(picture.address)) {
            forget(picture.address)
            pictures.set(picture.address, {staging, words: new Uint32Array(staging.getMappedRange(prefix, picture.size))})
        } else settle(staging)
        wake()
    }

    const submit = (work, flight, built) => {
        if (!state || !built || !flights.has(work.id)) flight.seconds = -2
        else {
            const started = performance.now()
            const readback = encode(work)
            if (readback) receive(flight, readback, started)
            else {
                flight.seconds = 0
                queueMicrotask(wake)
            }
        }
        work.released.forEach(free)
    }
    const draw = (group, x, y, width, height) => {
        const encoder = device.createCommandEncoder()
        const pass = encoder.beginRenderPass({colorAttachments: [{
            view: context.getCurrentTexture().createView(), loadOp: 'clear', storeOp: 'store', clearValue: [0, 0, 0, 1]
        }]})
        pass.setViewport(x, y, width, height, 0, 1)
        pass.setPipeline(presentation)
        pass.setBindGroup(0, group)
        pass.draw(3)
        pass.end()
        queue.submit([encoder.finish()])
        if (canvas.hidden) canvas.hidden = false
    }

    let mapped = 0
    const present = (contents, x, y, width, height, at, length) => {
        const address = contents >>> 0
        mapped = width ? 0 : address
        const block = memory.blocks.get(address)
        if (!state || !width || !block) {
            stopBlend()
            lastRaster = null
            if (!canvas.hidden) canvas.hidden = true
            return
        }
        const parameters = new Float32Array(buffer(), Number(at), Number(length))
        const moving = parameters[7] !== 0
        const size = 4 * parameters[0] * parameters[1]
        const matches = lastRaster && lastRaster.columns === parameters[0] && lastRaster.rows === parameters[1] &&
            lastRaster.x === x && lastRaster.y === y && lastRaster.width === width && lastRaster.height === height
        if (moving && matches && lastRaster.block === block) return
        const previous = !moving && matches && memory.blocks.get(lastRaster.address) === lastRaster.block ? lastRaster.block : null
        if (animation) {
            if (!moving) return
            stopBlend()
        }
        lastRaster = moving ? {address, block, x, y, width, height, columns: parameters[0], rows: parameters[1]} : null
        const source = ({at}) => ({buffer: memory.buffer, offset: at, size})
        const group = device.createBindGroup({layout: presentation.getBindGroupLayout(0), entries: [
            {binding: 0, resource: {buffer: display}},
            {binding: 1, resource: source(block)},
            {binding: 2, resource: source(previous ?? block)}
        ]})
        queue.writeBuffer(display, 0, parameters)
        if (!previous) return draw(group, x, y, width, height)
        const start = performance.now(), blend = new Float32Array(1)
        const fade = now => {
            blend[0] = Math.max(0, 1 - (now - start) / 250)
            queue.writeBuffer(display, 44, blend)
            draw(group, x, y, width, height)
            animation = blend[0] > 0 ? requestAnimationFrame(fade) : 0
        }
        animation = requestAnimationFrame(fade)
    }

    const showTextures = async pack => {
        const images = readTextures(pack)
        device.pushErrorScope('validation')
        device.pushErrorScope('out-of-memory')
        const textures = images.map(({format, size, pixels}) => {
            const levels = 32 - Math.clz32(size[0])
            const texture = device.createTexture({size, format, mipLevelCount: levels, usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST})
            const [width, height, layers] = size
            for (let mipLevel = 0; mipLevel < levels; mipLevel++) {
                const across = Math.max(width >> mipLevel, 1), down = Math.max(height >> mipLevel, 1)
                queue.writeTexture({texture, mipLevel}, pixels, {bytesPerRow: 4 * across, rowsPerImage: down}, [across, down, layers])
                if (mipLevel + 1 < levels) halveTexture(pixels, across, down, layers)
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
        gpu_present: present,
        gpu_mapped: contents => mapped === (contents >>> 0) && pictures.has(mapped),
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
            const handle = before || ++next
            const structure = structures.get(handle) ?? {}
            const previous = structure.tree
            structure.pending = Promise.withResolvers()
            structures.set(handle, structure)
            const job = {handle, corners, count, moves, previous}
            if (moves) {
                const transfers = [corners.buffer]
                if (previous) transfers.push(previous.nodes.buffer, previous.faces.buffer)
                builder.postMessage(job, transfers)
            } else open.fixed = job
            return handle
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
            if (kernel === exposeLive || kernel === rasterMove) open.live = true
            if (!readable.has(address) || !shown) return
            if (open.live && !(open.view[flagsWord] & overhead)) forget(address)
            else open.picture = {address, size: 4 * width * height}
        },
        gpu_run_counted: kernel => open.steps.push({kernel, view: viewed(), task: task(0xffffffff, 1), passes: open.passesAt, counted: true}),
        gpu_submit: () => {
            const work = open, flight = {}
            open = null
            rows.clear()
            flights.set(work.id, flight)
            if (work.fixed) builder.postMessage(work.fixed, [work.fixed.corners.buffer])
            const fixed = structures.get(work.structures[0])?.pending
            const moving = structures.get(work.structures[1])?.pending
            if (fixed || moving) {
                Promise.all([fixed?.promise, moving?.promise]).then(results => {
                    submit(work, flight, !results.includes(false))
                    if (flight.seconds === -2) wake()
                }).catch(error => fail(error.message))
            } else submit(work, flight, true)
        },
        gpu_outcome: id => {
            const {seconds = -1} = flights.get(id) ?? {seconds: -2}
            if (seconds !== -1) flights.delete(id)
            return seconds
        }
    }
    return {calls, showTextures}
}
