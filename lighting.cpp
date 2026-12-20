#include "rendering.h"

struct Position {
    float x,y,z;
};

struct Light {
    int red,green,blue,glow;
};

static float clamp(float x) { return x<0 ? 0 : x>1 ? 1 : x; }
static float smaller(float a,float b) { return a<b ? a : b; }

static Position location(const Scene &s,float u,float v,float depth) {
    if (s.perspective) {
        float z=1/depth;
        float across=u*z,along=(s.run+v*s.rise)*z;
        return {(float)(s.centerX+across*s.cosine+along*s.sine),
                (float)(s.centerY+across*s.sine-along*s.cosine),
                (float)(s.centerZ+(s.rise-v*s.run)*z)};
    }
    float along=v*s.rise+depth*s.run;
    return {(float)(s.centerX+u*s.cosine+along*s.sine),
            (float)(s.centerY+along*s.cosine-u*s.sine),
            (float)(s.centerZ+depth*s.rise-v*s.run)};
}

static Light roomLight(const Scene &s,const RoomLight &room,Position p) {
    float x=p.x-room.x,y=p.y-room.y,z=p.z-room.base;
    float cx=x-room.width*.5f,cy=y-room.depth*.5f;
    float side=smaller(x,room.width-x),end=smaller(y,room.depth-y);
    float near=smaller(side,end);
    float edge=clamp(1.1f-z*.8f)*clamp(1.15f-near*1.55f);
    float corner=clamp(1.1f-fabsf(side)*.58f)*clamp(1.1f-fabsf(end)*.58f);
    float daylight=0,beam=0;
    if (s.light!=Night) {
        for (int i=0;i<4;++i) {
            const WindowLight &window=room.windows[i];
            float width=window.radius;
            if (!width) continue;
            float along=(i==0 ? x : i==1 ? y : i==2 ? room.width-x : room.depth-y)-window.center;
            float into=i==0 ? y : i==1 ? room.width-x : i==2 ? room.depth-y : x;
            float excess=fabsf(along)-width;
            if (excess<0) excess=0;
            float vertical=z-(window.sill+window.head)*.5f;
            daylight+=window.transmission/(1+.041f*(excess*excess+into*into)+.022f*vertical*vertical);
            if (i>1 || into<0) continue;
            float rise=i==0 ? .99f : 1.33f;
            float level=z+into*rise*(s.light==Sunset ? .42f : 1);
            float offset=along+into*(i==0 ? .38f : -.61f);
            float margin=smaller(width-fabsf(offset),smaller(level-window.sill,window.head-level));
            if (margin<=-.1f) continue;
            float amount=clamp(margin*4.2f+.42f)*window.transmission;
            float pane=(offset+width)/window.pane;
            amount*=.34f+.66f*clamp((fabsf(pane-roundf(pane))*window.pane-.029f)*6.8f);
            if (window.head-window.sill>3.4f)
                amount*=.54f+.46f*clamp((fabsf(level-window.head+1.31f)-.018f)*7.4f);
            if (amount>beam) beam=amount;
        }
    }
    float top=9.45f-z;
    constexpr float levels[]={1,.37f,1.42f,0};
    float ceiling=levels[room.lighting]/(1+.019f*(cx*cx+cy*cy)+.009f*top*top);
    float lamp=0;
    for (int i=0;i<room.count;++i) {
        const LightSource &light=s.lamps[room.firstLamp+i];
        float a=light.x-p.x,b=light.y-p.y,c=light.z-p.z;
        float d=a*a+b*b+c*c;
        lamp+=light.power/(1+.17f*d);
    }
    float shadow=1-.16f*edge-.082f*corner;
    if (s.light==Daylight) {
        float base=(.768f+.142f*ceiling+.119f*daylight)*shadow;
        float warm=.084f*lamp+.199f*beam;
        return {(int)(256*(base+warm)),(int)(256*(base+.86f*warm)),(int)(256*(base+.53f*warm+.016f)),(int)(beam*11+lamp*4)};
    }
    if (s.light==Sunset) {
        float base=(.59f+.187f*ceiling+.094f*daylight)*shadow;
        float warm=.259f*lamp+.392f*beam+.12f*daylight;
        return {(int)(256*(base+warm+.083f)),(int)(256*(base+.57f*warm)),(int)(256*(base+.29f*warm-.014f)),(int)(beam*16+lamp*8)};
    }
    float base=(.303f+.26f*ceiling)*shadow;
    float warm=.648f*lamp+.307f*ceiling;
    return {(int)(256*(base+warm)),(int)(256*(base+.647f*warm+.024f)),(int)(256*(base+.302f*warm+.115f)),(int)(lamp*14+ceiling*4)};
}

static unsigned hashPoint(int a,int b) {
    unsigned x=(unsigned)a*0x6c8e9cf5u+(unsigned)b*0xba369649u;
    x^=x>>15;x*=0x85ebca6bu;
    return x^(x>>13);
}

static int variation(unsigned finish,Position pos) {
    if (finish==PlainSurface) return 0;
    if (finish==GrassSurface || finish==FabricSurface) {
        int u=(int)((pos.x+pos.z)*62),v=(int)((pos.y-pos.z)*62);
        return ((int)(hashPoint(u,v)&31)-16)/(finish==GrassSurface ? 2 : 4);
    }
    if (finish==OakSurface || finish==TimberSurface) {
        float along=finish==OakSurface ? pos.y : pos.z;
        float across=finish==OakSurface ? pos.x : pos.x+pos.y;
        int board=(int)(across*1.33333f);
        unsigned seed=hashPoint(board,(int)((along+8.3f-(board%3)*2.6f)/8.3f));
        int turn=(int)(along*54)+(int)(seed&255);
        int wave=abs((turn&127)-64)+abs(((turn/3)&127)-64);
        int u=(int)(across*99+wave*.051f);
        int grain=(int)(hashPoint(u,(int)(along*2))&15)-8;
        grain+=(int)(hashPoint(u,board)&15)-8;
        return grain/2+(int)((seed>>6)&15)-7;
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

struct ColourCurve {
    unsigned char values[1024];
};

static constexpr ColourCurve responseCurve() {
    ColourCurve result={};
    for (int i=0;i<1024;++i) {
        int extra=i-198;
        int tone=extra<=0 ? i : 198+(extra*66)/(extra+58);
        result.values[i]=tone>254 ? 254 : tone;
    }
    return result;
}

static int channel(int value) {
    static constexpr ColourCurve curve=responseCurve();
    return curve.values[value<0 ? 0 : value>1023 ? 1023 : value];
}

static float occlusion(float before,float after) {
    if (before<-.6f || after<-.6f) return 0;
    float slope=before+after;
    if (slope<.026f) return 0;
    return clamp(3.1f*slope)*clamp(1.22f-.39f*slope);
}

static int contactShade(const Scene &s,const Sample *pixel,int x,int y) {
    float depth=pixel->depth;
    float scale=s.perspective ? s.scale*depth : s.scale;
    int span=(int)(scale*.14f);
    if (span<2) return 0;
    if (span>19) span=19;
    if (x<span || y<span || x>=s.width-span || y>=s.height-span) return 0;
    float factor=s.perspective ? 1/(depth*depth) : 1;
    auto weight=[&](int offset) {
        return occlusion((pixel[offset].depth-depth)*factor,(pixel[-offset].depth-depth)*factor);
    };
    int pitch=s.width*s.sampleCount;
    float wide=weight(span)+weight(span*pitch);
    int step=span/2;
    float close=weight(step*(pitch+1))+weight(step*(pitch-1));
    return (int)(9.3f*wide+10.6f*close);
}

static unsigned litPixel(unsigned rgb,const Light &light,int detail) {
    int r=rgb>>16&255,g=rgb>>8&255,b=rgb&255;
    int red=channel(((r*light.red)>>8)+detail+light.glow);
    int green=channel(((g*light.green)>>8)+detail+light.glow*3/4);
    int blue=channel(((b*light.blue)>>8)+detail+light.glow/2);
    return 0xff000000u|(red<<16)|(green<<8)|blue;
}

static float shadeFromSun(const Sunlight &sun,Position point) {
    float x=point.x-sun.x,y=point.y-sun.y,z=point.z-sun.z;
    float along=x*sun.sine+y*sun.cosine;
    float u=(x*sun.cosine-y*sun.sine)*sun.scale+sun.size*.5f-.5f;
    float v=(along*sun.rise-z*sun.run)*sun.scale+sun.size*.5f-.5f;
    int a=(int)u,b=(int)v;
    if (a<1 || b<1 || a>=sun.size-2 || b>=sun.size-2) return 0;
    const float *sample=sun.depth.data+b*sun.size+a;
    float depth=along*sun.run+z*sun.rise;
    float bias=1.65f/sun.scale+.027f;
    float edge=sample[0]-depth;
    if (edge<bias && sample[1]-depth<bias && sample[sun.size]-depth<bias && sample[sun.size+1]-depth<bias) return 0;
    float s=u-a,t=v-b;
    auto coverage=[&](int i){return clamp((sample[i]-depth-bias)*3.25f);};
    float left=coverage(0)*(1-t)+coverage(sun.size)*t;
    float right=coverage(1)*(1-t)+coverage(sun.size+1)*t;
    return left*(1-s)+right*s;
}

static Light outsideLight(const Scene &s,Light light,Position p) {
    if (s.sun.size) {
        float amount=shadeFromSun(s.sun,p);
        if (s.light==Sunset) {
            light.red-=amount*98;light.green-=amount*53;light.blue-=amount*17;
        } else {
            light.red-=amount*69;light.green-=amount*54;light.blue-=amount*36;
        }
    }
    if (s.porch.power) {
        float x=p.x-s.porch.x,y=p.y-s.porch.y,z=p.z-s.porch.z;
        float falloff=s.porch.power/(1+.43f*(x*x+y*y)+.18f*z*z);
        light.red+=falloff*268;light.green+=falloff*141;light.blue+=falloff*41;
        light.glow+=falloff*48;
    }
    return light;
}

static Color shadeSample(const Scene &s,const Sample *pixel,int x,int y,int index,Light outer,Light glass) {
    int zone=pixel->space<0 ? s.editingZone : pixel->space;
    unsigned finish=pixel->color>>24;
    const RoomLight *room=zone && zone<=s.zones.count ? &s.zones[zone-1] : nullptr;
    if (finish==LightSurface && (!room || room->lighting!=LightsOff))
        return litPixel(pixel->color,{313,291,239,17},0);
    if (finish==GlassSurface) return litPixel(pixel->color,glass,0);
    float u=(x+sampleColumn(s.sampleCount,index)-s.offsetX)/s.scale;
    float v=(y+(index+.5f)/s.sampleCount-s.offsetY)/s.scale;
    Position p=location(s,u,v,pixel->depth);
    Light light=room && room->enclosed ? roomLight(s,*room,p) : outsideLight(s,outer,p);
    int dark=contactShade(s,pixel,x,y);
    light.red-=dark;light.green-=dark;light.blue-=dark;
    return litPixel(pixel->color,light,variation(finish,p));
}

void illuminate(const Scene &s,int start,int end) {
    Light outer=s.light==Daylight ? Light{258,258,256,0} : s.light==Sunset ? Light{248,195,166,3} : Light{70,90,127,1};
    Light glass=s.light==Daylight ? Light{261,266,269,1} : s.light==Sunset ? Light{310,234,191,18} : Light{354,231,109,38};
    if (s.zones.count && s.light==Night) glass={89,112,142,2};
    int count=s.sampleCount;
    for (int y=start;y<end;++y) {
        unsigned *out=s.image+y*s.stride;
        const Sample *row=s.samples+y*s.width*count;
        for (int x=0;x<s.width;++x) {
            const Sample *pixel=row+x;
            int first=0;
            while (first<count && pixel[first*s.width].depth<-1e7f) ++first;
            if (first==count) continue;
            unsigned red=0,green=0,blue=0;
            for (int i=first;i<count;) {
                const Sample &a=pixel[i*s.width];
                if (a.depth<-1e7f) {++first;++i;continue;}
                int stop=i+1;
                while (stop<count) {
                    const Sample &b=pixel[stop*s.width];
                    if (b.depth<-1e7f || b.color!=a.color || b.space!=a.space) break;
                    ++stop;
                }
                int sample=(i+stop-1)/2;
                unsigned rgb=shadeSample(s,pixel+sample*s.width,x,y,sample,outer,glass);
                red+=(rgb>>16&255)*(stop-i);
                green+=(rgb>>8&255)*(stop-i);
                blue+=(rgb&255)*(stop-i);
                i=stop;
            }
            if (first) {
                red+=(out[x]>>16&255)*first;
                green+=(out[x]>>8&255)*first;
                blue+=(out[x]&255)*first;
            }
            out[x]=0xff000000u|(((red+count/2)/count)<<16)|(((green+count/2)/count)<<8)|((blue+count/2)/count);
        }
    }
}
