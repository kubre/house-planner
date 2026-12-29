const received = async place => {
    const response = await fetch(place)
    return response.headers.get('content-type') === 'application/wasm' ? WebAssembly.compileStreaming(response) : WebAssembly.compile(await response.arrayBuffer())
}
const places = document.currentScript.dataset
const module = received(places.program)
