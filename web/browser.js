const planPrefix='house-planner:/plans/'
const planText=path=>FS.readFile(path,{encoding:'utf8'})
let storedDraft=null
Module.restoreFiles=()=>{
    FS.mkdir('/plans')
    try {
        for (let i=0;i<localStorage.length;++i) {
            const key=localStorage.key(i)
            if (!key.startsWith(planPrefix)) continue
            const name=key.slice(planPrefix.length)
            if (!/^(Current|Design-\d+-\d+)\.house$/.test(name)) continue
            const path='/plans/'+name
            const data=localStorage.getItem(key)
            FS.writeFile(path,data)
            if (name==='Current.house') storedDraft=data
            if (name.startsWith('Design-')) {
                const time=Number(name.split('-')[1])*1000
                FS.utime(path,time,time)
            }
        }
        const session=sessionStorage.getItem(planPrefix)
        if (session) {
            sessionStorage.removeItem(planPrefix)
            const {plan,view}=JSON.parse(session)
            if (plan===storedDraft) FS.writeFile('/plans/Preview.session',view)
        }
    } catch {}
}
Module.storeFile=(path,temporary)=>{
    try {
        const key='house-planner:'+path
        const current=key===planPrefix+'Current.house'
        if (localStorage.getItem(key)!==(current?storedDraft:null)) return 0
        const data=planText(temporary)
        localStorage.setItem(key,data)
        if (current) storedDraft=data
        return 1
    } catch {
        return 0
    }
}
Module.download=(name,suffix)=>{
    try {
        const type=suffix==='.pdf'?'application/pdf':suffix==='.house'||suffix==='.dxf'?'application/octet-stream':'image/png'
        const url=URL.createObjectURL(new Blob([FS.readFile('/output')],{type}))
        const link=document.createElement('a')
        link.href=url
        link.download=name+suffix
        document.body.appendChild(link)
        link.click()
        link.remove()
        setTimeout(()=>URL.revokeObjectURL(url),60000)
        return 1
    } catch {
        return 0
    }
}
let audio=null
Module.playSamples=(samples,rate)=>{
    if (!navigator.userActivation?.hasBeenActive) return
    audio??=new AudioContext()
    const buffer=audio.createBuffer(1,samples.length,rate)
    buffer.copyToChannel(samples,0)
    const source=audio.createBufferSource()
    source.buffer=buffer
    source.connect(audio.destination)
    source.start()
}
Module.startPlanner=()=>{
    const canvas=Module.canvas
    const context=canvas.getContext('2d',{alpha:false})
    const fileInput=document.querySelector('input[type=file]')
    const icon=document.querySelector('link[rel=icon]')
    icon.href=URL.createObjectURL(new Blob([FS.readFile('/icon.png')],{type:'image/png'}))
    const cursor=['default','pointer','text','move','crosshair','ew-resize','ns-resize','nesw-resize','nwse-resize']
    const keys=new Set()
    let scaleX=1,scaleY=1,compact=false,pending=0,timer=0
    let primary=null,secondary=null,pinching=false
    Module.present=(address,width,height)=>{
        const data=new Uint8ClampedArray(HEAPU8.buffer,address,width*height*4)
        context.putImageData(new ImageData(data,width,height),0,0)
    }
    Module.pointer=shape=>{
        if (canvas.style.cursor!==cursor[shape]) canvas.style.cursor=cursor[shape]
    }
    const frame=()=>{
        pending=0
        const delay=_updateWorkspace((keys.has('w')||keys.has('ArrowUp'))-(keys.has('s')||keys.has('ArrowDown')),
            keys.has('d')-keys.has('a'),keys.has('ArrowRight')-keys.has('ArrowLeft'))
        if (delay===0) requestDraw()
        if (delay>0) timer=setTimeout(requestDraw,delay)
    }
    const requestDraw=()=>{
        if (pending) return
        clearTimeout(timer)
        pending=requestAnimationFrame(frame)
    }
    const resize=()=>{
        const {width,height}=canvas.getBoundingClientRect()
        if (!width || !height) return
        compact=width<900 || height<640 || matchMedia('(pointer:coarse)').matches
        const landscape=width>height
        const fit=compact?Math.min(1,width/(landscape?620:340),height/(landscape?340:584)):1
        const w=Math.round(width/fit),h=Math.round(height/fit)
        const density=Math.min(2,devicePixelRatio,Math.sqrt(2800000/(width*height)))
        scaleX=w/width
        scaleY=h/height
        canvas.width=Math.round(width*density)
        canvas.height=Math.round(height*density)
        primary=secondary=null
        pinching=false
        _resizeWorkspace(w,h,canvas.width,canvas.height,compact)
        requestDraw()
    }
    const fileChosen=async file=>{
        if (!file) return
        let valid=false
        try {
            if (/\.house$/i.test(file.name)) {
                FS.writeFile('/incoming',new Uint8Array(await file.arrayBuffer()))
                valid=true
            }
        } catch {}
        _receivePlan(valid)
        canvas.focus()
        requestDraw()
    }
    Module.openFile=()=>{
        fileInput.value=''
        fileInput.click()
    }
    fileInput.onchange=()=>fileChosen(fileInput.files[0])
    canvas.ondragover=event=>event.preventDefault()
    canvas.ondrop=event=>{
        event.preventDefault()
        fileChosen(event.dataTransfer.files[0])
    }
    const point=event=>{
        const bounds=canvas.getBoundingClientRect()
        return {id:event.pointerId,x:(event.clientX-bounds.left)*scaleX,y:(event.clientY-bounds.top)*scaleY}
    }
    canvas.oncontextmenu=event=>event.preventDefault()
    canvas.onpointerdown=event=>{
        event.preventDefault()
        if (secondary || pinching) return
        canvas.focus()
        canvas.setPointerCapture(event.pointerId)
        const p=point(event)
        if (primary) {
            secondary=p
            if (!_secondContact(p.x,p.y,true)) {
                _pointerInput(3,0,0,0)
                pinching=true
            }
        } else {
            primary=p
            _pointerInput(0,p.x,p.y,event.button+1)
        }
        requestDraw()
    }
    canvas.onpointermove=event=>{
        if (!primary && (compact || event.pointerType==='touch')) return
        const p=point(event)
        if (primary && p.id!==primary.id && (!secondary || p.id!==secondary.id)) return
        if (pinching) {
            if (!secondary) return
            const old=primary.id===p.id?primary:secondary
            const other=primary.id===p.id?secondary:primary
            const distance=Math.hypot(old.x-other.x,old.y-other.y)
            if (distance>5) _pinchInput((p.x+other.x)/2,(p.y+other.y)/2,
                Math.hypot(p.x-other.x,p.y-other.y)/distance,(p.x-old.x)/2,(p.y-old.y)/2)
        } else if (secondary && p.id===secondary.id) _secondContact(p.x,p.y,true)
        else _pointerInput(1,p.x,p.y,0)
        if (primary && primary.id===p.id) primary=p
        else if (secondary && secondary.id===p.id) secondary=p
        requestDraw()
    }
    canvas.onpointerup=event=>{
        const p=point(event)
        if (secondary && p.id===secondary.id) {
            if (!pinching) _secondContact(p.x,p.y,false)
            secondary=null
        } else if (primary && p.id===primary.id) {
            if (!pinching) _pointerInput(2,p.x,p.y,0)
            if (secondary) {
                _secondContact(0,0,false)
                pinching=true
            } else pinching=false
            primary=secondary
            secondary=null
        }
        requestDraw()
    }
    const stopInput=()=>{
        primary=secondary=null
        pinching=false
        keys.clear()
        _pointerInput(3,0,0,0)
        requestDraw()
    }
    canvas.onpointercancel=stopInput
    canvas.onpointerleave=()=>{
        if (!primary && !compact) {
            _pointerInput(1,-10,-10,0)
            requestDraw()
        }
    }
    canvas.addEventListener('wheel',event=>{
        event.preventDefault()
        const p=point(event)
        const amount=-event.deltaY*(event.deltaMode===1 ? .38 : event.ctrlKey ? .16 : .018)
        _scrollInput(p.x,p.y,Math.max(-5,Math.min(5,amount)))
        requestDraw()
    },{passive:false})
    const namedKeys={Backspace:8,Tab:9,Enter:13,Escape:27,Delete:127,ArrowLeft:256,ArrowRight:257,PageUp:258,PageDown:259}
    const textInput=text=>Module.ccall('enterText',null,['string'],[text])
    window.onkeydown=event=>{
        const command=event.ctrlKey||event.metaKey
        const name=event.key.length===1?event.key.toLowerCase():event.key
        if (event.altKey || command && !['z','y','s','o','a'].includes(name)) return
        const code=namedKeys[name] || (name.length===1?name.charCodeAt(0):0)
        if (!code && name!=='ArrowUp' && name!=='ArrowDown') return
        event.preventDefault()
        if (!command) keys.add(name)
        if (code && _keyboardInput(code>127 && name.length===1?32:code,command,event.shiftKey,event.repeat)) textInput(event.key)
        requestDraw()
    }
    window.onkeyup=event=>{
        keys.delete(event.key.length===1?event.key.toLowerCase():event.key)
        requestDraw()
    }
    window.onpaste=event=>{
        const text=event.clipboardData.getData('text/plain')
        if (text.length<=80) textInput(text)
        requestDraw()
    }
    window.onblur=stopInput
    window.onpagehide=()=>{
        if (!_preserveSession()) return
        try {
            sessionStorage.setItem(planPrefix,JSON.stringify({plan:planText('/plans/Current.house'),view:planText('/plans/Preview.session')}))
        } catch {}
    }
    window.onresize=resize
    resize()
    _updateWorkspace(0,0,0)
    canvas.focus()
    document.getElementById('status').hidden=true
}
