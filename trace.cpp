#include "trace_gpu.h"
#include <pthread.h>
#include <time.h>
#include <unistd.h>

#ifdef __APPLE__
#include <pthread/qos.h>
#elif defined(__linux__)
#include <sys/resource.h>
#endif

struct Pixel {
    Vec light,albedo,normal,place;
    float square,shade,solid,sky;
};

struct Tracer {
    TraceScene scene;
    TraceView view;
    TraceTree tree;
    Pixel *pixels;
    Vec *filtered,*work;
    float *noise,*noiseWork,*shade,*shadeWork,*guide,*guideNoise;
    unsigned *image,*front;
    const unsigned *picture;
    int count,capacity,passes,version,shown;
    unsigned long long key;
    float exposure,tolerance;
    unsigned long long content;
    LightStage *stage;
    int frontWidth,frontHeight;
    bool active,finished,cancelled,previewed,graphics;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t wake;

    ~Tracer() {stopTrace();}
};

static Tracer job={{},{},{},nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,0,0,0,0,0,0,0,0,0,nullptr,0,0,false,false,false,false,false,{},PTHREAD_MUTEX_INITIALIZER,PTHREAD_COND_INITIALIZER};

#ifdef __EMSCRIPTEN__
static constexpr int processors=1;
#else
static const int processors=(int)sysconf(_SC_NPROCESSORS_ONLN);
#endif

struct RowTask {
    int next,count,step;
    void (*process)(int,int);
};

static void *workRows(void *argument) {
    RowTask &work=*(RowTask *)argument;
    for (;;) {
        int start=__atomic_fetch_add(&work.next,work.step,__ATOMIC_RELAXED);
        if (start>=work.count || __atomic_load_n(&job.cancelled,__ATOMIC_RELAXED)) return nullptr;
        work.process(start,start+work.step<work.count ? start+work.step : work.count);
    }
}

static void *workQuietly(void *argument) {
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY,0);
#elif defined(__linux__)
    setpriority(PRIO_PROCESS,(id_t)gettid(),10);
#endif
    return workRows(argument);
}

static bool urgent;

static void spread(int count,int step,void (*process)(int,int)) {
    pthread_t threads[31];
    RowTask work={0,count,step,process};
    int workers=!urgent && (app.touch || job.scene.overhead) ? processors/2 : processors-1,used=0;
    if (workers>31) workers=31;
    while (used<workers && pthread_create(threads+used,nullptr,urgent ? workRows : workQuietly,&work)==0) ++used;
    if (!used || urgent) workRows(&work);
    for (int i=0;i<used;++i) pthread_join(threads[i],nullptr);
}

static void tracePass(int first,int last) {
    int width=job.scene.width;
    TraceWorld world={&job.tree,nullptr};
    for (int y=first;y<last;++y) {
        if (__atomic_load_n(&job.cancelled,__ATOMIC_RELAXED)) return;
        for (int x=0;x<width;++x) {
            Pixel &pixel=job.pixels[y*width+x];
            TraceSample s=samplePixel(job.view,world,x,y,job.passes);
            if (s.background) {
                pixel.shade+=s.shade;
                continue;
            }
            float value=luminance(s.light);
            pixel.light+=s.light;
            pixel.square+=value*value;
            pixel.albedo+=s.albedo;
            pixel.normal+=s.normal;
            pixel.place+=s.place;
            pixel.solid+=1;
            if (s.sky) pixel.sky+=1;
        }
    }
}

static void startFilter(int first,int last) {
    int width=job.scene.width;
    float passes=job.passes;
    for (int i=first*width;i<last*width;++i) {
        Pixel &p=job.pixels[i];
        float open=passes-p.solid;
        job.shade[i]=open>0 ? p.shade/open : 1;
        if (!p.solid) {job.filtered[i]={};job.noise[i]=0;continue;}
        float inverse=1/p.solid;
        job.filtered[i]=p.light*inverse;
        float mean=luminance(job.filtered[i]);
        float variance=p.square*inverse-mean*mean;
        job.noise[i]=(variance>0 ? variance : 0)*inverse;
    }
}

static int filterStep;

static void guideRows(int first,int last) {
    int width=job.scene.width,height=job.scene.height,radius=filterStep==1 ? 3 : 1;
    for (int y=first;y<last;++y) for (int x=0;x<width;++x) {
        int at=y*width+x;
        const Pixel &p=job.pixels[at];
        if (!p.solid || p.sky>0) continue;
        Vec normal=unitOr(p.normal,{0,0,1});
        float sum=0,noise=0,total=0;
        for (int v=y-radius;v<=y+radius;++v) for (int u=x-radius;u<=x+radius;++u) {
            if (u<0 || v<0 || u>=width || v>=height) continue;
            int other=v*width+u;
            const Pixel &q=job.pixels[other];
            if (!q.solid || q.sky>0 || dot(q.normal,normal)<.9f*q.solid) continue;
            sum+=luminance(job.filtered[other]);noise+=job.noise[other];total+=1;
        }
        if (total==0) {sum=luminance(job.filtered[at]);noise=job.noise[at];total=1;}
        job.guide[at]=sum/total;
        job.guideNoise[at]=noise/total;
    }
}

static void filterRows(int first,int last) {
    int width=job.scene.width,height=job.scene.height,step=filterStep;
    constexpr float kernel[]={.375f,.25f,.0625f};
    float cell=1/(float)job.scene.camera.scale;
    for (int y=first;y<last;++y) for (int x=0;x<width;++x) {
        int at=y*width+x;
        const Pixel &p=job.pixels[at];
        float open=job.passes-p.solid;
        if (open>0) {
            float total=0,sum=0;
            for (int j=-2;j<=2;++j) for (int i=-2;i<=2;++i) {
                int u=x+i*step,v=y+j*step;
                if (u<0 || v<0 || u>=width || v>=height) continue;
                int other=v*width+u;
                if (job.pixels[other].solid>=job.passes) continue;
                float weight=kernel[abs(i)]*kernel[abs(j)]*(job.passes-job.pixels[other].solid);
                total+=weight;sum+=weight*job.shade[other];
            }
            job.shadeWork[at]=total>0 ? sum/total : 1;
        } else job.shadeWork[at]=1;
        if (!p.solid || p.sky>0) {
            job.work[at]=job.filtered[at];
            job.noiseWork[at]=job.noise[at];
            continue;
        }
        float inverse=1/p.solid;
        Vec place=p.place*inverse,normal=unitOr(p.normal,{0,0,1});
        float mean=job.guide[at];
        float tolerance=1/(job.tolerance*sqrtf(job.guideNoise[at])+.004f*mean+1e-5f);
        float distance=job.scene.camera.perspective ? length(place-cameraPosition(job.view.camera)) : 1;
        float reach=1/(cell*distance*step*1.6f+.004f);
        Vec sum={};
        float total=0,noise=0;
        for (int j=-2;j<=2;++j) for (int i=-2;i<=2;++i) {
            int u=x+i*step,v=y+j*step;
            if (u<0 || v<0 || u>=width || v>=height) continue;
            int other=v*width+u;
            const Pixel &q=job.pixels[other];
            if (!q.solid || q.sky>0) continue;
            float weight=kernel[abs(i)]*kernel[abs(j)];
            if (i || j) {
                float scale=1/q.solid;
                Vec facing=unitOr(q.normal,{0,0,1});
                float turn=dot(normal,facing);
                if (turn<.5f) continue;
                turn*=turn;turn*=turn;turn*=turn;turn*=turn;turn*=turn;
                float away=fabsf(dot(normal,q.place*scale-place))*reach;
                float change=fabsf(job.guide[other]-mean)*tolerance;
                float fade=1+.25f*(away+change);
                fade*=fade;
                weight*=turn/(fade*fade);
            }
            sum+=job.filtered[other]*weight;
            total+=weight;
            noise+=weight*weight*job.noise[other];
        }
        if (step==1 && total<.3f) {
            for (int v=y-1;v<=y+1;++v) for (int u=x-1;u<=x+1;++u) {
                if (u<0 || v<0 || u>=width || v>=height) continue;
                int other=v*width+u;
                if (!job.pixels[other].solid || job.pixels[other].sky>0) continue;
                sum+=job.filtered[other]*.1f;
                total+=.1f;noise+=.01f*job.noise[other];
            }
        }
        job.work[at]=sum*(1/total);
        job.noiseWork[at]=noise/(total*total);
    }
}

static void exchange() {
    Vec *colour=job.filtered;job.filtered=job.work;job.work=colour;
    float *noise=job.noise;job.noise=job.noiseWork;job.noiseWork=noise;
    float *shade=job.shade;job.shade=job.shadeWork;job.shadeWork=shade;
}

static Vec balance;

static void chooseBalance() {
    Vec sum={};
    for (int i=0;i<job.count;i+=7) {
        if (!job.pixels[i].solid || job.pixels[i].sky>0) continue;
        Vec c=job.filtered[i];
        sum+=c*(1/(luminance(c)+.02f));
    }
    float strength=job.scene.light==Daylight ? .65f : .5f;
    float size=luminance(sum);
    auto gain=[&](float c) {return c>0 ? powf(size/c,strength) : 1;};
    balance={gain(sum.x),gain(sum.y),gain(sum.z)};
    balance*=1/luminance(balance);
}

static void combine(int first,int last) {
    int width=job.scene.width;
    for (int i=first*width;i<last*width;++i) {
        const Pixel &p=job.pixels[i];
        if (p.solid) job.work[i]=job.filtered[i]*(p.albedo*(1/p.solid))*(p.sky>0 ? Vec{1,1,1} : balance);
        else job.work[i]={};
    }
}

static float chooseExposure() {
    int count=job.count,step=1+count/60000;
    int bins[128]={},total=0;
    for (int i=0;i<count;i+=step) {
        if (!job.pixels[i].solid || job.pixels[i].sky>0) continue;
        float value=sqrtf(luminance(job.work[i])*luminance(job.filtered[i])*.34f);
        int bin=(int)((log2f(value+1e-5f)+14)*6);
        ++bins[bin<0 ? 0 : bin>127 ? 127 : bin];
        ++total;
    }
    if (!total) return job.scene.light==Night ? 4 : 1;
    float sum=0,part=0;
    int low=(int)(total*.12f),high=(int)(total*.9f),seen=0;
    for (int i=0;i<128;++i) {
        int from=seen>low ? seen : low,to=seen+bins[i]<high ? seen+bins[i] : high;
        seen+=bins[i];
        if (to>from) {sum+=(to-from)*(i+.5f);part+=to-from;}
    }
    float average=exp2f(sum/part/6-14);
    if (job.scene.overhead) return 1;
    float target=exposureTarget(job.scene.light,job.view.indoors,job.scene.camera.perspective);
    return target/(average+1e-4f);
}

static Vec *glow,*glowWork;
static int glowWidth,glowHeight;
static bool glowDown;

static void brightRows(int first,int last) {
    int width=job.scene.width,height=job.scene.height;
    for (int y=first;y<last;++y) for (int x=0;x<glowWidth;++x) {
        Vec sum={};
        for (int j=0;j<4;++j) for (int i=0;i<4;++i) {
            int u=x*4+i,v=y*4+j;
            if (u>=width || v>=height) continue;
            Vec c=job.work[v*width+u]*job.exposure;
            float value=luminance(c);
            if (value>1) sum+=c*((value<8 ? value-1 : 7)/value);
        }
        glow[y*glowWidth+x]=sum*(1.f/16);
    }
}

static void blurRows(int first,int last) {
    for (int y=first;y<last;++y) for (int x=0;x<glowWidth;++x) {
        Vec sum={};
        float total=0;
        for (int i=-9;i<=9;++i) {
            int u=glowDown ? x : x+i,v=glowDown ? y+i : y;
            if (u<0 || v<0 || u>=glowWidth || v>=glowHeight) continue;
            float weight=expf(-i*i*.035f);
            sum+=glow[v*glowWidth+u]*weight;total+=weight;
        }
        glowWork[y*glowWidth+x]=sum*(1/total);
    }
}

static void finishRows(int first,int last) {
    int width=job.scene.width;
    for (int y=first;y<last;++y) for (int x=0;x<width;++x) {
        int at=y*width+x;
        const Pixel &p=job.pixels[at];
        float cover=p.solid/job.passes;
        Vec c=job.work[at]*job.exposure;
        if (glow) {
            float u=(x+.5f)*.25f-.5f,v=(y+.5f)*.25f-.5f;
            int a=u<0 ? 0 : (int)u,b=v<0 ? 0 : (int)v;
            int right=a+1<glowWidth ? a+1 : a,down=b+1<glowHeight ? b+1 : b;
            u=u<0 ? 0 : u-a;v=v<0 ? 0 : v-b;
            Vec top=glow[b*glowWidth+a]*(1-u)+glow[b*glowWidth+right]*u;
            Vec low=glow[down*glowWidth+a]*(1-u)+glow[down*glowWidth+right]*u;
            c+=(top*(1-v)+low*v)*.14f;
        }
        job.image[at]=finishedPixel(c,cover,job.shade[at],job.scene.overhead,x,y);
    }
}

static void finishPicture() {
    int height=job.scene.height;
    glowWidth=(job.scene.width+3)/4;glowHeight=(height+3)/4;
    glow=(Vec *)malloc(sizeof(Vec)*glowWidth*glowHeight);
    glowWork=(Vec *)malloc(sizeof(Vec)*glowWidth*glowHeight);
    if (glow && glowWork) {
        spread(glowHeight,8,brightRows);
        for (int i=0;i<4;++i) {
            glowDown=i&1;
            spread(glowHeight,8,blurRows);
            Vec *swap=glow;glow=glowWork;glowWork=swap;
        }
    }
    spread(height,16,finishRows);
    free(glow);free(glowWork);
    glow=glowWork=nullptr;
}

static void develop() {
    int height=job.scene.height;
    spread(height,16,startFilter);
    job.tolerance=job.passes<12 ? 4 : job.passes<48 ? 3 : 2;
    int levels=job.passes<24 ? 5 : job.passes<100 ? 4 : 3;
    for (int i=0;i<levels;++i) {
        filterStep=1<<i;
        spread(height,8,guideRows);
        spread(height,8,filterRows);
        if (job.cancelled) return;
        exchange();
    }
    chooseBalance();
    spread(height,32,combine);
    job.exposure=chooseExposure();
    finishPicture();
}

static TraceView liveView;
static TraceWorld liveWorld;
static unsigned long long liveTime;

static void addSample(Pixel &pixel,float x,float y,float weight) {
    TraceSample s=livePixel(liveView,liveWorld,x,y);
    if (s.background) {pixel.shade+=s.shade*weight;return;}
    pixel.light+=s.light*weight;pixel.albedo+=s.albedo*weight;
    pixel.normal+=s.normal*weight;pixel.place+=s.place*weight;
    pixel.solid+=weight;
    if (s.sky) pixel.sky+=weight;
}

static void liveRows(int first,int last) {
    int width=job.scene.width;
    for (int y=first;y<last;++y) for (int x=0;x<width;++x) {
        Pixel &pixel=job.pixels[y*width+x];
        pixel={};
        addSample(pixel,x+.5f,y+.5f,1);
    }
}

static void edgeRows(int first,int last) {
    int width=job.scene.width,height=job.scene.height;
    float cell=1/(float)job.scene.camera.scale;
    for (int y=first;y<last;++y) for (int x=0;x<width;++x) {
        int at=y*width+x;
        const Pixel &p=job.pixels[at];
        bool edge=false;
        float distance=job.scene.camera.perspective ? length(p.place-cameraPosition(job.view.camera)) : 1;
        for (int i=0;i<4 && !edge;++i) {
            int u=x+(i==0)-(i==1),v=y+(i==2)-(i==3);
            if (u<0 || v<0 || u>=width || v>=height) continue;
            const Pixel &q=job.pixels[v*width+u];
            if (p.solid!=q.solid || p.sky!=q.sky) {edge=true;continue;}
            if (!p.solid) {edge=fabsf(p.shade-q.shade)>.12f;continue;}
            if (p.sky>0) continue;
            float before=luminance(p.light*p.albedo),after=luminance(q.light*q.albedo);
            edge=dot(p.normal,q.normal)<.86f || fabsf(dot(p.normal,q.place-p.place))>cell*distance*4+.01f || fabsf(before-after)>.3f*(before+after)+.02f;
        }
        job.guide[at]=edge;
    }
}

static void refineRows(int first,int last) {
    int width=job.scene.width;
    for (int y=first;y<last;++y) for (int x=0;x<width;++x) {
        int at=y*width+x;
        if (!job.guide[at]) continue;
        Pixel &pixel=job.pixels[at];
        pixel={};
        constexpr float places[][2]={{.17f,.4f},{.6f,.17f},{.83f,.75f}};
        for (const float *place:places) addSample(pixel,x+place[0],y+place[1],1/3.f);
    }
}

static void settleRows(int first,int last) {
    int width=job.scene.width;
    for (int i=first*width;i<last*width;++i) {
        const Pixel &p=job.pixels[i];
        job.shade[i]=p.solid<.999f ? p.shade/(1-p.solid) : 1;
        job.filtered[i]=p.solid ? p.light*(1/p.solid) : Vec{};
    }
}

static void drawLive(const TraceScene &source,unsigned long long content,unsigned long long lighting,int least) {
    int height=job.scene.height;
    urgent=true;
    liveView=job.view=viewOf(source);
    LightStage &stage=lightStage(source,liveView,content,lighting,least,spread);
    liveWorld={&stage.tree,&stage.moving};
    job.passes=1;
    spread(height,4,liveRows);
    spread(height,16,edgeRows);
    spread(height,4,refineRows);
    spread(height,32,settleRows);
    float held=job.exposure;
    Vec tint=balance;
    unsigned long long time=now();
    float change=time-liveTime<500 ? .12f : 1;
    liveTime=time;
    chooseBalance();
    balance=tint*(1-change)+balance*change;
    spread(height,32,combine);
    job.exposure=held+(chooseExposure()-held)*change;
    finishPicture();
    urgent=false;
}

static float liveChange() {
    unsigned long long time=now();
    float change=time-liveTime<500 ? .07f : 1;
    liveTime=time;
    return change;
}

void (*exportProgress)(double);

static void refineGraphics(int limit) {
    int next=job.previewed ? 4 : 2,height=job.scene.height;
    double portion=.1;
    job.passes=0;
    if (!prepareGraphics(job.scene,job.content,*job.stage,job.previewed)) return;
    while (job.passes<limit && !__atomic_load_n(&job.cancelled,__ATOMIC_RELAXED)) {
        double spent;
        int count=portion>1 ? (int)fmin(portion,limit-job.passes) : 1;
        int rows=portion<1 ? (int)ceil(height*portion) : height;
        for (int row=0;row<height;row+=rows) {
            if (__atomic_load_n(&job.cancelled,__ATOMIC_RELAXED)) return;
            int part=rows<height-row ? rows : height-row;
            sampleGraphics(job.passes,count,row,part,spent);
            if (part==rows) portion=fmin(8,(double)count*part/height*12/fmax(spent,1));
        }
        job.passes+=count;
        if (job.passes<next && job.passes<limit) continue;
        next=job.passes*3;
        if (__atomic_load_n(&job.cancelled,__ATOMIC_RELAXED)) return;
        const unsigned *picture=developGraphics(job.passes);
        if (!picture) return;
        pthread_mutex_lock(&job.lock);
        job.picture=picture;
        job.frontWidth=job.scene.width;job.frontHeight=job.scene.height;
        ++job.version;
        pthread_mutex_unlock(&job.lock);
    }
}

static void *refine(void *argument) {
    int limit=*(int *)argument;
    if (job.graphics) {
        refineGraphics(limit);
        __atomic_store_n(&job.finished,true,__ATOMIC_RELEASE);
        return nullptr;
    }
    job.view=viewOf(job.scene);
    buildTree(job.scene,job.tree,0,job.scene.faces.count);
    int next=job.previewed ? 16 : 2;
    for (job.passes=0;job.passes<limit && !job.cancelled;) {
        spread(job.scene.height,4,tracePass);
        if (job.cancelled) break;
        ++job.passes;
        if (job.passes<next && job.passes<limit) continue;
        next=next<32 ? next*2 : next+32;
        develop();
        if (job.cancelled) break;
        pthread_mutex_lock(&job.lock);
        unsigned *swap=job.front;job.front=job.image;job.image=swap;
        job.picture=job.front;
        job.frontWidth=job.scene.width;job.frontHeight=job.scene.height;
        ++job.version;
        pthread_mutex_unlock(&job.lock);
    }
    __atomic_store_n(&job.finished,true,__ATOMIC_RELEASE);
    return nullptr;
}

static void *refineSettled(void *argument) {
    timespec until;
    clock_gettime(CLOCK_REALTIME,&until);
    until.tv_nsec+=80000000;
    if (until.tv_nsec>=1000000000) {until.tv_nsec-=1000000000;++until.tv_sec;}
    pthread_mutex_lock(&job.lock);
    while (!job.cancelled && pthread_cond_timedwait(&job.wake,&job.lock,&until)==0) {}
    pthread_mutex_unlock(&job.lock);
    return job.cancelled ? nullptr : refine(argument);
}

static unsigned long long fingerprint(const TraceScene &s,unsigned long long &content,unsigned long long &lighting) {
    unsigned long long key=1469598103934665603ull;
    auto add=[&](const void *data,size_t size) {
        const unsigned char *bytes=(const unsigned char *)data;
        for (;size>=8;size-=8,bytes+=8) {
            unsigned long long word;
            memcpy(&word,bytes,8);
            key=(key^word)*0x9e3779b97f4a7c15ull;
            key^=key>>29;
        }
        for (;size;--size) key=(key^*bytes++)*1099511628211ull;
    };
    add(s.lamps.data,sizeof(LightSource)*s.lamps.count);
    for (int i=0;i<s.zones.count;++i) {
        const RoomLight &z=s.zones[i];
        add(&z.x,sizeof(float)*5);
        add(z.windows,sizeof(WindowLight)*z.openingCount);
        int state[]={z.lighting,z.count,z.enclosed};
        add(state,sizeof(state));
    }
    const float other[]={s.sun.x,s.sun.y,s.sun.z,s.porch.x,s.porch.y,s.porch.z,s.porch.power,(float)s.ground,(float)s.light,(float)s.ceilings};
    add(other,sizeof(other));
    lighting=key;
    add(s.faces.data,sizeof(TraceFace)*s.movers);
    content=key;
    add(s.faces.data+s.movers,sizeof(TraceFace)*(s.faces.count-s.movers));
    const TraceCamera &c=s.camera;
    const double view[]={c.x,c.y,c.z,c.sine,c.cosine,c.rise,c.run,c.scale,c.offsetX,c.offsetY};
    add(view,sizeof(view));
    const int sizes[]={s.width,s.height,c.perspective};
    add(sizes,sizeof(sizes));
    return key;
}

void stopTrace() {
    if (job.active) {
        pthread_mutex_lock(&job.lock);
        __atomic_store_n(&job.cancelled,true,__ATOMIC_RELAXED);
        pthread_cond_signal(&job.wake);
        pthread_mutex_unlock(&job.lock);
        pthread_join(job.thread,nullptr);
        job.active=job.cancelled=false;
        if (job.version>0) liveTime=now();
    }
    job.previewed=false;
    job.key=0;
    job.version=job.shown=0;
}

static void releaseBuffers() {
    free(job.pixels);free(job.filtered);free(job.work);free(job.noise);free(job.noiseWork);
    free(job.shade);free(job.shadeWork);free(job.guide);free(job.guideNoise);free(job.image);free(job.front);
    job.pixels=nullptr;job.filtered=job.work=nullptr;
    job.noise=job.noiseWork=job.shade=job.shadeWork=job.guide=job.guideNoise=nullptr;
    job.image=job.front=nullptr;
    job.capacity=0;
}

static bool allocate(int count) {
    if (count>job.capacity) {
        releaseBuffers();
        job.pixels=(Pixel *)malloc(sizeof(Pixel)*count);
        job.filtered=(Vec *)malloc(sizeof(Vec)*count);job.work=(Vec *)malloc(sizeof(Vec)*count);
        job.noise=(float *)malloc(sizeof(float)*count);job.noiseWork=(float *)malloc(sizeof(float)*count);
        job.shade=(float *)malloc(sizeof(float)*count);job.shadeWork=(float *)malloc(sizeof(float)*count);
        job.guide=(float *)malloc(sizeof(float)*count);job.guideNoise=(float *)malloc(sizeof(float)*count);
        job.image=(unsigned *)malloc(sizeof(unsigned)*count);job.front=(unsigned *)malloc(sizeof(unsigned)*count);
        bool valid=job.pixels && job.filtered && job.work && job.noise && job.noiseWork && job.shade && job.shadeWork && job.guide && job.guideNoise && job.image && job.front;
        job.capacity=valid ? count : 0;
        if (!valid) return false;
    }
    job.count=count;
    return true;
}

static bool prepare(TraceScene &source) {
    int count=source.width*source.height;
    job.graphics=graphicsReady();
    if (!job.graphics) {
        if (!allocate(count)) return false;
        memset(job.pixels,0,sizeof(Pixel)*count);
    }
    job.scene=source;
    job.finished=false;
    return true;
}

bool tracing() {
    if (!job.active) return false;
    pthread_mutex_lock(&job.lock);
    bool fresh=job.version!=job.shown;
    pthread_mutex_unlock(&job.lock);
    if (fresh) app.dirty=true;
    return fresh || !__atomic_load_n(&job.finished,__ATOMIC_ACQUIRE);
}

static bool wanted;

unsigned long long traceKey() {
    if (!job.active) return 0;
    return job.key;
}

int traceVersion(bool &finished) {
    wanted=true;
    finished=__atomic_load_n(&job.finished,__ATOMIC_ACQUIRE);
    pthread_mutex_lock(&job.lock);
    int version=job.shown=job.version;
    pthread_mutex_unlock(&job.lock);
    return version;
}

void retireTrace() {
    if (!wanted) stopTrace();
    wanted=false;
}

bool traceScene(TraceScene &source,double preview) {
    wanted=true;
    unsigned long long content,lighting,key=fingerprint(source,content,lighting);
    if (job.active && key==job.key) return job.version>0 || job.previewed;
    stopTrace();
    if (!source.faces.count || !prepare(source)) return false;
    if (content!=job.content) clearLightCache();
    job.content=content;
    if (job.graphics) job.stage=&stageFor(source,content,lighting);
    if (job.graphics && !source.overhead) {
        job.picture=liveGraphics(source,content,*job.stage,true,liveChange());
        if (!job.picture) return false;
        job.frontWidth=source.width;job.frontHeight=source.height;
        job.previewed=true;
    } else if (preview>0) {
        TraceScene &view=job.scene;
        double pixels=(double)view.width*view.height,reduction=pixels>preview ? sqrt(preview/pixels) : 1;
        view.width=(int)(source.width*reduction);view.height=(int)(source.height*reduction);
        view.camera.scale*=reduction;view.camera.offsetX*=reduction;view.camera.offsetY*=reduction;
        drawLive(view,content,lighting,3);
        unsigned *swap=job.front;job.front=job.image;job.image=swap;
        job.picture=job.front;
        job.frontWidth=view.width;job.frontHeight=view.height;
        view.width=source.width;view.height=source.height;view.camera=source.camera;
        memset(job.pixels,0,sizeof(Pixel)*job.count);
        job.previewed=true;
    }
    static int limit;
    limit=app.touch || source.overhead ? 48 : source.ceilings ? 192 : 128;
    job.key=key;
    job.active=pthread_create(&job.thread,nullptr,refineSettled,&limit)==0;
    return job.previewed;
}

struct PaintJob {
    unsigned *target;
    const unsigned *image;
    int stride,width,height,wide,high;
};

static PaintJob painted;

static void paintRows(int first,int last) {
    auto [target,image,stride,width,height,wide,high]=painted;
    bool enlarged=wide!=width || high!=height;
    int stepX=(int)(((long long)width<<16)/wide),stepY=(int)(((long long)height<<16)/high);
    auto mix=[](unsigned a,unsigned b,unsigned f) {
        unsigned rb=((a&0xff00ff)*(256-f)+(b&0xff00ff)*f)>>8&0xff00ff;
        return rb|((((a>>8&0xff00ff)*(256-f)+(b>>8&0xff00ff)*f)>>8&0xff00ff)<<8);
    };
    for (int y=first;y<last;++y) {
        int v=y*stepY+stepY/2-32768;
        if (v<0) v=0;
        int row=v>>16,below=row+1<height ? row+1 : row;
        const unsigned *upper=image+row*width,*lower=image+below*width;
        for (int x=0;x<wide;++x) {
            unsigned s;
            if (enlarged) {
                int u=x*stepX+stepX/2-32768;
                if (u<0) u=0;
                int column=u>>16,next=column+1<width ? column+1 : column;
                unsigned f=(unsigned)(u>>8&255);
                s=mix(mix(upper[column],upper[next],f),mix(lower[column],lower[next],f),(unsigned)(v>>8&255));
            } else s=image[y*width+x];
            unsigned d=target[y*stride+x];
            unsigned keep=255-(s>>24);
            unsigned rb=(d&0xff00ff)*keep+0x800080,g=(d>>8&0xff)*keep+0x80;
            rb=(rb+(rb>>8&0xff00ff))>>8&0xff00ff;
            g=(g+(g>>8))>>8&0xff;
            target[y*stride+x]=0xff000000u|(rb+(s&0xff00ff))|((g<<8)+(s&0xff00));
        }
    }
}

static void paint(cairo_surface_t *out,const unsigned *image,int width,int height,Rect area) {
    int stride=cairo_image_surface_get_stride(out)/4;
    painted={(unsigned *)cairo_image_surface_get_data(out)+(int)area.y*stride+(int)area.x,image,stride,width,height,(int)area.w,(int)area.h};
    spread(painted.high,32,paintRows);
}

bool simulatesQuickly() {return graphicsReady();}

bool drawTrace(cairo_surface_t *out,Rect area) {
    pthread_mutex_lock(&job.lock);
    bool ready=job.version>0 || job.previewed;
    if (ready) {
        paint(out,job.picture,job.frontWidth,job.frontHeight,area);
        job.shown=job.version;
    }
    pthread_mutex_unlock(&job.lock);
    return ready;
}

bool liveScene(TraceScene &source,cairo_surface_t *out,Rect area) {
    stopTrace();
    if (!source.faces.count) return false;
    unsigned long long content,lighting;
    fingerprint(source,content,lighting);
    if (graphicsReady()) {
        const unsigned *image=liveGraphics(source,content,stageFor(source,content,lighting),false,liveChange());
        if (image) paint(out,image,source.width,source.height,area);
        return image;
    }
    if (!allocate(source.width*source.height)) return false;
    TraceScene &view=job.scene;
    view.width=source.width;view.height=source.height;view.camera=source.camera;view.light=source.light;
    view.ceilings=source.ceilings;view.overhead=source.overhead;
    drawLive(source,content,lighting,1);
    paint(out,job.image,job.scene.width,job.scene.height,area);
    return true;
}

bool tracePicture(TraceScene &source,cairo_surface_t *out,Rect area,int samples) {
    stopTrace();
    if (!source.faces.count || !prepare(source)) return false;
    unsigned long long content,lighting;
    fingerprint(source,content,lighting);
    if (content!=job.content) clearLightCache();
    job.content=content;
    if (job.graphics) {
        if (!prepareGraphics(job.scene,content,stageFor(source,content,lighting),false)) return false;
        double spent;
        if (app.exporting) samples*=8;
        for (int first=0;first<samples;first+=4) {
            sampleGraphics(first,samples-first<4 ? samples-first : 4,0,job.scene.height,spent);
            if (exportProgress) exportProgress((double)first/samples);
        }
        const unsigned *image=developGraphics(samples);
        if (image) paint(out,image,job.scene.width,job.scene.height,area);
        return image;
    }
    job.view=viewOf(job.scene);
    buildTree(job.scene,job.tree,0,job.scene.faces.count);
    timespec start,now;
    clock_gettime(CLOCK_MONOTONIC,&start);
    double allowance=app.touch ? 3.5 : 7;
    job.passes=0;
    while (job.passes<samples) {
        spread(job.scene.height,4,tracePass);
        ++job.passes;
        clock_gettime(CLOCK_MONOTONIC,&now);
        double elapsed=now.tv_sec-start.tv_sec+(now.tv_nsec-start.tv_nsec)*1e-9;
        if (exportProgress) exportProgress(fmin(1,fmax(elapsed/allowance,(double)job.passes/samples)));
        if (elapsed>allowance && job.passes>=4) break;
    }
    develop();
    paint(out,job.image,job.scene.width,job.scene.height,area);
    if (app.exporting) releaseBuffers();
    return true;
}
