#include "trace.h"

struct Box {
    Vec low,high;
};

struct Branch {
    Box box;
    int left,right,first,count;
};

static float lesser(float a,float b) {return a<b ? a : b;}
static float greater(float a,float b) {return a>b ? a : b;}

static void include(Box &box,Vec p) {
    box.low={lesser(box.low.x,p.x),lesser(box.low.y,p.y),lesser(box.low.z,p.z)};
    box.high={greater(box.high.x,p.x),greater(box.high.y,p.y),greater(box.high.z,p.z)};
}

static void include(Box &box,const Box &other) {include(box,other.low);include(box,other.high);}

static float surface(const Box &box) {
    Vec d=box.high-box.low;
    return d.x*d.y+d.y*d.z+d.z*d.x;
}

static float axis(Vec v,int index) {return index==0 ? v.x : index==1 ? v.y : v.z;}

static constexpr Box emptyBox={{1e30f,1e30f,1e30f},{-1e30f,-1e30f,-1e30f}};

struct Builder {
    const TraceScene &scene;
    TraceTree &tree;
    int base;
    Records<Box,1> boxes;
    Records<Vec,1> centers;
    Records<int,1> order;
    Records<Branch,1> branches;
};

static bool divide(Builder &b,int index) {
    constexpr int binCount=14;
    Branch branch=b.branches[index];
    if (branch.count<=4) return false;
    Box spread=emptyBox;
    for (int i=0;i<branch.count;++i) include(spread,b.centers[b.order[branch.first+i]]);
    float best=1e30f;
    int bestAxis=-1,bestBin=0;
    for (int a=0;a<3;++a) {
        float low=axis(spread.low,a),size=axis(spread.high,a)-low;
        if (size<1e-6f) continue;
        Box bins[binCount];
        int counts[binCount]={};
        for (Box &box:bins) box=emptyBox;
        float scale=binCount*.9999f/size;
        for (int i=0;i<branch.count;++i) {
            int face=b.order[branch.first+i];
            int bin=(int)((axis(b.centers[face],a)-low)*scale);
            include(bins[bin],b.boxes[face]);
            ++counts[bin];
        }
        float cost[binCount]={};
        Box side=emptyBox;
        int count=0;
        for (int i=0;i<binCount-1;++i) {
            if (counts[i]) include(side,bins[i]);
            count+=counts[i];
            cost[i]=count ? surface(side)*((count+3)/4) : 0;
        }
        side=emptyBox;count=0;
        for (int i=binCount-1;i>0;--i) {
            if (counts[i]) include(side,bins[i]);
            count+=counts[i];
            if (!count || count==branch.count) continue;
            float total=cost[i-1]+surface(side)*((count+3)/4);
            if (total<best) {best=total;bestAxis=a;bestBin=i;}
        }
    }
    int middle=branch.first+branch.count/2;
    if (bestAxis>=0) {
        float low=axis(spread.low,bestAxis),scale=binCount*.9999f/(axis(spread.high,bestAxis)-low);
        int i=branch.first,j=branch.first+branch.count-1;
        while (i<=j) {
            int face=b.order[i];
            if ((int)((axis(b.centers[face],bestAxis)-low)*scale)<bestBin) ++i;
            else {b.order[i]=b.order[j];b.order[j--]=face;}
        }
        middle=i;
    }
    int sizes[]={middle-branch.first,branch.first+branch.count-middle};
    int first=branch.first,left=b.branches.count;
    for (int i=0;i<2;++i) {
        Branch part={emptyBox,-1,-1,first,sizes[i]};
        for (int j=0;j<part.count;++j) include(part.box,b.boxes[b.order[first+j]]);
        first+=part.count;
        b.branches.append()=part;
    }
    b.branches[index].left=left;
    b.branches[index].right=left+1;
    return true;
}

static int pack(Builder &b,const Branch &leaf) {
    TracePack &p=b.tree.packs.append();
    for (int i=0;i<4;++i) {
        int face=i<leaf.count ? b.base+b.order[leaf.first+i] : -1;
        p.face[i]=face;
        Vec corner={},u={},v={};
        if (face>=0) {
            const TraceFace &f=b.scene.faces[face];
            corner={f.a.x,f.a.y,f.a.z};
            u=Vec{f.b.x,f.b.y,f.b.z}-corner;
            v=Vec{f.c.x,f.c.y,f.c.z}-corner;
        }
        for (int a=0;a<3;++a) {
            p.origin[a][i]=axis(corner,a);
            p.across[a][i]=axis(u,a);
            p.up[a][i]=axis(v,a);
        }
    }
    return -b.tree.packs.count;
}

static int gather(Builder &b,int root) {
    struct Pending {int branch,node,slot;};
    Records<Pending,64> pending;
    int entry=b.tree.nodes.count;
    b.tree.nodes.append();
    pending.append()={root,entry,-1};
    while (pending.count) {
        Pending at=pending[--pending.count];
        int members[4]={at.branch},count=1;
        while (count<4) {
            int largest=-1;
            float size=-1;
            for (int i=0;i<count;++i) {
                const Branch &branch=b.branches[members[i]];
                if (branch.left>=0 && surface(branch.box)>size) {size=surface(branch.box);largest=i;}
            }
            if (largest<0) break;
            const Branch &branch=b.branches[members[largest]];
            members[count++]=branch.right;
            members[largest]=branch.left;
        }
        for (int i=0;i<4;++i) {
            Box box=emptyBox;
            int child=0;
            if (i<count) {
                const Branch &branch=b.branches[members[i]];
                box=branch.box;
                if (branch.left<0) child=pack(b,branch);
                else {
                    child=b.tree.nodes.count;
                    b.tree.nodes.append();
                    pending.append()={members[i],child,i};
                }
            }
            TraceNode &node=b.tree.nodes[at.node];
            node.child[i]=child;
            for (int a=0;a<3;++a) {node.low[a][i]=axis(box.low,a);node.high[a][i]=axis(box.high,a);}
        }
    }
    return entry;
}

void buildTree(const TraceScene &scene,TraceTree &tree,int first,int count) {
    Builder b={scene,tree,first,{},{},{},{}};
    b.boxes.resize(count);b.centers.resize(count);b.order.resize(count);
    tree.kinds.resize(first+count);
    tree.nodes.count=tree.packs.count=0;
    Branch root={emptyBox,-1,-1,0,count};
    for (int i=0;i<count;++i) {
        const TraceFace &f=scene.faces[first+i];
        Box box=emptyBox;
        include(box,Vec{f.a.x,f.a.y,f.a.z});include(box,Vec{f.b.x,f.b.y,f.b.z});include(box,Vec{f.c.x,f.c.y,f.c.z});
        b.boxes[i]=box;
        b.centers[i]=(box.low+box.high)*.5f;
        b.order[i]=i;
        include(root.box,box);
        unsigned finish=f.color>>24;
        tree.kinds[first+i]=(f.leaf ? 1 : 0)|(f.layer==ShaftLayer ? 2 : 0)|(f.layer==CanopyLayer ? 4 : 0)|
                      (finish==GlassSurface ? 8 : 0)|(finish==LightSurface ? 16 : 0);
    }
    b.branches.reserve(count);
    b.branches.append()=root;
    for (int i=0;i<b.branches.count;++i) divide(b,i);
    gather(b,0);
}
