#include "trace_rays.h"

static constexpr int firstSamples=48;
static constexpr int stageLimit=4;
static LightStage stages[stageLimit];
static int visits;
static LightStage *current;
static unsigned long long currentContent;
static bool stalePick;

struct Bake {
    TraceView view;
    LightStage *stage;
    int samples,first;
};

static Bake bake;

static void bakeRows(int first,int last) {
    TraceWorld world={&bake.stage->tree,nullptr};
    for (int i=first+bake.first;i<last+bake.first;++i) bake.stage->next[i]=probeAt(bake.view,world,i,bake.samples);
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

static void illuminateStage(const TraceView &view,LightStage &stage,int least,void (*share)(int,int,void (*)(int,int))) {
    bake.view=view;bake.stage=&stage;
    int count=stage.probes.count;
    do {
        int parts=stage.progress<1 ? 1 : stage.progress<3 ? 2 : 4,part=stage.progress-parts+1;
        bake.samples=firstSamples*parts;
        bake.first=(int)((long long)count*part/parts);
        share((int)((long long)count*(part+1)/parts)-bake.first,24,bakeRows);
        ++stage.progress;
        if (part+1==parts) {
            stage.probes=stage.next;
            bake.view.probes={stage.probes.data,stage.probes.count};
        }
    } while (stage.progress<least);
}

LightStage &stageFor(const TraceScene &s,unsigned long long content,unsigned long long lighting) {
    LightStage *stage=nullptr;
    for (LightStage &held:stages) if (held.used && held.lighting==lighting && samePlan(held.plan,*s.plan)) stage=&held;
    if (!stage) {
        stage=stages;
        for (LightStage &held:stages) if (held.used<stage->used) stage=&held;
        stage->content=0;stage->lighting=lighting;stage->plan=*s.plan;
        placeProbes(s,*stage);
    }
    stage->used=++visits;
    current=stage;currentContent=content;
    stalePick=true;
    return *stage;
}

static void buildTrees(const TraceScene &s,LightStage &stage,unsigned long long content) {
    if (stage.content!=content) buildTree(s,stage.tree,0,s.movers);
    stage.content=content;
    stage.moving.nodes.count=0;
    if (s.movers<s.faces.count) buildTree(s,stage.moving,s.movers,s.faces.count-s.movers);
    stalePick=false;
}

LightStage &lightStage(const TraceScene &s,TraceView &view,unsigned long long content,unsigned long long lighting,int least,void (*share)(int,int,void (*)(int,int))) {
    LightStage *stage=&stageFor(s,content,lighting);
    buildTrees(s,*stage,content);
    view.grids={stage->grids.data,stage->grids.count};
    view.probes={stage->probes.data,stage->probes.count};
    if (stage->progress<litProgress) illuminateStage(view,*stage,least,share);
    view.probes={stage->probes.data,stage->probes.count};
    return *stage;
}

int livePick(const TraceScene &s,double x,double y,Position &place) {
    if (!current) return -1;
    if (stalePick) buildTrees(s,*current,currentContent);
    Vec origin,direction;
    TraceView view=viewOf(s);
    TraceWorld world={&current->tree,&current->moving};
    cameraRay(view.camera,(float)x,(float)y,origin,direction);
    Hit hit;
    if (!cast(view,world,origin,direction,5000,(throughShaft(view,origin,direction) ? 0 : IgnoreShaft)|IgnoreCanopy|IgnoreGlass,false,hit)) return -1;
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
