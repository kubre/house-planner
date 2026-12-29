const exchange = (buffer, inbox, send) => {
    let held
    const bytes = (at, length) => new Uint8Array(buffer(), Number(at), Number(length))
    const words = (at, length) => new Uint32Array(buffer(), Number(at), Number(length))
    return {
        crew_post: (to, textAt, textLength, dataAt, dataLength) => send(to, {text: bytes(textAt, textLength).slice(), data: words(dataAt, dataLength).slice()}),
        crew_next: at => {
            held = inbox.shift()
            if (!held) return -1
            new Float64Array(buffer(), Number(at), 2).set([held.text.length, held.data.length])
            return held.from
        },
        crew_take: (textAt, textLength, dataAt, dataLength) => {
            bytes(textAt, textLength).set(held.text)
            words(dataAt, dataLength).set(held.data)
        }
    }
}

const helper = exchange => {
    const inbox = [], channel = new MessageChannel()
    let blood, state, queued = false
    const env = {
        ...exchange(() => blood.memory.buffer, inbox, (_, message) => postMessage(message, [message.text.buffer, message.data.buffer])),
        crew_count: () => 0,
        window_now: () => performance.now() / 1000
    }
    const queue = () => {
        if (queued || !blood) return
        queued = true
        channel.port2.postMessage(0)
    }
    channel.port1.onmessage = () => {
        queued = false
        if (blood.help(state)) queue()
    }
    onmessage = async ({data}) => {
        if (!(data instanceof WebAssembly.Module)) inbox.push({...data, from: 0})
        else {
            blood = (await WebAssembly.instantiate(data, {env: new Proxy(env, {get: (known, name) => known[name] ?? (() => 0)})})).exports
            blood.__wasm_call_ctors?.()
            state = blood.start_helper()
        }
        queue()
    }
}

const startHelpers = module => (buffer, wake) => {
    const inbox = []
    let workers
    const start = () => {
        const count = Math.min(8, (navigator.hardwareConcurrency ?? 1) - 1)
        const place = URL.createObjectURL(new Blob([`(${helper})(${exchange})`], {type: 'text/javascript'}))
        return Array.from({length: count}, (_, from) => {
            const worker = new Worker(place)
            worker.onmessage = ({data}) => { inbox.push({...data, from}); wake() }
            module.then(compiled => worker.postMessage(compiled))
            return worker
        })
    }
    return {
        ...exchange(buffer, inbox, (to, message) => to < 0 ? workers.forEach(worker => worker.postMessage(message)) : workers[to].postMessage(message, [message.text.buffer, message.data.buffer])),
        crew_count: () => (workers ??= start()).length
    }
}
