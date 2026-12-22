#pragma once

#include "light_types.h"

TABLE int ambientMargin=5;

inline float clamp(float x) { return x<0 ? 0 : x>1 ? 1 : x; }

inline float smaller(float a,float b) { return a<b ? a : b; }

inline unsigned hashPoint(int a,int b) {
    unsigned x=(unsigned)a*0x6c8e9cf5u+(unsigned)b*0xba369649u;
    x^=x>>15;x*=0x85ebca6bu;
    return x^(x>>13);
}

inline float noise(float x,float y) {
    int a=(int)floorf(x),b=(int)floorf(y);
    float u=x-a,v=y-b;
    u=u*u*(3-2*u);
    v=v*v*(3-2*v);
    float i=(hashPoint(a,b)&255)*(1-u)+(hashPoint(a+1,b)&255)*u;
    float j=(hashPoint(a,b+1)&255)*(1-u)+(hashPoint(a+1,b+1)&255)*u;
    return (i+(j-i)*v)/255;
}

inline Position roundedNormal(SHARED const RoundSurface &shape,Position p,Position face) {
    if (!shape.curvature.z && fabsf(face.z)>.99f) return face;
    auto component=[](float x,float core,float curvature) {
        float delta=x>core ? x-core : x<-core ? x+core : 0;
        return delta*curvature;
    };
    float z=p.z-shape.center.z;
    float a=component(p.x-shape.center.x-shape.leanX*z,shape.core.x,shape.curvature.x);
    float b=component(p.y-shape.center.y-shape.leanY*z,shape.core.y,shape.curvature.y);
    float c=component(z,shape.core.z,shape.curvature.z)-shape.leanX*a-shape.leanY*b;
    float length=a*a+b*b+c*c;
    if (length<1e-9f) return face;
    float factor=(a*face.x+b*face.y+c*face.z<0 ? -1 : 1)/sqrtf(length);
    return {a*factor,b*factor,c*factor};
}

inline int variation(unsigned finish,Position pos,SHARED const RoomLight *room) {
    if (finish==PlainSurface) return 0;
    if (finish==PlasterSurface) return (int)(hashPoint((int)((pos.x+pos.y)*71),(int)(pos.z*74))&7)-4;
    if (finish==GrassSurface || finish==RoadSurface) {
        bool lawn=finish==GrassSurface;
        float patches=noise(pos.x*.19f,pos.y*.19f)-.5f;
        float grain=noise(pos.x*1.28f,pos.y*1.28f)-.5f;
        unsigned speckle=hashPoint((int)floorf(pos.x*63),(int)floorf(pos.y*64));
        return (int)(patches*(lawn ? 21 : 9)+grain*(lawn ? 10 : 4))+((int)(speckle&31)-16)/(lawn ? 3 : 4);
    }
    if (finish==FabricSurface) {
        int u=(int)((pos.x+pos.z)*62),v=(int)((pos.y-pos.z)*62);
        return ((int)(hashPoint(u,v)&31)-16)/4;
    }
    if (finish==OakSurface || finish==TimberSurface) {
        bool floor=finish==OakSurface;
        float along=floor ? pos.y : pos.z;
        float across=floor ? pos.x : pos.x+pos.y;
        float offset=0;
        if (floor && room) {
            int board=(int)floorf((across-room->x)/.75f);
            int section=(int)floorf((along-room->y-1-(board%3)*2.6f)/8.3f);
            unsigned seed=hashPoint(board,section);
            offset=(int)(seed&15)-7;
            across+=(seed>>11&255)*.063f;
        }
        float wave=noise(across*1.3f,along*.53f);
        float grain=across+.065f*wave+.012f*noise(across*7.8f,along*.86f);
        float figure=noise(grain*24,along*.73f);
        float fiber=noise(grain*91,along*1.3f);
        return (int)(offset+(wave-.5f)*9+(figure-.5f)*13+(fiber-.5f)*13);
    }
    if (finish==MarbleSurface) {
        float length=pos.x+pos.y*.61f+pos.z*.82f;
        float cross=pos.y+pos.z*1.13f-pos.x*.54f;
        float wave=fabsf(cross*.54f-floorf(cross*.54f)-.5f);
        float vein=length*.44f+wave*.29f+fabsf(cross*.99f-floorf(cross*.99f)-.5f)*.095f;
        float distance=fabsf(vein-floorf(vein)-.5f);
        int grain=(int)(hashPoint((int)(length*67),(int)(cross*41))&7)-4;
        return grain-(int)(clamp(1-distance*55)*18+clamp(1-distance*11)*10);
    }
    if (finish>=BrickSurface && finish<=NavySurface) {
        float u=pos.x+pos.y,v=pos.z;
        float across=finish==BrickSurface ? .94f : finish==JadeSurface ? .245f : finish==NavySurface ? .52f : .65f;
        float height=finish==BrickSurface ? .36f : finish==JadeSurface ? 1.09f : across;
        float row=floorf(v/height);
        if (finish==BrickSurface && ((int)row&1)) u+=across*.5f;
        float column=floorf(u/across);
        float a=u-column*across,b=v-row*height;
        float edge=smaller(smaller(a,across-a),smaller(b,height-b));
        if (edge<.006f) return finish==BrickSurface ? 26 : 64;
        return (int)(hashPoint((int)column,(int)row)&15)-7+(int)(clamp(1-edge*51)*18);
    }
    if (finish==SlatSurface) {
        float strip=(pos.x+pos.y)*6.35f;
        float across=strip-floorf(strip);
        if (across<.195f) return -78;
        if (across<.255f) return -28;
        if (across>.938f) return 18;
        int grain=(int)(hashPoint((int)(strip*14),(int)(pos.z*4))&7)-4;
        return grain+(int)(hashPoint((int)floorf(strip),0)&31)-16;
    }
    if (finish==AshlarSurface) {
        float row=floorf(pos.z*.91f);
        float u=(pos.x+pos.y)*.39f+row*.43f;
        float band=fabsf(pos.z*.91f-row-.5f),joint=fabsf(u-floorf(u)-.5f);
        if (joint>.493f || band>.484f) return -22;
        int grain=(int)(hashPoint((int)(u*98),(int)(pos.z*52))&15)-8;
        return grain+(int)(hashPoint((int)row,(int)floorf(u))&31)-16;
    }
    if (finish==TileRoofAlongX || finish==TileRoofAlongY) {
        float row=pos.z*3.12f;
        float u=(finish==TileRoofAlongX ? pos.x : pos.y)*1.65f;
        float v=row-floorf(row);
        int clay=(int)(hashPoint((int)floorf(u),(int)floorf(row))&15)-7;
        float roll=fabsf(u-floorf(u)-.5f);
        return clay+(int)(roll*32)-8+(v<.087f ? -28 : v>.88f ? 7 : 0);
    }
    if (finish==ZincRoofAlongX || finish==ZincRoofAlongY) {
        float u=(finish==ZincRoofAlongX ? pos.x : pos.y)*.735f;
        float seam=u-floorf(u);
        if (seam<.035f) return 36;
        if (seam<.085f) return -21;
        return (int)(hashPoint((int)floorf(u),0)&7)-3;
    }
    if (finish==MirrorSurface) {
        float strip=(pos.x+pos.y)*1.2f-pos.z*.53f;
        float streak=strip-floorf(strip*.25f)*4;
        return (int)(18*clamp((pos.z-3.45f)*.42f))+(streak<.16f || (streak>.23f && streak<.29f) ? 17 : 0);
    }
    if (finish==StoneSurface || finish==ChipSurface) {
        int x=(int)(pos.x*71),y=(int)(pos.y*71);
        unsigned v=hashPoint(x/4,y/4);
        if (finish==ChipSurface && (v&15)<2 && (x&3)!=0 && (y&3)!=0)
            return (v&16) ? -66 : 33;
        return (int)(hashPoint(x,y)&7)-4;
    }
    return 0;
}

inline float ambientShade(SHARED const unsigned char *density,int width,int height,int layers,float scale,Position p,Position n) {
    float u=p.x*scale+ambientMargin-.5f+n.x*1.86f;
    float v=p.y*scale+ambientMargin-.5f+n.y*1.86f;
    float h=p.z*scale+ambientMargin-.5f+n.z*1.86f;
    if (u<0 || v<0 || h<0 || u>=width-1 || v>=height-1 || h>=layers-1) return 0;
    int x=(int)u,y=(int)v,z=(int)h;
    u-=x;v-=y;h-=z;
    SHARED const unsigned char *a=density+(z*height+y)*width+x;
    auto sample=[&](SHARED const unsigned char *row) {
        SHARED const unsigned char *next=row+width;
        float low=row[0]+u*(row[1]-row[0]);
        float high=next[0]+u*(next[1]-next[0]);
        return low+v*(high-low);
    };
    float low=sample(a);
    float value=low+h*(sample(a+width*height)-low);
    return value>13 ? (value-13)*.00195f : 0;
}
