#pragma once

#include "trace.h"

struct LightStage {
    unsigned long long content,lighting;
    Plan plan;
    TraceTree tree,moving;
    Records<ProbeGrid,1> grids;
    Records<Probe,1> probes,next;
    int used,progress;
};

constexpr int litProgress=7;

LightStage &stageFor(const TraceScene &s,unsigned long long content,unsigned long long lighting);
LightStage &lightStage(const TraceScene &s,TraceView &view,unsigned long long content,unsigned long long lighting,int least,void (*share)(int,int,void (*)(int,int)));
