const note = document.getElementById('status')
requestGpu().then(async device => {
    let packs
    await openWindow(module, 'house-planner:/plans/', (buffer, wake) => {
        const graphics = startGraphics(device, buffer, wake)
        packs = createPacks(places, graphics.showTextures, buffer, wake)
        return {...startHelpers(module)(buffer, wake), ...graphics.calls, ...packs.calls}
    })
    note.remove()
    packs.load()
}).catch(() => { note.textContent = 'Could not open House Planner Sim. Reload the page in a current browser.' })
