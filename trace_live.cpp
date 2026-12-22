#include "trace_rays.h"

static constexpr int firstSamples=48,wholeProgress=7;
static constexpr int stageLimit=4;
static LightStage stages[stageLimit];
static int visits;
static const LightStage *current;

static const Vec axes[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};

static bool castAll(const TraceScene &s,const LightStage &stage,Vec origin,Vec direction,float limit,int ignore,bool any,Hit &hit) {
    bool found=cast(s,stage.tree,origin,direction,limit,ignore,any,hit);
    if ((found && any) || !stage.moving.nodes.count) return found;
    Hit other;
    if (!cast(s,stage.moving,origin,direction,found ? hit.distance : limit,ignore,any,other)) return found;
    hit=other;
    return true;
}

static int zoneAt(const TraceScene &s,Vec p,int zone) {
    auto holds=[&](const RoomLight &z) {
        return p.x>z.x && p.y>z.y && p.x<z.x+z.width && p.y<z.y+z.depth && p.z>z.base-.6f && p.z<z.base+9.6f;
    };
    if (zone>0 && zone<=s.zones.count && holds(s.zones[zone-1])) return zone;
    for (int i=0;i<s.zones.count;++i) if (holds(s.zones[i])) return i+1;
    return 0;
}

static Vec storedLight(const TraceScene &s,const LightStage &stage,Vec p,Vec n,int zone,float *sky=nullptr) {
    const ProbeGrid &grid=stage.grids[zoneAt(s,p+n*.3f,zone)];
    const Vec surface=p;
    p+=n*(.34f*fminf(grid.step.x,1.5f));
    const float place[]={(p.x-grid.start.x)/grid.step.x,(p.y-grid.start.y)/grid.step.y,(p.z-grid.start.z)/grid.step.z};
    const int size[]={grid.wide,grid.deep,grid.high};
    int cell[3];
    float part[3];
    for (int i=0;i<3;++i) {
        float at=place[i]<0 ? 0 : place[i]>size[i]-1 ? size[i]-1 : place[i];
        cell[i]=(int)at;
        if (cell[i]>size[i]-2) cell[i]=size[i]-2;
        part[i]=at-cell[i];
    }
    int x=n.x>0 ? 0 : 1,y=n.y>0 ? 2 : 3,z=n.z>0 ? 4 : 5;
    float a=n.x*n.x,b=n.y*n.y,c=n.z*n.z;
    Vec sum={};
    float total=0,open=0;
    for (int i=0;i<8;++i) {
        int u=i&1,v=i>>1&1,w=i>>2;
        const Probe &probe=stage.probes[grid.first+((cell[2]+w)*grid.deep+cell[1]+v)*grid.wide+cell[0]+u];
        float weight=(u ? part[0] : 1-part[0])*(v ? part[1] : 1-part[1])*(w ? part[2] : 1-part[2])*probe.weight;
        if (weight<=0) continue;
        const float away[]={surface.x-grid.start.x-(cell[0]+u)*grid.step.x,surface.y-grid.start.y-(cell[1]+v)*grid.step.y,surface.z-grid.start.z-(cell[2]+w)*grid.step.z};
        float behind=away[0]*n.x+away[1]*n.y+away[2]*n.z;
        if (behind>-.25f) weight*=fmaxf(.002f,-behind*4);
        for (int k=0;k<3;++k) {
            float past=fabsf(away[k])-probe.reach[2*k+(away[k]<0)]-.15f;
            if (past>0) weight*=fmaxf(.002f,1-past*3);
        }
        Vec light={};
        if (a>.001f) light+=probe.light[x]*a;
        if (b>.001f) light+=probe.light[y]*b;
        if (c>.001f) light+=probe.light[z]*c;
        sum+=light*weight;
        open+=probe.sky*weight;
        total+=weight;
    }
    if (total<=0) return {};
    if (sky) *sky=open/total;
    return sum*(1/total);
}

struct Bake {
    const TraceScene *scene;
    LightStage *stage;
    int samples,first;
};

static Bake bake;

static Vec bouncedLight(const TraceScene &s,const LightStage &stage,Vec origin,Vec direction,const Hit &hit,int ignore,bool moving,Sampler &sampler) {
    const TraceFace &face=s.faces[hit.face];
    unsigned finish=face.color>>24;
    if (finish==LightSurface) return {};
    Vec p=origin+direction*hit.distance;
    Vec a={face.a.x,face.a.y,face.a.z},b={face.b.x,face.b.y,face.b.z},c={face.c.x,face.c.y,face.c.z};
    Vec n=unitOr(cross(b-a,c-a),{0,0,1});
    if (dot(n,direction)>0) n*=-1.f;
    Vec facing=n;
    Material m=materialAt(s,face,p,facing,.5f,false);
    m.shine=0;
    Incoming direct={};
    if (moving) {
        Hit blocked;
        Vec sun={s.sun.x,s.sun.y,s.sun.z};
        float slope=dot(n,sun);
        if (s.sun.z>0 && slope>0 && !castAll(s,stage,nudge(p,n),sun,2000,(ignore&~IgnoreCanopy)|IgnoreGlass,true,blocked))
            direct.diffuse=climateOf(s).sun*(slope*.31830989f);
    } else direct=directLight(s,stage.tree,p,n,n,direction*-1.f,m,face.zone,ignore,OneLight,sampler);
    Vec light=m.glow+m.colour*(direct.diffuse+storedLight(s,stage,p,n,face.zone));
    float value=luminance(light),most=s.light==Night ? 3.f : s.ceilings ? 4.f : 9.f;
    return value>most ? light*(most/value) : light;
}

static void bakeRows(int first,int last) {
    first+=bake.first;last+=bake.first;
    const TraceScene &s=*bake.scene;
    const LightStage &stage=*bake.stage;
    constexpr int ignore=IgnoreShaft;
    int grid=0;
    for (int i=first;i<last;++i) {
        while (i>=stage.grids[grid].first+stage.grids[grid].count) ++grid;
        const ProbeGrid &g=stage.grids[grid];
        int at=i-g.first;
        Vec p={g.start.x+at%g.wide*g.step.x,g.start.y+at/g.wide%g.deep*g.step.y,g.start.z+at/(g.wide*g.deep)*g.step.z};
        const RoomLight *room=grid ? &s.zones[grid-1] : nullptr;
        bool portal=s.ceilings && room && room->enclosed && room->openingCount;
        Probe probe={};
        Vec near[6]={};
        float reach=0,sky=0;
        const Material matte={{1,1,1},{},1,0,false,false,false,false};
        for (int j=0;j<bake.samples;++j) {
            float rise=1-(2*j+1.f)/bake.samples,flat=sqrtf(1-rise*rise),turn=j*2.3999632f;
            Vec direction={flat*cosf(turn),flat*sinf(turn),rise};
            Sampler sampler={(unsigned)j,0x51ed270bu,0};
            Hit hit;
            Vec light;
            if (cast(s,stage.tree,p,direction,2000,ignore|IgnoreCanopy|IgnoreGlass,false,hit)) {
                light=bouncedLight(s,stage,p,direction,hit,ignore,false,sampler);
                reach+=fminf(hit.distance,4);
            } else {
                light=portal ? (direction.z>0 ? Vec{} : climateOf(s).ground) : surrounding(s,direction);
                if (direction.z>0) sky+=4*direction.z*(s.zones.count ? studioShare(s,direction) : 1);
                reach+=4;
            }
            for (int k=0;k<6;++k) {
                float cosine=dot(direction,axes[k]);
                if (cosine>0) probe.light[k]+=light*cosine;
            }
            int k=j%6;
            sampler={(unsigned)(j/6),0x2f6b4a11u,0};
            near[k]+=directLight(s,stage.tree,p,axes[k],axes[k],axes[k],matte,grid,ignore,RoomLights,sampler).diffuse;
        }
        float scale=1.f/bake.samples;
        for (int k=0;k<6;++k) {
            Hit hit;
            probe.reach[k]=cast(s,stage.tree,p,axes[k],100,ignore|IgnoreCanopy|IgnoreGlass,false,hit) ? hit.distance : 100;
        }
        for (int k=0;k<6;++k) probe.light[k]=probe.light[k]*(4*scale)+near[k]*(6*scale);
        probe.sky=sky*scale;
        bool confined=true;
        for (float distance:probe.reach) if (distance>3.2f) confined=false;
        for (int k=0;k<6;k+=2) if (probe.reach[k]+probe.reach[k+1]<1) confined=true;
        probe.weight=confined || (!grid && zoneAt(s,p,0)) || reach*scale<1 ? .004f : 1;
        bake.stage->next[i]=probe;
    }
}

static void addGrid(LightStage &stage,Vec low,Vec high,Vec spacing) {
    ProbeGrid grid={low,{},0,0,0,stage.probes.count,0};
    auto place=[](float size,float spacing,int &count) {
        count=(int)ceilf(size/spacing)+1;
        if (count<2) count=2;
        return size/(count-1);
    };
    grid.step={place(high.x-low.x,spacing.x,grid.wide),place(high.y-low.y,spacing.y,grid.deep),place(high.z-low.z,spacing.z,grid.high)};
    grid.count=grid.wide*grid.deep*grid.high;
    stage.grids.append()=grid;
    stage.probes.resize(grid.first+grid.count);
}

static void placeProbes(const TraceScene &s,LightStage &stage) {
    stage.grids.count=stage.probes.count=0;
    Vec low={0,0,(float)s.ground+1.2f},high={(float)s.plan->plot.width,(float)depth(s.plan->plot),(float)(s.plan->floors*storeyHeight)+4};
    float spacing=fmaxf(3,fmaxf(high.x,high.y)/22);
    addGrid(stage,low+Vec{-9,-9,0},high+Vec{9,9,0},{spacing,spacing,4.4f});
    for (int i=0;i<s.zones.count;++i) {
        const RoomLight &room=s.zones[i];
        float gap=fmaxf(1.25f,fmaxf(room.width,room.depth)/18);
        float across=fminf(.95f,room.width*.3f),along=fminf(.95f,room.depth*.3f);
        addGrid(stage,{room.x+across,room.y+along,room.base+.3f},{room.x+room.width-across,room.y+room.depth-along,room.base+9},
                {gap,gap,1.45f});
    }
    memset(stage.probes.data,0,sizeof(Probe)*stage.probes.count);
    stage.next=stage.probes;
    stage.progress=0;
}

static void illuminateStage(const TraceScene &s,LightStage &stage,int least,void (*share)(int,int,void (*)(int,int))) {
    bake.scene=&s;bake.stage=&stage;
    int count=stage.probes.count;
    do {
        int parts=stage.progress<1 ? 1 : stage.progress<3 ? 2 : 4,part=stage.progress-parts+1;
        bake.samples=firstSamples*parts;
        bake.first=(int)((long long)count*part/parts);
        share((int)((long long)count*(part+1)/parts)-bake.first,24,bakeRows);
        ++stage.progress;
        if (part+1==parts) stage.probes=stage.next;
    } while (stage.progress<least);
}

LightStage &lightStage(const TraceScene &s,unsigned long long content,unsigned long long lighting,int least,void (*share)(int,int,void (*)(int,int))) {
    LightStage *stage=nullptr;
    for (LightStage &held:stages) if (held.used && held.lighting==lighting && samePlan(held.plan,*s.plan)) stage=&held;
    if (stage && stage->content!=content) {
        stage->content=content;
        buildTree(s,stage->tree,0,s.movers);
    } else if (!stage) {
        stage=stages;
        for (LightStage &held:stages) if (held.used<stage->used) stage=&held;
        stage->content=content;stage->lighting=lighting;stage->plan=*s.plan;
        buildTree(s,stage->tree,0,s.movers);
        stage->moving.nodes.count=0;
        placeProbes(s,*stage);
    }
    if (stage->progress<wholeProgress) illuminateStage(s,*stage,least,share);
    stage->used=++visits;
    stage->moving.nodes.count=0;
    if (s.movers<s.faces.count) buildTree(s,stage->moving,s.movers,s.faces.count-s.movers);
    current=stage;
    return *stage;
}

static Vec imageAlong(const TraceScene &s,const LightStage &stage,Vec p,Vec direction,int ignore) {
    Hit hit;
    if (!castAll(s,stage,p,direction,400,ignore|IgnoreCanopy|IgnoreGlass,false,hit))
        return s.camera.perspective ? skyPicture(s,direction,false) : studioLight(s,direction);
    const TraceFace &face=s.faces[hit.face];
    if (face.color>>24==LightSurface) return linear(face.color&0xffffff)*Vec{2.6f,2.1f,1.5f};
    Sampler sampler={};
    return bouncedLight(s,stage,p,direction,hit,ignore,true,sampler);
}

TraceSample livePixel(const TraceScene &s,const LightStage &stage,float x,float y) {
    const TraceCamera &c=s.camera;
    Vec origin,direction;
    cameraRay(c,x,y,origin,direction);
    TraceSample result={};
    bool shaft=throughShaft(s,origin,direction);
    int ignore=shaft ? 0 : IgnoreShaft;
    Vec through={1,1,1},light={},sun={s.sun.x,s.sun.y,s.sun.z};
    bool paned=false;
    float travelled=0;
    for (int bounce=0;bounce<6;++bounce) {
        Hit hit;
        bool found=castAll(s,stage,origin,direction,5000,ignore|IgnoreCanopy,false,hit);
        if (!found) {
            if (!c.perspective) {
                result.background=true;
                if (bounce || shaft || direction.z>=0) {result.shade=1;return result;}
                Vec p=origin+direction*(((float)s.ground-origin.z)/direction.z);
                float open=0;
                storedLight(s,stage,p,{0,0,1},0,&open);
                const ProbeGrid &yard=stage.grids[0];
                float far=fmaxf(fmaxf(yard.start.x-p.x,p.x-yard.start.x-yard.step.x*(yard.wide-1)),fmaxf(yard.start.y-p.y,p.y-yard.start.y-yard.step.y*(yard.deep-1)));
                open=clamped(fmaxf(open,(far+6)*.08f))*.88f+.12f;
                if (s.sun.z>0 && !s.zones.count)
                    open=.5f*open+(castAll(s,stage,p+Vec{0,0,.002f},sun,2000,IgnoreShaft|IgnoreCanopy,true,hit) ? 0 : .5f);
                result.shade=open;
                return result;
            }
            Vec sky=skyPicture(s,direction,!bounce);
            if (!bounce) sky*=s.light==Night ? .3f : s.light==Sunset ? .72f : 1;
            if (s.indoors) sky*=.34f;
            result.albedo={1,1,1};
            result.light=light+through*sky;
            result.normal=direction*-1.f;result.place=origin+direction*100;result.sky=true;
            return result;
        }
        const TraceFace &face=s.faces[hit.face];
        unsigned finish=face.color>>24;
        Vec p=origin+direction*hit.distance;
        travelled+=hit.distance;
        Vec a={face.a.x,face.a.y,face.a.z},b={face.b.x,face.b.y,face.b.z},d={face.c.x,face.c.y,face.c.z};
        Vec geometric=unitOr(cross(b-a,d-a),{0,0,1});
        if (dot(geometric,direction)>0) geometric*=-1.f;
        Vec n=geometric;
        if (face.curve) {
            Position rounded=roundedNormal(s.curves[face.curve-1],{p.x,p.y,p.z},{n.x,n.y,n.z});
            n={rounded.x,rounded.y,rounded.z};
        }
        Material m=materialAt(s,face,p,n,c.perspective ? travelled/(float)c.scale : (float)(1/c.scale),true);
        Vec view=direction*-1.f;
        if (dot(n,view)<.02f && !m.leaf) n=unitOr(n+view*(.03f-dot(n,view)),geometric);
        float facing=clamped(dot(n,view));
        Vec mirrored=direction-n*(2*dot(direction,n));
        if (m.glass) {
            float reflect=fresnel(.05f,facing);
            if (!paned) {
                Hit seen;
                Vec image;
                if (cast(s,stage.tree,nudge(p,geometric),mirrored,300,ignore|IgnoreCanopy|IgnoreGlass,false,seen))
                    image=linear(s.faces[seen.face].color&0xffffff)*(s.ceilings ? .3f : .8f);
                else image=s.ceilings || s.zones.count ? surrounding(s,mirrored) : skyPicture(s,mirrored,false);
                light+=through*image*reflect;
            }
            through*=Vec{.93f,.96f,.955f}*(1-reflect);
            origin=nudge(p,geometric*-1.f);
            paned=true;
            continue;
        }
        if (m.mirror) {
            through*=m.colour;
            origin=nudge(p,geometric);direction=mirrored;
            continue;
        }
        constexpr float floor=.03f;
        Vec albedo=m.metal ? Vec{1,1,1} : Vec{fmaxf(m.colour.x,floor),fmaxf(m.colour.y,floor),fmaxf(m.colour.z,floor)};
        result.albedo=through*albedo;
        light=light*Vec{1/result.albedo.x,1/result.albedo.y,1/result.albedo.z};
        result.normal=n;result.place=p;
        Vec share={1/albedo.x,1/albedo.y,1/albedo.z},outside=nudge(p,geometric);
        light+=share*m.glow;
        if (finish!=LightSurface) {
            const RoomLight *room=face.zone>0 && face.zone<=s.zones.count ? &s.zones[face.zone-1] : nullptr;
            Vec stored=storedLight(s,stage,p,n,face.zone);
            if (s.ambient && s.ambient->scale && room && room->floor==s.ambientFloor)
                stored*=1-1.5f*ambientShade(*s.ambient,{p.x,p.y,p.z-room->base},{n.x,n.y,n.z});
            Vec beam={};
            float cosine=dot(n,sun);
            if (m.leaf) cosine=cosine>0 ? .25f+.75f*cosine : .25f-.3f*cosine;
            Hit blocked;
            if (s.sun.z>0 && cosine>0 && (m.leaf || dot(geometric,sun)>0) &&
                !castAll(s,stage,m.leaf && dot(geometric,sun)<0 ? nudge(p,geometric*-1.f) : outside,sun,2000,(ignore&~IgnoreCanopy)|IgnoreGlass,true,blocked))
                beam=climateOf(s).sun*cosine;
            float reflect=m.metal ? 1 : m.shine ? fresnel(m.shine,facing)*(1-.55f*m.rough) : 0;
            Vec gloss={};
            if (reflect>0) {
                Vec image;
                if (dot(mirrored,geometric)<=0) image=stored;
                else {
                    float blur=m.metal ? 0 : clamped((.075f-reflect)*40);
                    blur=fmaxf(blur,clamped((m.rough-.1f)*6));
                    image=blur<1 ? imageAlong(s,stage,outside,mirrored,ignore)*(1-blur) : Vec{};
                    if (blur>0) image+=storedLight(s,stage,p,mirrored,face.zone)*blur;
                }
                gloss=image*(m.metal ? m.colour : Vec{1,1,1})*reflect;
                if (m.rough>.09f && luminance(beam)>0) gloss+=beam*specular(view,sun,n,m.rough,m.metal ? .9f : m.shine);
            }
            if (!m.metal) light+=share*m.colour*(stored+beam*.31830989f)*(1-reflect);
            light+=share*gloss;
        }
        if (s.indoors && !withinHome(s,p.x,p.y,p.z,.9f)) light*=.22f;
        float value=luminance(light),most=s.light==Night ? 60.f : 90.f;
        result.light=value>most ? light*(most/value) : light;
        return result;
    }
    result.albedo={1,1,1};
    result.light=light;
    result.normal=direction*-1.f;result.place=origin;
    return result;
}

int livePick(const TraceScene &s,double x,double y,Position &place) {
    if (!current) return -1;
    Vec origin,direction;
    cameraRay(s.camera,(float)x,(float)y,origin,direction);
    Hit hit;
    if (!castAll(s,*current,origin,direction,5000,(throughShaft(s,origin,direction) ? 0 : IgnoreShaft)|IgnoreCanopy|IgnoreGlass,false,hit)) return -1;
    Vec p=origin+direction*hit.distance;
    place={p.x,p.y,p.z};
    return s.faces[hit.face].zone;
}

void releaseStages() {
    current=nullptr;
    for (LightStage &stage:stages) {
        stage.tree.nodes.release();stage.tree.packs.release();stage.tree.kinds.release();
        stage.moving.nodes.release();stage.moving.packs.release();stage.moving.kinds.release();
        stage.grids.release();stage.probes.release();stage.next.release();
        stage.used=0;stage.content=0;
    }
}
