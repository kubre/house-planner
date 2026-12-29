const received = async place => {
    const response = await fetch(place)
    return response.headers.get('content-type') === 'application/wasm' ? WebAssembly.compileStreaming(response) : WebAssembly.compile(await response.arrayBuffer())
}
const places = document.currentScript.dataset
const module = received(places.program)

document.body.append(document.getElementById('download-menu').content)
const downloads = document.getElementById('downloads')
const downloadDialog = document.getElementById('packages')
document.getElementById('get-app').onclick = () => downloadDialog.showModal()
downloadDialog.querySelector('button').onclick = () => downloadDialog.close()
downloadDialog.onclick = event => { if (event.target === downloadDialog) downloadDialog.close() }
downloads.onkeydown = downloads.onpaste = event => event.stopPropagation()
downloadDialog.onclose = () => document.getElementById('ui').focus()

const recommendedPlatform = () => {
    const device = navigator.userAgent + ' ' + navigator.platform
    if (/Android/i.test(device)) return 'android'
    if (/iPhone|iPad|iPod|CrOS/i.test(device)) return
    if (/Windows|Win32/i.test(device)) return 'windows'
    if (/Mac/i.test(device) && navigator.maxTouchPoints < 2) return 'mac'
    if (/Linux/i.test(device) && /x86_64|amd64/i.test(device)) return 'linux'
}
const recommended = document.getElementById(recommendedPlatform())
if (recommended) {
    recommended.classList.add('recommended')
    const badge = document.createElement('span')
    badge.textContent = 'Recommended'
    recommended.querySelector('small').before(badge)
}
