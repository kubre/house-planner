#pragma once

#include "trace_rays.h"

void startGraphics();
bool graphicsReady();
const unsigned *liveGraphics(const TraceScene &scene,unsigned long long content,LightStage &stage,bool whole,float change);
bool prepareGraphics(const TraceScene &scene,unsigned long long content,LightStage &stage,bool continued);
void sampleGraphics(int first,int count,int row,int rows,double &spent);
const unsigned *developGraphics(int passes);
