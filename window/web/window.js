const openWindow = async (module, storagePrefix, additions = () => ({})) => {
    const canvas = document.getElementById('ui'), gpu = document.getElementById('gpu')
    const context = canvas.getContext('2d', {alpha: true})
    const chooser = Object.assign(document.createElement('input'), {type: 'file', hidden: true})
    document.body.append(chooser)
    const events = [], parts = []
    const pending = new Map()
    let blood, page, running = false, frame = 0, timer = 0, audio, image

    const memory = (at, length) => new Uint8Array(blood.memory.buffer, Number(at), Number(length))
    const text = (at, length) => new TextDecoder('utf-8', {fatal: true}).decode(memory(at, length))
    const turn = drawing => {
        if (running || page === undefined) return
        running = true
        do blood.turn(page, drawing); while (events.length)
        running = false
    }
    const flush = () => {
        pending.forEach(([kind, event, ...numbers]) => events.push([kind, [...point(event), ...numbers]]))
        pending.clear()
    }
    const requestFrame = () => { frame ||= requestAnimationFrame(() => { frame = 0; flush(); turn(true) }) }
    const postpone = (key, kind, event, ...numbers) => { pending.set(key, [kind, event, ...numbers]); requestFrame() }
    const post = (kind, numbers, ...bytes) => { flush(); events.push([kind, numbers, ...bytes]); turn(false) }
    const send = (kind, ...numbers) => post(kind, numbers)
    const sendText = (kind, value) => { const bytes = new TextEncoder().encode(value); post(kind, [bytes.length], bytes) }
    const wake = () => { events.push([18, []]); turn(false) }

    const stores = name => name.endsWith('.session') ? sessionStorage : localStorage
    const known = new Map()
    const attempt = (work, otherwise) => { try { return work() } catch { return otherwise } }
    const change = (name, value) => attempt(() => {
        const store = stores(name), key = storagePrefix + name
        if (store === localStorage && store.getItem(key) !== (known.get(name) ?? null)) return false
        value === null ? store.removeItem(key) : store.setItem(key, value)
        known.set(name, value)
        return true
    }, false)

    const cursors = ['default', 'pointer', 'text', 'move', 'crosshair', 'ew-resize', 'ns-resize', 'nesw-resize', 'nwse-resize']
    const env = {
        window_next_event: at => {
            const event = events.shift()
            if (!event) return 0
            new Float64Array(blood.memory.buffer, Number(at), 8).set(event[1])
            parts.push(...event.slice(2))
            return event[0]
        },
        window_take_bytes: (at, length) => memory(at, length).set(parts.shift()),
        window_now: () => performance.now() / 1000,
        window_wall: () => Date.now() / 1000,
        window_zone: seconds => -60 * new Date(1000 * seconds).getTimezoneOffset(),
        window_show: (at, count, x, y, width, height) => {
            const {buffer} = blood.memory
            if (image?.data.buffer !== buffer || image.data.byteOffset !== Number(at) || image.width !== canvas.width || image.height !== canvas.height)
                image = new ImageData(new Uint8ClampedArray(buffer, Number(at), 4 * Number(count)), canvas.width, canvas.height)
            context.putImageData(image, 0, 0, x, y, width, height)
        },
        window_resize: (width, height) => {
            if (canvas.width === width && canvas.height === height) return
            Object.assign(canvas, {width, height})
            Object.assign(gpu, {width, height})
        },
        window_request_frame: requestFrame,
        window_wake_at: time => { clearTimeout(timer); timer = setTimeout(turn, 1000 * time - performance.now(), false) },
        window_set_title: (at, length) => { document.title = text(at, length) },
        window_set_bar: color => {
            const shade = '#' + color.toString(16).padStart(6, '0')
            document.body.style.background = shade
            document.querySelectorAll('meta[name=theme-color]').forEach(meta => { meta.content = shade })
        },
        window_set_cursor: shape => { canvas.style.cursor = cursors[shape] },
        window_copy: (at, length) => { navigator.clipboard?.writeText(text(at, length)).catch(() => {}) },
        window_open_file: (at, length) => { chooser.accept = '.' + text(at, length); chooser.value = ''; chooser.click() },
        window_download: (nameAt, nameLength, at, length) => attempt(() => {
            const name = text(nameAt, nameLength)
            const type = {pdf: 'application/pdf', png: 'image/png'}[name.split('.').pop()] ?? 'application/octet-stream'
            const link = Object.assign(document.createElement('a'), {href: URL.createObjectURL(new Blob([memory(at, length)], {type})), download: name})
            link.click()
            setTimeout(() => URL.revokeObjectURL(link.href), 60000)
            return true
        }, false),
        window_play: (rate, at, count) => {
            if (!navigator.userActivation?.hasBeenActive) return
            audio ??= new AudioContext()
            audio.sound?.stop()
            const buffer = audio.createBuffer(1, Number(count), rate)
            buffer.copyToChannel(new Float32Array(blood.memory.buffer, Number(at), Number(count)), 0)
            audio.sound = Object.assign(audio.createBufferSource(), {buffer})
            audio.sound.connect(audio.destination)
            audio.sound.start()
        },
        storage_list: () => attempt(() => {
            const names = [localStorage, sessionStorage].flatMap(store => Object.keys(store)).filter(key => key.startsWith(storagePrefix)).map(key => key.slice(storagePrefix.length)).filter(Boolean)
            const bytes = new TextEncoder().encode(names.join('\n'))
            if (bytes.length) parts.unshift(bytes)
            return bytes.length
        }, 0),
        storage_read: (at, length) => attempt(() => {
            const name = text(at, length), value = stores(name).getItem(storagePrefix + name)
            known.set(name, value)
            if (value === null) return -1
            const bytes = new TextEncoder().encode(value)
            parts.unshift(bytes)
            return bytes.length
        }, -1),
        storage_write: (nameAt, nameLength, at, length) => attempt(() => change(text(nameAt, nameLength), text(at, length)), false),
        storage_remove: (at, length) => change(text(at, length), null),
        ...additions(() => blood.memory.buffer, wake)
    }

    const resize = () => {
        const {width, height} = canvas.getBoundingClientRect()
        if (width && height) send(1, width, height, devicePixelRatio, matchMedia('(pointer: coarse)').matches)
    }
    const point = event => {
        const bounds = canvas.getBoundingClientRect()
        return [(event.clientX - bounds.left) / bounds.width, (event.clientY - bounds.top) / bounds.height]
    }
    const touches = event => event.pointerType === 'touch'
    const fingers = new Set()
    canvas.oncontextmenu = event => event.preventDefault()
    canvas.onpointerdown = event => {
        event.preventDefault()
        canvas.focus()
        canvas.setPointerCapture(event.pointerId)
        if (!touches(event)) return send(4, ...point(event), event.button, clicks(event))
        fingers.add(event.pointerId)
        send(8, ...point(event), event.pointerId, 0)
    }
    canvas.onpointermove = event => {
        if (!touches(event)) postpone('pointer', 2, event)
        else if (fingers.has(event.pointerId)) postpone(event.pointerId, 8, event, event.pointerId, 1)
    }
    const lift = phase => event => {
        if (!touches(event)) send(5, ...point(event), Math.max(0, event.button))
        else if (fingers.delete(event.pointerId)) send(8, ...point(event), event.pointerId, phase)
    }
    canvas.onpointerup = lift(2)
    canvas.onpointercancel = lift(3)
    canvas.onpointerleave = event => { if (!touches(event)) send(3) }
    let last = {time: -1000, count: 0}
    const clicks = event => {
        const near = event.timeStamp - last.time < 500 && event.button === last.button && Math.hypot(event.clientX - last.x, event.clientY - last.y) < 5
        last = {time: event.timeStamp, button: event.button, x: event.clientX, y: event.clientY, count: near ? last.count + 1 : 1}
        return last.count
    }
    canvas.addEventListener('wheel', event => {
        event.preventDefault()
        if (event.ctrlKey) return postpone('pinch', 7, event, (pending.get('pinch')?.[2] ?? 1) * Math.exp(-0.01 * event.deltaY))
        const unit = event.deltaMode === 1 ? 0.38 : 0.018
        const limited = amount => Math.max(-5, Math.min(5, amount))
        const [,, right, up] = pending.get('wheel') ?? [6, event, 0, 0]
        postpone('wheel', 6, event, right + limited(event.deltaX * unit), up + limited(-event.deltaY * unit))
    }, {passive: false})

    const named = {Enter: 0, Escape: 1, Backspace: 2, Delete: 3, Tab: 4, ArrowLeft: 5, ArrowRight: 6, ArrowUp: 7, ArrowDown: 8, PageUp: 9, PageDown: 10, Shift: 11, Control: 12, Meta: 12}
    const marks = {Minus: '-', Equal: '=', Space: ' ', BracketLeft: '[', BracketRight: ']', Backslash: '\\', Semicolon: ';', Quote: "'", Backquote: '`', Comma: ',', Period: '.', Slash: '/'}
    const namedKey = name => name in named ? 0x110000 + named[name] : 0
    const keyCode = event => event.key.length === 1 ? event.key.toLowerCase().codePointAt(0) : namedKey(event.key)
    const position = event => {
        const mark = marks[event.code] ?? /^(?:Key|Digit|Numpad)([A-Z0-9])$/.exec(event.code)?.[1].toLowerCase()
        return mark ? mark.codePointAt(0) : namedKey(event.key) || namedKey(event.code) || 0x11ffff
    }
    const held = new Set()
    const releaseKeys = () => { held.forEach(at => send(10, at)); held.clear() }
    window.onkeydown = event => {
        if (event.key === 'Meta') releaseKeys()
        const command = event.ctrlKey || event.metaKey, key = keyCode(event)
        if (!key || event.altKey || command && event.key.length === 1 && !canvas.dataset.commands?.includes(event.key.toLowerCase())) return
        if (key < 0x11000b) event.preventDefault()
        held.add(position(event))
        send(9, key, position(event), command, event.shiftKey, event.repeat)
        if (!command && event.key.length === 1) sendText(11, event.key)
    }
    window.onkeyup = event => { if (held.delete(position(event))) send(10, position(event)) }
    window.onpaste = event => sendText(12, event.clipboardData.getData('text/plain'))
    window.onfocus = () => send(13, true)
    window.onblur = () => { releaseKeys(); send(13, false) }
    document.onvisibilitychange = () => send(document.hidden ? 14 : 15)
    window.onpagehide = () => send(14)
    window.onresize = resize
    const night = matchMedia('(prefers-color-scheme: dark)')
    night.onchange = () => send(19, night.matches)

    const receive = async (file, dropped) => {
        if (!file) return
        if (file.size > 24 * 1024 * 1024) return send(17)
        const content = await file.arrayBuffer().catch(() => null)
        if (!content) return send(17)
        const bytes = new Uint8Array(content)
        const name = new TextEncoder().encode(file.name)
        post(16, [name.length, bytes.length, dropped], bytes, name)
        canvas.focus()
    }
    chooser.onchange = () => receive(chooser.files[0], false)
    canvas.ondragover = event => event.preventDefault()
    canvas.ondrop = event => { event.preventDefault(); receive(event.dataTransfer.files[0], true) }

    blood = (await WebAssembly.instantiate(await module, {env})).exports
    blood.__wasm_call_ctors?.()
    page = blood.start()
    send(19, night.matches)
    resize()
    canvas.focus()
}
