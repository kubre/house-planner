struct TraceWorld {
    metal::raytracing::primitive_acceleration_structure fixed,moving;
    device const int *order,*starts;
};

inline bool visibleFace(thread const TraceView &s,int face,int ignore,Vec p,Vec direction) {
    unsigned finish=s.faces[face].color>>24;
    TraceLayer layer=s.faces[face].layer;
    if ((ignore&IgnoreShaft && layer==ShaftLayer) || (ignore&IgnoreCanopy && layer==CanopyLayer) ||
        (ignore&IgnoreGlass && finish==GlassSurface) || (ignore&IgnoreLights && finish==LightSurface)) return false;
    return !s.faces[face].leaf || (!(ignore&IgnoreLeaves) && leafOpaque(s,face,p,direction));
}

inline bool castPart(thread const TraceView &s,metal::raytracing::primitive_acceleration_structure part,device const int *order,device const int *starts,Vec origin,Vec direction,float limit,int ignore,bool any,thread Hit &hit) {
    using namespace metal::raytracing;
    metal::float3 start(origin.x,origin.y,origin.z),along(direction.x,direction.y,direction.z);
    intersection_params options;
    options.assume_geometry_type(geometry_type::triangle);
    options.accept_any_intersection(any);
    intersection_query<triangle_data> q;
    q.reset(ray(start,along,0,limit),part,options);
    while (q.next()) {
        int face=order[starts[q.get_candidate_geometry_id()]+q.get_candidate_primitive_id()];
        if (visibleFace(s,face,ignore,origin+direction*q.get_candidate_triangle_distance(),direction)) q.commit_triangle_intersection();
    }
    if (q.get_committed_intersection_type()!=intersection_type::triangle) return false;
    hit.distance=q.get_committed_distance();
    hit.face=order[starts[q.get_committed_geometry_id()]+q.get_committed_primitive_id()];
    if (any || !(ignore&TopSurface)) return true;
    constexpr float shared=.0005f;
    float nearest=hit.distance;
    intersection_params every;
    every.assume_geometry_type(geometry_type::triangle);
    every.force_opacity(forced_opacity::non_opaque);
    q.reset(ray(start,along,metal::max(nearest-shared,0.f),nearest+shared),part,every);
    while (q.next()) {
        int face=order[starts[q.get_candidate_geometry_id()]+q.get_candidate_primitive_id()];
        float distance=q.get_candidate_triangle_distance();
        if (face>hit.face && visibleFace(s,face,ignore,origin+direction*distance,direction)) {hit.face=face;hit.distance=distance;}
    }
    return true;
}

bool cast(thread const TraceView &s,thread const TraceWorld &w,Vec origin,Vec direction,float limit,int ignore,bool any,thread Hit &hit) {
    hit.distance=limit;hit.face=-1;
    if (limit<=0) return false;
    bool found=castPart(s,w.fixed,w.order,w.starts,origin,direction,limit,ignore,any,hit);
    if ((found && any) || is_null_primitive_acceleration_structure(w.moving)) return found;
    Hit other;
    if (!castPart(s,w.moving,w.order,w.starts+2,origin,direction,found ? hit.distance : limit,ignore,any,other)) return found;
    hit=other;
    return true;
}

struct TracePass {
    int first,count,samples,passes;
    int level,step;
    float tolerance,change;
};

struct ToneState {
    Vec balance;
    float exposure;
};

struct Tally {
    metal::atomic_float sum[3];
    metal::atomic_int bins[128],total;
};

struct Surface {
    metal::packed_float3 place;
    metal::packed_short2 facing;
};

using metal::float2;
using metal::float3;
using metal::float4;
using metal::half3;
using metal::half4;
using metal::uint2;

#define SCENE constant TraceView &input [[buffer(0)]],constant TracePass &task [[buffer(1)]]
#define WORLD metal::raytracing::primitive_acceleration_structure fixed [[buffer(2)]],metal::raytracing::primitive_acceleration_structure moving [[buffer(3)]],device const int *order [[buffer(4)]],device const int *starts [[buffer(5)]]
#define PIXELS device float4 *light [[buffer(6)]],device float4 *albedo [[buffer(7)]],device float4 *normal [[buffer(8)]],device float4 *place [[buffer(9)]]

inline float3 wide(Vec v) {return float3(v.x,v.y,v.z);}
inline Vec narrow(float3 v) {return {v.x,v.y,v.z};}

kernel void bakeProbes(SCENE,WORLD,device Probe *next [[buffer(6)]],uint i [[thread_position_in_grid]]) {
    TraceView s=input;
    TraceWorld w={fixed,moving,order,starts};
    next[i]=probeAt(s,w,(int)i,task.samples);
}

struct PixelSum {
    float4 light,albedo,normal,place;
};

inline void addSample(thread PixelSum &sum,TraceSample s,float weight) {
    if (s.background) {sum.place.w+=s.shade*weight;return;}
    sum.light+=float4(wide(s.light),0)*weight;
    sum.albedo+=float4(wide(s.albedo),1)*weight;
    sum.normal+=float4(wide(s.normal),s.sky)*weight;
    sum.place+=float4(wide(s.place),0)*weight;
}

inline void settle(thread PixelSum &sum,device float &shade) {
    float solid=sum.albedo.w;
    shade=solid<.999f ? sum.place.w/(1-solid) : 1;
    if (solid>0) sum.light/=solid;
}

kernel void livePixels(SCENE,WORLD,PIXELS,device float *shade [[buffer(10)]],uint2 at [[thread_position_in_grid]]) {
    TraceView s=input;
    TraceWorld w={fixed,moving,order,starts};
    PixelSum sum={};
    addSample(sum,livePixel(s,w,at.x+.5f,at.y+.5f),1);
    int i=at.y*s.width+at.x;
    settle(sum,shade[i]);
    light[i]=sum.light;albedo[i]=sum.albedo;normal[i]=sum.normal;place[i]=sum.place;
}

inline bool liveEdge(thread const TraceView &s,device const float4 *light,device const float4 *albedo,device const float4 *normal,device const float4 *place,int x,int y) {
    int i=y*s.width+x;
    float solid=albedo[i].w,sky=normal[i].w,cell=1/s.camera.scale;
    float distance=s.camera.perspective ? metal::length(place[i].xyz-wide(cameraPosition(s.camera))) : 1;
    float before=luminance(narrow(light[i].xyz*albedo[i].xyz));
    for (int k=0;k<4;++k) {
        int u=x+(k==0)-(k==1),v=y+(k==2)-(k==3);
        if (u<0 || v<0 || u>=s.width || v>=s.height) continue;
        int j=v*s.width+u;
        if (solid!=albedo[j].w || sky!=normal[j].w) return true;
        if (solid==0) {
            if (metal::abs(place[i].w-place[j].w)>.12f) return true;
            continue;
        }
        if (sky>0) continue;
        float after=luminance(narrow(light[j].xyz*albedo[j].xyz));
        if (metal::dot(normal[i].xyz,normal[j].xyz)<.9f ||
            metal::abs(metal::dot(normal[i].xyz,place[j].xyz-place[i].xyz))>cell*distance*4+.01f ||
            metal::abs(before-after)>.25f*(before+after)+.015f) return true;
    }
    return false;
}

kernel void findEdges(SCENE,PIXELS,device unsigned char *edges [[buffer(10)]],uint2 at [[thread_position_in_grid]]) {
    TraceView s=input;
    edges[at.y*s.width+at.x]=liveEdge(s,light,albedo,normal,place,(int)at.x,(int)at.y);
}

kernel void refineEdges(SCENE,WORLD,PIXELS,device float *shade [[buffer(10)]],device const unsigned char *edges [[buffer(11)]],uint2 at [[thread_position_in_grid]]) {
    TraceView s=input;
    int i=at.y*s.width+at.x;
    if (!edges[i]) return;
    TraceWorld w={fixed,moving,order,starts};
    constexpr float2 places[]={{.375f,.125f},{.875f,.375f},{.625f,.875f},{.125f,.625f}};
    PixelSum sum={};
    for (int k=0;k<4;++k) addSample(sum,livePixel(s,w,at.x+places[k].x,at.y+places[k].y),.25f);
    settle(sum,shade[i]);
    light[i]=sum.light;albedo[i]=sum.albedo;normal[i]=sum.normal;place[i]=sum.place;
}

kernel void tracePixels(SCENE,WORLD,PIXELS,uint2 at [[thread_position_in_grid]]) {
    TraceView s=input;
    TraceWorld w={fixed,moving,order,starts};
    at.y+=task.step;
    int i=at.y*s.width+at.x;
    PixelSum sum={};
    float square=0;
    for (int k=0;k<task.samples;++k) {
        TraceSample sample=samplePixel(s,w,(int)at.x,(int)at.y,task.first+k);
        addSample(sum,sample,1);
        if (!sample.background) {float value=luminance(sample.light);square+=value*value;}
    }
    sum.light.w=square;
    if (task.first) {sum.light+=light[i];sum.albedo+=albedo[i];sum.normal+=normal[i];sum.place+=place[i];}
    light[i]=sum.light;albedo[i]=sum.albedo;normal[i]=sum.normal;place[i]=sum.place;
}

inline metal::short2 packNormal(float3 n) {
    n/=metal::abs(n.x)+metal::abs(n.y)+metal::abs(n.z);
    float2 p=n.z>=0 ? n.xy : (1-metal::abs(n.yx))*metal::select(float2(-1),float2(1),n.xy>=0);
    return metal::short2(metal::round(p*32767));
}

inline float3 unpackNormal(metal::short2 packed) {
    float2 p=float2(packed)/32767;
    float3 n(p,1-metal::abs(p.x)-metal::abs(p.y));
    if (n.z<0) n.xy=(1-metal::abs(n.yx))*metal::select(float2(-1),float2(1),n.xy>=0);
    return metal::normalize(n);
}

kernel void startFilter(SCENE,PIXELS,device float4 *filtered [[buffer(10)]],device float *shade [[buffer(11)]],device Surface *surfaces [[buffer(12)]],uint i [[thread_position_in_grid]]) {
    float solid=albedo[i].w,open=task.passes-solid;
    shade[i]=open>.001f ? place[i].w/open : 1;
    if (solid<=0) {filtered[i]=0;surfaces[i].facing=metal::short2(-32768);return;}
    float inverse=1/solid;
    float3 mean=light[i].xyz*inverse;
    float value=luminance(narrow(mean)),variance=light[i].w*inverse-value*value;
    filtered[i]=float4(mean,metal::max(variance,0.f)*inverse);
    bool plain=normal[i].w<=0;
    float3 n=normal[i].xyz;
    surfaces[i].place=place[i].xyz*inverse;
    surfaces[i].facing=plain ? packNormal(metal::dot(n,n)>1e-12f ? metal::normalize(n) : float3(0,0,1)) : metal::short2(-32768);
}

inline bool plain(Surface s) {return metal::short2(s.facing).x!=-32768;}

kernel void guideFilter(SCENE,device const float4 *filtered [[buffer(6)]],device const Surface *surfaces [[buffer(7)]],device float2 *guide [[buffer(8)]],uint2 at [[thread_position_in_grid]]) {
    int width=input.width,height=input.height,i=at.y*width+at.x,radius=task.step==1 ? 3 : 1;
    Surface centre=surfaces[i];
    if (!plain(centre)) return;
    float3 n=unpackNormal(centre.facing),sum=0;
    for (int v=metal::max((int)at.y-radius,0);v<=metal::min((int)at.y+radius,height-1);++v)
        for (int u=metal::max((int)at.x-radius,0);u<=metal::min((int)at.x+radius,width-1);++u) {
            int j=v*width+u;
            Surface other=surfaces[j];
            if (!plain(other) || metal::dot(unpackNormal(other.facing),n)<.9f) continue;
            sum+=float3(luminance(narrow(filtered[j].xyz)),filtered[j].w,1);
        }
    guide[i]=sum.xy/metal::max(sum.z,1.f);
}

kernel void filterPixels(SCENE,device const float4 *filtered [[buffer(6)]],device const Surface *surfaces [[buffer(7)]],device const float2 *guide [[buffer(8)]],
                         device float4 *work [[buffer(9)]],device const float *shade [[buffer(10)]],device float *shadeWork [[buffer(11)]],
                         device const float4 *albedo [[buffer(12)]],uint2 at [[thread_position_in_grid]]) {
    constexpr float kernelWeight[]={.375f,.25f,.0625f};
    int width=input.width,height=input.height,x=at.x,y=at.y,i=y*width+x,step=task.step;
    float solid=albedo[i].w,passes=task.passes;
    shadeWork[i]=1;
    if (passes-solid>.001f) {
        float total=0,sum=0;
        for (int b=-2;b<=2;++b) for (int a=-2;a<=2;++a) {
            int u=x+a*step,v=y+b*step;
            if (u<0 || v<0 || u>=width || v>=height) continue;
            int j=v*width+u;
            float open=passes-albedo[j].w;
            if (open<=.001f) continue;
            float weight=kernelWeight[metal::abs(a)]*kernelWeight[metal::abs(b)]*open;
            total+=weight;sum+=weight*shade[j];
        }
        if (total>0) shadeWork[i]=sum/total;
    }
    Surface centre=surfaces[i];
    if (!plain(centre)) {work[i]=filtered[i];return;}
    float3 n=unpackNormal(centre.facing),p=centre.place;
    float mean=guide[i].x;
    float tolerance=1/(task.tolerance*metal::sqrt(guide[i].y)+.004f*mean+1e-5f);
    ViewCamera camera=input.camera;
    float distance=camera.perspective ? metal::length(p-float3(camera.x,camera.y,camera.z)) : 1;
    float reach=1/(distance*step*1.6f/camera.scale+.004f);
    float4 sum=0;
    float total=0;
    for (int b=-2;b<=2;++b) for (int a=-2;a<=2;++a) {
        int u=x+a*step,v=y+b*step;
        if (u<0 || v<0 || u>=width || v>=height) continue;
        int j=v*width+u;
        Surface other=surfaces[j];
        if (!plain(other)) continue;
        float weight=kernelWeight[metal::abs(a)]*kernelWeight[metal::abs(b)];
        if (a || b) {
            float turn=metal::dot(n,unpackNormal(other.facing));
            if (turn<.5f) continue;
            turn*=turn;turn*=turn;turn*=turn;turn*=turn;turn*=turn;
            float away=metal::abs(metal::dot(n,float3(other.place)-p))*reach;
            float change=metal::abs(guide[j].x-mean)*tolerance;
            float fade=1+.25f*(away+change);
            fade*=fade;
            weight*=turn/(fade*fade);
        }
        sum+=filtered[j]*float4(weight,weight,weight,weight*weight);
        total+=weight;
    }
    if (step==1 && total<.3f)
        for (int v=metal::max(y-1,0);v<=metal::min(y+1,height-1);++v) for (int u=metal::max(x-1,0);u<=metal::min(x+1,width-1);++u) {
            int j=v*width+u;
            if (!plain(surfaces[j])) continue;
            sum+=filtered[j]*float4(.1f,.1f,.1f,.01f);
            total+=.1f;
        }
    work[i]=sum/float4(total,total,total,total*total);
}

kernel void keepLive(SCENE,device const float4 *light [[buffer(6)]],device const float4 *albedo [[buffer(7)]],device half4 *kept [[buffer(8)]],uint i [[thread_position_in_grid]]) {
    float solid=albedo[i].w;
    kept[i]=solid>0 ? half4(half3(metal::min(light[i].xyz/solid,60000.f)),1) : half4(0);
}

kernel void joinLive(SCENE,device float4 *filtered [[buffer(6)]],device const half4 *kept [[buffer(7)]],uint i [[thread_position_in_grid]]) {
    if (kept[i].w>0) filtered[i].xyz=metal::mix(float3(kept[i].xyz),filtered[i].xyz,task.passes/(task.passes+8.f));
}

kernel void clearTally(device int *tally [[buffer(0)]],uint i [[thread_position_in_grid]]) {tally[i]=0;}

kernel void measureBalance(SCENE,device const float4 *filtered [[buffer(6)]],device const float4 *albedo [[buffer(7)]],device const float4 *normal [[buffer(8)]],
                           device Tally &tally [[buffer(9)]],uint k [[thread_position_in_grid]]) {
    int i=k*task.step;
    if (albedo[i].w<=0 || normal[i].w>0) return;
    float3 c=filtered[i].xyz;
    c/=luminance(narrow(c))+.02f;
    for (int a=0;a<3;++a) metal::atomic_fetch_add_explicit(&tally.sum[a],c[a]*.001f,metal::memory_order_relaxed);
}

kernel void solveBalance(SCENE,device Tally &tally [[buffer(6)]],device ToneState &tone [[buffer(7)]],uint i [[thread_position_in_grid]]) {
    Vec sum={metal::atomic_load_explicit(&tally.sum[0],metal::memory_order_relaxed),metal::atomic_load_explicit(&tally.sum[1],metal::memory_order_relaxed),metal::atomic_load_explicit(&tally.sum[2],metal::memory_order_relaxed)};
    float strength=input.light==Daylight ? .65f : .5f,size=luminance(sum);
    Vec next={sum.x>0 ? metal::pow(size/sum.x,strength) : 1,sum.y>0 ? metal::pow(size/sum.y,strength) : 1,sum.z>0 ? metal::pow(size/sum.z,strength) : 1};
    next*=1/luminance(next);
    tone.balance=tone.balance*(1-task.change)+next*task.change;
}

inline float3 developed(device const float4 *filtered,device const float4 *albedo,device const float4 *normal,ToneState tone,int i) {
    float solid=albedo[i].w;
    return solid>0 ? filtered[i].xyz*(albedo[i].xyz/solid)*(normal[i].w>0 ? float3(1) : wide(tone.balance)) : float3(0);
}

kernel void measureExposure(SCENE,device const float4 *filtered [[buffer(6)]],device const float4 *albedo [[buffer(7)]],device const float4 *normal [[buffer(8)]],
                            device Tally &tally [[buffer(9)]],device const ToneState &tone [[buffer(10)]],uint k [[thread_position_in_grid]]) {
    int i=k*task.step;
    if (albedo[i].w<=0 || normal[i].w>0) return;
    float value=metal::sqrt(luminance(narrow(developed(filtered,albedo,normal,tone,i)))*luminance(narrow(filtered[i].xyz))*.34f);
    int bin=metal::clamp((int)((metal::log2(value+1e-5f)+14)*6),0,127);
    metal::atomic_fetch_add_explicit(&tally.bins[bin],1,metal::memory_order_relaxed);
    metal::atomic_fetch_add_explicit(&tally.total,1,metal::memory_order_relaxed);
}

kernel void solveExposure(SCENE,device Tally &tally [[buffer(6)]],device ToneState &tone [[buffer(7)]],uint i [[thread_position_in_grid]]) {
    int total=metal::atomic_load_explicit(&tally.total,metal::memory_order_relaxed);
    float next=input.light==Night ? 4 : 1;
    if (total) {
        float sum=0,part=0;
        int low=(int)(total*.12f),high=(int)(total*.9f),seen=0;
        for (int k=0;k<128;++k) {
            int count=metal::atomic_load_explicit(&tally.bins[k],metal::memory_order_relaxed);
            int from=metal::max(seen,low),to=metal::min(seen+count,high);
            seen+=count;
            if (to>from) {sum+=(to-from)*(k+.5f);part+=to-from;}
        }
        next=input.overhead ? 1 : exposureTarget(input.light,input.indoors,input.camera.perspective)/(metal::exp2(sum/part/6-14)+1e-4f);
    }
    tone.exposure+=(next-tone.exposure)*task.change;
}

kernel void findGlow(SCENE,device const float4 *filtered [[buffer(6)]],device const float4 *albedo [[buffer(7)]],device const float4 *normal [[buffer(8)]],
                     device const ToneState &tone [[buffer(9)]],device half4 *glow [[buffer(10)]],uint2 at [[thread_position_in_grid]]) {
    int width=input.width,height=input.height,across=(width+3)/4;
    float3 sum=0;
    for (int b=0;b<4;++b) for (int a=0;a<4;++a) {
        int u=at.x*4+a,v=at.y*4+b;
        if (u>=width || v>=height) continue;
        float3 c=developed(filtered,albedo,normal,tone,v*width+u)*tone.exposure;
        float value=luminance(narrow(c));
        if (value>1) sum+=c*((value<8 ? value-1 : 7)/value);
    }
    glow[at.y*across+at.x]=half4(half3(sum/16),0);
}

kernel void blurGlow(SCENE,device const half4 *glow [[buffer(6)]],device half4 *work [[buffer(7)]],uint2 at [[thread_position_in_grid]]) {
    int width=(input.width+3)/4,height=(input.height+3)/4;
    float3 sum=0;
    float total=0;
    for (int i=-9;i<=9;++i) {
        int u=task.step ? at.x : at.x+i,v=task.step ? at.y+i : at.y;
        if (u<0 || v<0 || u>=width || v>=height) continue;
        float weight=metal::exp(-i*i*.035f);
        sum+=float3(glow[v*width+u].xyz)*weight;total+=weight;
    }
    work[at.y*width+at.x]=half4(half3(sum/total),0);
}

kernel void finishPixels(SCENE,device const float4 *filtered [[buffer(6)]],device const float4 *albedo [[buffer(7)]],device const float4 *normal [[buffer(8)]],
                         device const ToneState &tone [[buffer(9)]],device const half4 *glow [[buffer(10)]],device const float *shade [[buffer(11)]],
                         device unsigned *image [[buffer(12)]],uint2 at [[thread_position_in_grid]]) {
    int width=input.width,across=(width+3)/4,down=(input.height+3)/4,x=at.x,y=at.y,i=y*width+x;
    float cover=albedo[i].w/task.passes;
    float3 c=developed(filtered,albedo,normal,tone,i)*tone.exposure;
    float u=metal::max((x+.5f)*.25f-.5f,0.f),v=metal::max((y+.5f)*.25f-.5f,0.f);
    int a=(int)u,b=(int)v,right=metal::min(a+1,across-1),below=metal::min(b+1,down-1);
    float3 top=metal::mix(float3(glow[b*across+a].xyz),float3(glow[b*across+right].xyz),u-a);
    float3 low=metal::mix(float3(glow[below*across+a].xyz),float3(glow[below*across+right].xyz),u-a);
    c+=metal::mix(top,low,v-b)*.14f;
    image[i]=finishedPixel(narrow(c),cover,shade[i],input.overhead,x,y);
}
