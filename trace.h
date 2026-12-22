#pragma once

#include "rendering.h"
#include "shading.h"

typedef float Lanes __attribute__((vector_size(16)));
typedef int LaneMask __attribute__((vector_size(16)));

struct TraceNode {
    Lanes low[3],high[3];
    int child[4];
};

struct TracePack {
    Lanes origin[3],across[3],up[3];
    int face[4];
};

struct TraceTree {
    Records<TraceNode,1> nodes;
    Records<TracePack,1> packs;
    Records<unsigned char,1> kinds;
};

struct TraceWorld {
    const TraceTree *fixed,*moving;
};

void clearLightCache();
TraceView viewOf(const TraceScene &scene);
void buildTree(const TraceScene &scene,TraceTree &tree,int first,int count);
