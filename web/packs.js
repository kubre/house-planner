const createPacks = (places, showTextures, buffer, wake) => {
    let models, textured = false
    const fetched = async (place, compressed = false) => {
        const response = await fetch(place, {priority: 'low'})
        if (!response.ok) throw new Error(`${place} ${response.status}`)
        if (compressed) return new Response(response.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()
        return response.arrayBuffer()
    }
    const loadModels = async () => {
        models = new Uint8Array(await fetched(places.models))
        wake()
    }
    const loadTextures = async () => {
        textured = await showTextures(await fetched(places.textures, true))
        if (textured) wake()
    }
    return {
        load: () => {
            if (places.models) loadModels().catch(() => {})
            if (places.textures && showTextures) loadTextures().catch(() => {})
        },
        calls: {
            pack_models: () => models?.length ?? 0,
            pack_take: (at, length) => {
                new Uint8Array(buffer(), Number(at), Number(length)).set(models)
                models = null
            },
            pack_textures: () => {
                const fresh = textured
                textured = false
                return fresh
            }
        }
    }
}
