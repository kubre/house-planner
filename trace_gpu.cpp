#include "trace_gpu.h"

#ifndef __APPLE__

void startGraphics() {}
bool graphicsReady() {return false;}
const unsigned *liveGraphics(const TraceScene &,unsigned long long,LightStage &,bool,float) {return nullptr;}
bool prepareGraphics(const TraceScene &,unsigned long long,LightStage &,bool) {return false;}
void sampleGraphics(int,int,int,int,double &) {}
const unsigned *developGraphics(int) {return nullptr;}

#else

#include <dlfcn.h>
#include <pthread.h>
#include <pthread/qos.h>

static const char *kernels[]={
#include "build/trace_kernels.inc"
};

typedef unsigned long Count;
struct Extent {Count width,height,depth;};
struct StructureSizes {Count structure,scratch,refit;};
struct Task {
    int first,count,samples,passes;
    int level,step;
    float tolerance,change;
};
struct Surface {float place[3];short facing[2];};

static void *messenger;
static void *(*selectorNamed)(const char *);
static void *(*classNamed)(const char *);
static void *(*openPool)();
static void (*closePool)(void *);

template<typename Result=void *,typename... Values>
static Result send(void *object,const char *name,Values... values) {
    return ((Result (*)(void *,void *,Values...))messenger)(object,selectorNamed(name),values...);
}

static void *made(const char *type,const char *name) {return send(classNamed(type),name);}

struct Pool {
    void *held=openPool();
    ~Pool() {closePool(held);}
};

struct Buffer {
    void *object;
    Count size;
    void *data;
};

enum Kernel {
    BakeProbes,LivePixels,FindEdges,RefineEdges,TracePixels,StartFilter,GuideFilter,FilterPixels,ClearTally,
    MeasureBalance,SolveBalance,MeasureExposure,SolveExposure,FindGlow,BlurGlow,FinishPixels,KeepLive,JoinLive,kernelCount
};
static const char *const kernelNames[]={
    "bakeProbes","livePixels","findEdges","refineEdges","tracePixels","startFilter","guideFilter","filterPixels","clearTally",
    "measureBalance","solveBalance","measureExposure","solveExposure","findGlow","blurGlow","finishPixels","keepLive","joinLive"
};

static void *device,*queue,*library,*pipelines[kernelCount];
static bool ready;

static Buffer faces,curves,leaves,zones,lamps,shafts,grids,probes,nextProbes,patterns,density;
static Buffer order,starts,corners,tally,tone;
static Buffer light,albedo,normal,place,filtered,work,shade,shadeWork,surfaces,guide,edges,glow,glowWork,kept,images[2];
static Buffer *const referenced[]={&faces,&curves,&leaves,&zones,&lamps,&shafts,&grids,&probes,&nextProbes,&patterns,&density};

static void *fixedFaces,*movingFaces;
static unsigned long long heldContent;
static const LightStage *heldStage;
static int heldProgress,shownImage;
static bool movingScene,probesBaked,liveKept;
static TraceView view;

static bool reserve(Buffer &buffer,Count size) {
    if (size<16) size=16;
    if (size<=buffer.size) return true;
    if (buffer.object) send<void>(buffer.object,"release");
    if (size<1<<24) size+=size/4;
    buffer.object=send(device,"newBufferWithLength:options:",size,(Count)0);
    buffer.size=buffer.object ? size : 0;
    buffer.data=buffer.object ? send(buffer.object,"contents") : nullptr;
    return buffer.object;
}

static void *address(const Buffer &buffer) {return (void *)send<unsigned long long>(buffer.object,"gpuAddress");}

template<typename T>
static TraceList<T> upload(Buffer &buffer,const T *data,int count) {
    if (!reserve(buffer,sizeof(T)*count)) return {};
    if (count) memcpy(buffer.data,data,sizeof(T)*count);
    return {(const T *)address(buffer),count};
}

struct Compile {
    pthread_t thread;
    int kernel;
};

static void *compileKernel(void *argument) {
    int kernel=((Compile *)argument)->kernel;
    Pool pool;
    void *name=send(classNamed("NSString"),"stringWithUTF8String:",kernelNames[kernel]);
    void *function=send(library,"newFunctionWithName:",name),*error=nullptr;
    if (function) pipelines[kernel]=send(device,"newComputePipelineStateWithFunction:error:",function,&error);
    return nullptr;
}

static void *compileLibrary(void *) {
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED,0);
    Pool pool;
    Count length=0;
    for (const char *part:kernels) length+=strlen(part);
    char *source=(char *)malloc(length+1);
    if (!source) return nullptr;
    *source=0;
    for (const char *part:kernels) strcat(source,part);
    void *error=nullptr,*text=send(classNamed("NSString"),"stringWithUTF8String:",(const char *)source);
    library=send(device,"newLibraryWithSource:options:error:",text,(void *)nullptr,&error);
    free(source);
    if (!library) return nullptr;
    Compile parts[kernelCount];
    for (int i=0;i<kernelCount;++i) {
        parts[i].kernel=i;
        if (pthread_create(&parts[i].thread,nullptr,compileKernel,parts+i)) return nullptr;
    }
    bool valid=true;
    for (Compile &part:parts) {pthread_join(part.thread,nullptr);valid=valid && pipelines[part.kernel];}
    __atomic_store_n(&ready,valid,__ATOMIC_RELEASE);
    return nullptr;
}

void startGraphics() {
    if (device) return;
    void *metal=dlopen("/System/Library/Frameworks/Metal.framework/Metal",RTLD_LAZY);
    void *objects=dlopen("/usr/lib/libobjc.A.dylib",RTLD_LAZY);
    if (!metal || !objects) return;
    messenger=dlsym(objects,"objc_msgSend");
    selectorNamed=(void *(*)(const char *))dlsym(objects,"sel_registerName");
    classNamed=(void *(*)(const char *))dlsym(objects,"objc_getClass");
    openPool=(void *(*)())dlsym(objects,"objc_autoreleasePoolPush");
    closePool=(void (*)(void *))dlsym(objects,"objc_autoreleasePoolPop");
    void *(*find)()=(void *(*)())dlsym(metal,"MTLCreateSystemDefaultDevice");
    if (!messenger || !selectorNamed || !classNamed || !openPool || !closePool || !find) return;
    Pool pool;
    device=find();
    constexpr long firstAppleSilicon=1007;
    if (!device || !send<bool>(device,"supportsFamily:",firstAppleSilicon) || !send<bool>(device,"supportsRaytracing")) return;
    queue=send(device,"newCommandQueue");
    pthread_t thread;
    if (queue && pthread_create(&thread,nullptr,compileLibrary,nullptr)==0) pthread_detach(thread);
}

bool graphicsReady() {return __atomic_load_n(&ready,__ATOMIC_ACQUIRE);}

struct Commands {
    void *buffer=send(queue,"commandBuffer");
    void *encoder=nullptr;
    bool moves=false;

    void open() {
        if (encoder) return;
        encoder=send(buffer,"computeCommandEncoder");
        for (Buffer *held:referenced) if (held->object) send<void>(encoder,"useResource:usage:",held->object,(Count)3);
    }

    void close() {
        if (encoder) send<void>(encoder,"endEncoding");
        encoder=nullptr;
    }

    void run(Kernel kernel,const Task &task,Count width,Count height,bool rays,const Buffer *const *bound,int count) {
        open();
        send<void>(encoder,"setComputePipelineState:",pipelines[kernel]);
        int slot=0;
        if (kernel!=ClearTally) {
            send<void>(encoder,"setBytes:length:atIndex:",(const void *)&view,(Count)sizeof(view),(Count)0);
            send<void>(encoder,"setBytes:length:atIndex:",(const void *)&task,(Count)sizeof(task),(Count)1);
            slot=6;
        }
        if (rays) {
            send<void>(encoder,"setAccelerationStructure:atBufferIndex:",fixedFaces,(Count)2);
            send<void>(encoder,"setAccelerationStructure:atBufferIndex:",moves ? movingFaces : nullptr,(Count)3);
            send<void>(encoder,"setBuffer:offset:atIndex:",order.object,(Count)0,(Count)4);
            send<void>(encoder,"setBuffer:offset:atIndex:",starts.object,(Count)0,(Count)5);
        }
        for (int i=0;i<count;++i) send<void>(encoder,"setBuffer:offset:atIndex:",bound[i]->object,(Count)0,(Count)(slot+i));
        Extent grid={width,height,1},group=height>1 ? Extent{8,8,1} : Extent{64,1,1};
        send<void>(encoder,"dispatchThreads:threadsPerThreadgroup:",grid,group);
    }

    double finish() {
        close();
        send<void>(buffer,"commit");
        send<void>(buffer,"waitUntilCompleted");
        if (send<Count>(buffer,"status")!=4) __atomic_store_n(&ready,false,__ATOMIC_RELEASE);
        return (send<double>(buffer,"GPUEndTime")-send<double>(buffer,"GPUStartTime"))*1000;
    }
};

template<typename... Buffers>
static void run(Commands &commands,Kernel kernel,const Task &task,Count width,Count height,bool rays,const Buffers &...buffers) {
    const Buffer *const bound[]={&buffers...};
    commands.run(kernel,task,width,height,rays,bound,sizeof...(buffers));
}

static bool plainFace(const TraceFace &face) {
    unsigned finish=face.color>>24;
    return !face.leaf && face.layer==VisibleLayer && finish!=GlassSurface && finish!=LightSurface;
}

static void *builtFaces(Commands &commands,const TraceScene &scene,int start,int end,int *begins) {
    int *places=(int *)order.data;
    float *points=(float *)corners.data;
    int counts[2]={};
    for (int i=start;i<end;++i) ++counts[!plainFace(scene.faces[i])];
    int next[2]={start,start+counts[0]};
    void *shapes=made("NSMutableArray","array");
    for (int i=0;i<2;++i) {
        if (!counts[i]) continue;
        begins[counts[0] ? i : 0]=next[i];
        void *shape=made("MTLAccelerationStructureTriangleGeometryDescriptor","descriptor");
        send<void>(shape,"setVertexBuffer:",corners.object);
        send<void>(shape,"setVertexBufferOffset:",(Count)next[i]*36);
        send<void>(shape,"setVertexStride:",(Count)12);
        send<void>(shape,"setTriangleCount:",(Count)counts[i]);
        send<void>(shape,"setOpaque:",i==0);
        send<void>(shapes,"addObject:",shape);
    }
    for (int i=start;i<end;++i) {
        const TraceFace &face=scene.faces[i];
        int at=next[!plainFace(face)]++;
        places[at]=i;
        memcpy(points+9*at,&face.a,36);
    }
    void *descriptor=made("MTLPrimitiveAccelerationStructureDescriptor","descriptor");
    send<void>(descriptor,"setGeometryDescriptors:",shapes);
    StructureSizes sizes=send<StructureSizes>(device,"accelerationStructureSizesWithDescriptor:",descriptor);
    void *structure=send(device,"newAccelerationStructureWithSize:",sizes.structure);
    void *memory=send(device,"newBufferWithLength:options:",sizes.scratch ? sizes.scratch : 16,(Count)32);
    send<void>(commands.encoder,"buildAccelerationStructure:descriptor:scratchBuffer:scratchBufferOffset:",structure,descriptor,memory,(Count)0);
    send<void>(memory,"release");
    return structure;
}

static void loadScene(Commands &commands,const TraceScene &s,unsigned long long content) {
    view=viewOf(s);
    int count=s.faces.count,movers=s.movers ? s.movers : count;
    bool changed=!content || content!=heldContent;
    const void *before=faces.object;
    if (!reserve(faces,sizeof(TraceFace)*count) || !reserve(order,sizeof(int)*count) || !reserve(corners,36ul*count) || !reserve(starts,sizeof(int)*4)) return;
    if (faces.object!=before) changed=true;
    int start=changed ? 0 : movers;
    memcpy((TraceFace *)faces.data+start,s.faces.data+start,sizeof(TraceFace)*(count-start));
    view.faces={(const TraceFace *)address(faces),count};
    view.curves=upload(curves,s.curves.data,s.curves.count);
    view.leaves=upload(leaves,s.leaves.data,s.leaves.count);
    view.zones=upload(zones,s.zones.data,s.zones.count);
    view.lamps=upload(lamps,s.lamps.data,s.lamps.count);
    view.shafts=upload(shafts,s.shafts.data,s.shafts.count);
    view.patterns=patterns.object ? (const unsigned char *)address(patterns) : upload(patterns,view.patterns,4*foliageWidth*foliageWidth).data;
    if (view.density) view.density=upload(density,view.density,view.ambientWidth*view.ambientHeight*view.ambientLayers).data;
    commands.close();
    bool moves=movers<count;
    if (changed || moves) {
        commands.encoder=send(commands.buffer,"accelerationStructureCommandEncoder");
        if (changed) {
            if (fixedFaces) send<void>(fixedFaces,"release");
            fixedFaces=builtFaces(commands,s,0,movers,(int *)starts.data);
        }
        if (moves) {
            if (movingFaces) send<void>(movingFaces,"release");
            movingFaces=builtFaces(commands,s,movers,count,(int *)starts.data+2);
        }
        commands.close();
    }
    movingScene=moves;
    heldContent=content;
}

static void lightProbes(Commands &commands,LightStage &stage,bool whole) {
    view.grids=upload(grids,stage.grids.data,stage.grids.count);
    int count=stage.probes.count;
    probesBaked=stage.progress<litProgress;
    if (&stage!=heldStage || !stage.progress || stage.progress!=heldProgress) upload(probes,stage.probes.data,count);
    reserve(nextProbes,sizeof(Probe)*count);
    while (stage.progress<litProgress) {
        view.probes={(const Probe *)address(probes),count};
        Task task={0,count,stage.progress<1 ? 48 : stage.progress<3 ? 96 : 192,0,0,0,0,0};
        run(commands,BakeProbes,task,count,1,true,nextProbes);
        Buffer swap=probes;probes=nextProbes;nextProbes=swap;
        stage.progress=stage.progress<1 ? 1 : stage.progress<3 ? 3 : litProgress;
        if (!whole) break;
    }
    view.probes={(const Probe *)address(probes),count};
    heldStage=&stage;heldProgress=stage.progress;
}

static bool completed(Commands &commands,LightStage &stage) {
    commands.finish();
    if (!graphicsReady()) {stage.progress=0;return false;}
    if (probesBaked) memcpy(stage.probes.data,probes.data,sizeof(Probe)*stage.probes.count);
    return true;
}

static bool reservePixels(int count) {
    Count vectors=16ul*count,quarter=sizeof(short)*4ul*((view.width+3)/4)*((view.height+3)/4);
    return reserve(light,vectors) && reserve(albedo,vectors) && reserve(normal,vectors) && reserve(place,vectors) && reserve(filtered,vectors) &&
        reserve(work,vectors) && reserve(surfaces,vectors) && reserve(guide,8ul*count) && reserve(kept,8ul*count) && reserve(shade,4ul*count) && reserve(shadeWork,4ul*count) &&
        reserve(edges,count) && reserve(glow,quarter) && reserve(glowWork,quarter) && reserve(images[0],4ul*count) && reserve(images[1],4ul*count) &&
        reserve(tally,sizeof(int)*132) && reserve(tone,16);
}

static void developPicture(Commands &commands,Task task,int levels) {
    int width=view.width,height=view.height,count=width*height;
    if (levels) run(commands,StartFilter,task,count,1,false,light,albedo,normal,place,filtered,shade,surfaces);
    for (int i=0;i<levels;++i) {
        task.step=1<<i;
        run(commands,GuideFilter,task,width,height,false,filtered,surfaces,guide);
        run(commands,FilterPixels,task,width,height,false,filtered,surfaces,guide,work,shade,shadeWork,albedo);
        Buffer swap=filtered;filtered=work;work=swap;
        swap=shade;shade=shadeWork;shadeWork=swap;
    }
    if (levels && liveKept) run(commands,JoinLive,task,count,1,false,filtered,kept);
    run(commands,ClearTally,task,132,1,false,tally);
    task.step=1+count/60000;
    run(commands,MeasureBalance,task,count/task.step,1,false,levels ? filtered : light,albedo,normal,tally);
    run(commands,SolveBalance,task,1,1,false,tally,tone);
    run(commands,MeasureExposure,task,count/task.step,1,false,levels ? filtered : light,albedo,normal,tally,tone);
    run(commands,SolveExposure,task,1,1,false,tally,tone);
    int across=(width+3)/4,down=(height+3)/4;
    run(commands,FindGlow,task,across,down,false,levels ? filtered : light,albedo,normal,tone,glow);
    for (int i=0;i<4;++i) {
        task.step=i&1;
        run(commands,BlurGlow,task,across,down,false,glow,glowWork);
        Buffer swap=glow;glow=glowWork;glowWork=swap;
    }
    shownImage^=1;
    run(commands,FinishPixels,task,width,height,false,levels ? filtered : light,albedo,normal,tone,glow,shade,images[shownImage]);
}

const unsigned *liveGraphics(const TraceScene &scene,unsigned long long content,LightStage &stage,bool whole,float change) {
    if (!graphicsReady()) return nullptr;
    Pool pool;
    Commands commands;
    loadScene(commands,scene,content);
    int width=view.width,height=view.height;
    if (!reservePixels(width*height)) return nullptr;
    lightProbes(commands,stage,whole);
    commands.moves=movingScene;
    Task task={0,0,1,1,0,0,0,change};
    run(commands,LivePixels,task,width,height,true,light,albedo,normal,place,shade);
    run(commands,FindEdges,task,width,height,false,light,albedo,normal,place,edges);
    run(commands,RefineEdges,task,width,height,true,light,albedo,normal,place,shade,edges);
    liveKept=whole;
    if (whole) run(commands,KeepLive,task,width*height,1,false,light,albedo,kept);
    developPicture(commands,task,0);
    return completed(commands,stage) ? (const unsigned *)images[shownImage].data : nullptr;
}

bool prepareGraphics(const TraceScene &scene,unsigned long long content,LightStage &stage,bool continued) {
    if (!graphicsReady()) return false;
    Pool pool;
    Commands commands;
    loadScene(commands,scene,content);
    liveKept=liveKept && continued;
    if (!reservePixels(view.width*view.height)) return false;
    lightProbes(commands,stage,true);
    return completed(commands,stage);
}

void sampleGraphics(int first,int count,int row,int rows,double &spent) {
    Pool pool;
    Commands commands;
    commands.moves=movingScene;
    run(commands,TracePixels,{first,0,count,0,0,row,0,0},view.width,rows,true,light,albedo,normal,place);
    spent=commands.finish();
}

const unsigned *developGraphics(int passes) {
    Pool pool;
    Commands commands;
    Task task={0,0,0,passes,0,0,passes<12 ? 4.f : passes<48 ? 3.f : 2.f,1};
    developPicture(commands,task,passes<24 ? 6 : passes<100 ? 5 : 3);
    commands.finish();
    return graphicsReady() ? (const unsigned *)images[shownImage].data : nullptr;
}

#endif
