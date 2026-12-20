#include "rendering.h"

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

static float facingSun(const Sunlight &sun,Position n);
static float shadeFromSun(const Sunlight &sun,Position p,Position normal,float facing);

static Position roundedNormal(const RoundSurface &shape,Position p,Position face) {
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

static Light roomLight(const Scene &s,const RoomLight &room,Position p,Position normal,Position plane) {
    float x=p.x-room.x,y=p.y-room.y,z=p.z-room.base;
    float cx=x-room.width*.5f,cy=y-room.depth*.5f;
    float side=smaller(x,room.width-x),end=smaller(y,room.depth-y);
    float near=smaller(side,end);
    float edge=clamp(1.1f-z*.8f)*clamp(1.15f-near*1.55f);
    float corner=clamp(1.1f-fabsf(side)*.58f)*clamp(1.1f-fabsf(end)*.58f);
    float daylight=0,beam=0;
    if (s.light!=Night) {
        for (int j=0;j<room.openingCount;++j) {
            const WindowLight &window=room.windows[j];
            int i=window.side;
            float along=(i==0 ? x : i==1 ? y : i==2 ? room.width-x : room.depth-y)-window.center;
            float into=i==0 ? y : i==1 ? room.width-x : i==2 ? room.depth-y : x;
            float vertical=window.centerZ-z;
            float u=i==0 ? -along : i==1 ? into : i==2 ? along : -into;
            float v=i==0 ? -into : i==1 ? -along : i==2 ? into : along;
            float d=u*u+v*v+vertical*vertical;
            float incidence=clamp((u*normal.x+v*normal.y+vertical*normal.z)/sqrtf(d+.5f));
            float aperture=window.radius*window.halfHeight*4;
            float visible=aperture/(aperture+d*.73f);
            daylight+=window.transmission*(.24f+.91f*incidence)*visible;
        }
        if (s.sun.size && s.sun.level==room.floor && z>=-.02f && z<9.4f) {
            float facing=facingSun(s.sun,normal);
            float slope=facingSun(s.sun,plane);
            if (facing>.05f && slope>.01f) beam=facing*(1-shadeFromSun(s.sun,{p.x,p.y,z},plane,slope));
        }
    }
    float top=9.45f-z;
    constexpr float levels[]={1,.37f,1.42f,0};
    float distance=cx*cx+cy*cy+top*top;
    float incidence=clamp((top*normal.z-cx*normal.x-cy*normal.y)/sqrtf(distance+.36f));
    float ceiling=levels[room.lighting]*(.46f+.54f*incidence)/(1+.014f*(cx*cx+cy*cy)+.006f*top*top);
    float lamp=0;
    for (int i=0;i<room.count;++i) {
        const LightSource &light=s.lamps[room.firstLamp+i];
        float a=light.x-p.x,b=light.y-p.y,c=light.z-p.z;
        float d=a*a+b*b+c*c;
        float cosine=clamp((a*normal.x+b*normal.y+c*normal.z)/sqrtf(d+.24f));
        lamp+=light.power*(.19f+.81f*cosine)/(1+.22f*d);
    }
    float sky=.91f+.09f*normal.z+.028f*normal.y-.043f*normal.x;
    float shadow=(1-.17f*edge-.094f*corner)*(1-.08f*clamp(z-8.54f)*clamp(1.1f-near));
    if (s.sun.size && s.sun.level==room.floor && s.sun.ambient.scale)
        shadow*=1-ambientShade(s.sun.ambient,{p.x,p.y,z},normal);
    float bounce=clamp(1.05f-z*.137f)*(.042f-.025f*normal.z);
    daylight*=shadow;
    ceiling*=shadow;
    lamp*=.23f+.77f*shadow;
    if (s.light==Daylight) {
        float diffuse=.54f*sky*shadow;
        float warm=.243f*ceiling+.209f*lamp;
        return {(int)(256*(diffuse+warm+.49f*daylight+.736f*beam+bounce)),
                (int)(256*(diffuse+.886f*warm+.555f*daylight+.63f*beam+.64f*bounce)),
                (int)(256*(diffuse+.74f*warm+.619f*daylight+.441f*beam+.02f)),(int)(beam*22+lamp*6)};
    }
    if (s.light==Sunset) {
        float diffuse=.391f*sky*shadow;
        float warm=.364f*ceiling+.464f*lamp;
        return {(int)(256*(diffuse+warm+.74f*daylight+1.07f*beam+bounce)),
                (int)(256*(diffuse+.767f*warm+.462f*daylight+.59f*beam)),
                (int)(256*(diffuse+.53f*warm+.315f*daylight+.234f*beam+.063f)),(int)(beam*23+lamp*11)};
    }
    float diffuse=.254f*sky*shadow;
    float warm=.689f*ceiling+.901f*lamp;
    return {(int)(256*(diffuse+warm)),(int)(256*(diffuse+.758f*warm+.024f)),
            (int)(256*(diffuse+.466f*warm+.097f)),(int)(lamp*14+ceiling*4)};
}

static unsigned hashPoint(int a,int b) {
    unsigned x=(unsigned)a*0x6c8e9cf5u+(unsigned)b*0xba369649u;
    x^=x>>15;x*=0x85ebca6bu;
    return x^(x>>13);
}

static float noise(float x,float y);

static int variation(unsigned finish,Position pos,const RoomLight *room) {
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
    if (before<-.39f || after<-.39f) return 0;
    float slope=before+after;
    if (slope<.018f || slope>.88f) return 0;
    return clamp(5.1f*(slope-.018f))*clamp(1.25f-1.42f*slope);
}

static int contactShade(const Scene &s,const Sample *pixel,int x,int y) {
    float depth=pixel->depth;
    float scale=s.perspective ? s.scale*depth : s.scale;
    int span=(int)(scale*.114f);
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
    return (int)(6.2f*wide+8.3f*close);
}

static unsigned litPixel(unsigned rgb,const Light &light,int detail) {
    int r=rgb>>16&255,g=rgb>>8&255,b=rgb&255;
    int red=channel(((r*light.red)>>8)+detail+light.glow);
    int green=channel(((g*light.green)>>8)+detail+light.glow*3/4);
    int blue=channel(((b*light.blue)>>8)+detail+light.glow/2);
    return 0xff000000u|(red<<16)|(green<<8)|blue;
}

static float facingSun(const Sunlight &sun,Position n) {
    return (n.x*sun.sine+n.y*sun.cosine)*sun.run+n.z*sun.rise;
}

static float shadeFromSun(const Sunlight &sun,Position p,Position normal,float facing) {
    float x=p.x-sun.x,y=p.y-sun.y,z=p.z-sun.z;
    float along=x*sun.sine+y*sun.cosine;
    float u=(x*sun.cosine-y*sun.sine)*sun.scale+sun.size*.5f-.5f;
    float v=(along*sun.rise-z*sun.run)*sun.scale+sun.size*.5f-.5f;
    int a=(int)u,b=(int)v;
    if (a<1 || b<1 || a>=sun.size-2 || b>=sun.size-2) return 0;
    const float *sample=sun.depth.data+b*sun.size+a;
    float depth=along*sun.run+z*sun.rise+.013f;
    float scale=1/(sun.scale*facing);
    float dx=-(normal.x*sun.cosine-normal.y*sun.sine)*scale;
    float dy=(normal.z*sun.run-(normal.x*sun.sine+normal.y*sun.cosine)*sun.rise)*scale;
    float s=u-a,t=v-b;
    float base=depth-dx*s-dy*t;
    float nearest=sample[0]-base;
    float right=sample[1]-base-dx;
    float down=sample[sun.size]-base-dy;
    float diagonal=sample[sun.size+1]-base-dx-dy;
    if (nearest<0 && right<0 && down<0 && diagonal<0) return 0;
    if (nearest>.22f && right>.22f && down>.22f && diagonal>.22f) return 1;
    float wx[]={1-s,2-s,1+s,s},wy[]={1-t,2-t,1+t,t};
    float amount=0;
    for (int j=-1;j<=2;++j) {
        float line=0;
        for (int i=-1;i<=2;++i) {
            float gap=sample[j*sun.size+i]-(base+dx*i+dy*j);
            line+=wx[i+1]*clamp(gap*10);
        }
        amount+=line*wy[j+1];
    }
    return amount*.0625f;
}

float floorSunlight(const Sunlight &sun,float x,float y) {
    return 1-shadeFromSun(sun,{x,y,.02f},{0,0,1},sun.rise);
}

static Position toEye(const Scene &s,Position p) {
    if (!s.perspective) return {(float)(s.sine*s.run),(float)(s.cosine*s.run),(float)s.rise};
    float x=s.centerX-p.x,y=s.centerY-p.y,z=s.centerZ-p.z;
    float scale=1/sqrtf(x*x+y*y+z*z);
    return {x*scale,y*scale,z*scale};
}

static float noise(float x,float y) {
    int a=(int)floorf(x),b=(int)floorf(y);
    float u=x-a,v=y-b;
    u=u*u*(3-2*u);
    v=v*v*(3-2*v);
    float i=(hashPoint(a,b)&255)*(1-u)+(hashPoint(a+1,b)&255)*u;
    float j=(hashPoint(a,b+1)&255)*(1-u)+(hashPoint(a+1,b+1)&255)*u;
    return (i+(j-i)*v)/255;
}

static Color glassPanel(const Scene &s,Position p,Position n,bool frosted) {
    Position eye=toEye(s,p);
    float cosine=clamp(eye.x*n.x+eye.y*n.y+eye.z*n.z);
    float along=p.x*n.y-p.y*n.x;
    float across=eye.x*n.y-eye.y*n.x;
    float u=along-across*16;
    float height=p.z-eye.z*19;
    float level=p.z-floorf(p.z*.1f)*10;
    float sky=clamp((height-1.1f)*.125f);
    float reflections=clamp((height+1)*.21f);
    float ripple=(noise(u*.43f,height*.55f)-.5f)*.12f;
    float trees=noise(u*.23f,4)*3.25f+noise(u*.94f,height*.87f)*1.35f;
    float leaves=clamp((trees-height)*2.2f+.45f);
    float curtain=clamp(.5f+.5f*cosf((along+across*1.6f)*12));
    float room=.28f+.062f*level+.11f*curtain;
    float horizon=clamp(1-fabsf(height-4)*.127f);
    float edge=1-cosine;
    float fresnel=.28f+.55f*edge*edge*edge;
    float lamp=clamp(1-fabsf(7.2f-level+.64f*eye.z)*.35f);
    float tint=clamp((room+ripple*.61f)*(1-.36f*leaves));
    if (s.light==Night) {
        float warm=.34f+.4f*lamp+.31f*curtain-.15f*edge;
        return (channel((int)(249*warm))<<16)|(channel((int)(184*warm))<<8)|channel((int)(99*warm+12));
    }
    float reflected=reflections*(1-.73f*leaves)+ripple;
    float r=33+46*tint+53*sky+fresnel*(107*reflected+47*horizon);
    float g=48+53*tint+61*sky+fresnel*(128*reflected+65*horizon)+9*leaves;
    float b=53+61*tint+67*sky+fresnel*(146*reflected+60*horizon);
    if (s.light==Sunset) {
        r+=62*horizon+24;g+=14*horizon-5;b-=24*horizon+15;
    }
    if (frosted) {r=115+r*.54f;g=118+g*.54f;b=116+b*.54f;}
    return (channel((int)r)<<16)|(channel((int)g)<<8)|channel((int)b);
}

static Light outsideLight(const Scene &s,Light light,Position p,Position normal,Position plane) {
    if (s.sun.size && s.sun.level<0) {
        float facing=facingSun(s.sun,normal);
        float slope=facingSun(s.sun,plane);
        float direct=facing>.035f && slope>.01f ? facing*(1-shadeFromSun(s.sun,p,plane,slope)) : 0;
        float ground=clamp(p.z*.74f);
        float sky=normal.z*.5f+.5f;
        float ambient=clamp(.52f+.28f*sky+.2f*ground);
        if (s.light==Sunset) {
            light={(int)(162*ambient+159*direct),(int)(162*ambient+87*direct),(int)(183*ambient+28*direct),2};
        } else {
            light={(int)(185*ambient+143*direct),(int)(200*ambient+115*direct),(int)(223*ambient+77*direct),0};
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

static float reflectedWindow(const RoomLight &room,Position p,Position ray) {
    float x=p.x-room.x,y=p.y-room.y;
    float dx=fabsf(ray.x)<.0001f ? 1e6f : ((ray.x>0 ? room.width : 0)-x)/ray.x;
    float dy=fabsf(ray.y)<.0001f ? 1e6f : ((ray.y>0 ? room.depth : 0)-y)/ray.y;
    float distance=smaller(dx,dy);
    if (distance<=0) return 0;
    int side=dx<dy ? (ray.x>0 ? 1 : 3) : (ray.y>0 ? 2 : 0);
    x+=distance*ray.x;
    y+=distance*ray.y;
    float z=p.z-room.base+distance*ray.z;
    float along=side==0 ? x : side==1 ? y : side==2 ? room.width-x : room.depth-y;
    float reflection=0;
    for (int i=0;i<room.openingCount;++i) {
        const WindowLight &window=room.windows[i];
        if (window.side!=side) continue;
        float a=window.radius-fabsf(along-window.center);
        float b=window.halfHeight-fabsf(z-window.centerZ);
        reflection+=window.transmission*clamp(.5f+smaller(a,b)/(.14f+.095f*distance));
    }
    return clamp(reflection);
}

static int gloss(const Scene &s,const RoomLight *room,Position p,Position normal,unsigned finish,Light &light) {
    Position eye=toEye(s,p);
    float cosine=clamp(eye.x*normal.x+eye.y*normal.y+eye.z*normal.z);
    Position ray={2*cosine*normal.x-eye.x,2*cosine*normal.y-eye.y,2*cosine*normal.z-eye.z};
    float edge=1-cosine;
    float rim=edge*edge*edge;
    float sky=clamp(.48f+ray.z*.87f);
    float highlight=0;
    bool interior=room && room->enclosed;
    if (interior) {
        if (s.light!=Night) highlight=reflectedWindow(*room,p,ray);
        for (int i=0;i<room->count;++i) {
            const LightSource &source=s.lamps[room->firstLamp+i];
            float a=source.x-p.x,b=source.y-p.y,c=source.z-p.z;
            float d=a*ray.x+b*ray.y+c*ray.z;
            if (d<=0) continue;
            float offset=a*a+b*b+c*c-d*d;
            float spread=finish==SteelSurface ? 1.25f+.035f*d*d : .18f+.008f*d*d;
            float reflection=spread/(spread+fabsf(offset)*2);
            float intensity=finish==SteelSurface ? .157f : .35f;
            highlight+=intensity*source.power*reflection*reflection;
        }
        if (room->lighting!=LightsOff && ray.z>0) {
            float shine=ray.z*ray.z;
            shine*=shine;
            highlight+=.58f*shine*shine;
        }
    } else if (s.sun.size && s.light!=Night) {
        float reflect=clamp(facingSun(s.sun,ray));
        reflect*=reflect;
        reflect*=reflect;
        reflect*=reflect;
        highlight=reflect*reflect;
    }
    float brightness=s.light==Night ? (interior && room->lighting!=LightsOff ? .63f : .21f) : 1;
    float amount;
    if (finish==SteelSurface) {
        float reflected=clamp((ray.x*.53f+ray.y*.39f+ray.z)*.65f+.46f);
        float band=clamp(1-fabsf(reflected-.66f)*5);
        band*=band*(3-2*band);
        float gain=.692f+.325f*sky+.116f*band;
        light.red*=gain;light.green*=gain;light.blue*=gain;
        amount=9+17*band+35*rim+63*highlight;
    } else if (finish==GlazedSurface) {
        amount=3+(8+39*rim)*sky+54*highlight;
        light.blue+=22;
    } else {
        amount=3*sky+29*rim+43*highlight;
    }
    return (int)(amount*brightness);
}

static Color shadeSample(const Scene &s,const Sample *pixel,int x,int y,int index,Light outer,Light glass) {
    const Triangle &face=s.triangles[pixel->face];
    int zone=face.space<0 ? s.editingZone : face.space;
    unsigned finish=pixel->color>>24;
    bool distant=s.horizon>=0 && pixel->face>=s.horizon;
    if (distant && finish==LeafSurface) {
        float haze=clamp(.0058f/pixel->depth-.065f);
        int brightness=s.light==Daylight ? 15 : s.light==Sunset ? 10 : 2;
        outer.glow+=(int)(brightness+haze*(s.light==Night ? 19 : 62));
        outer.green+=(int)(haze*30);
        outer.blue+=(int)(haze*118);
        return litPixel(pixel->color,outer,0);
    }
    const RoomLight *room=zone && zone<=s.zones.count ? &s.zones[zone-1] : nullptr;
    float u=(x+sampleColumn(s.sampleCount,index)-s.offsetX)/s.scale;
    float v=(y+(index+.5f)/s.sampleCount-s.offsetY)/s.scale;
    Position p=location(s,u,v,pixel->depth);
    Position normal=face.curve ? roundedNormal(s.curves[face.curve-1],p,face.normal) : face.normal;
    if (finish==LightSurface && (!room || room->lighting!=LightsOff)) {
        float gain=room && room->lighting==DimLight ? .8f : room && room->lighting==BrightLight ? 1.23f : 1;
        float curvature=1+.12f*normal.x-.098f*normal.y-.136f*normal.z;
        float output=gain*curvature;
        return litPixel(pixel->color,{(int)(303*output),(int)(269*output),(int)(226*output),(int)(14*gain)},0);
    }
    if (finish==GlassSurface) {
        float across=p.x*face.normal.y-p.y*face.normal.x;
        float height=p.z-(room ? room->base : 0);
        float sky=clamp((height-1)*.18f);
        float horizon=clamp(1-fabsf(height-3.4f)*.36f);
        float leaves=clamp((2.8f+1.7f*noise(across*.84f,2)-height)*1.4f);
        float detail=noise(across*2.6f,height*3)*16;
        int value=(int)(sky*27-horizon*9-leaves*(44+detail));
        glass.green+=(int)(22*leaves);
        glass.blue-=(int)(19*leaves);
        return litPixel(pixel->color,glass,s.light==Night ? value/4 : value);
    }
    if (finish==WindowSurface || finish==FrostedSurface)
        return glassPanel(s,p,face.normal,finish==FrostedSurface);
    Light light=room && room->enclosed ? roomLight(s,*room,p,normal,face.normal) : outsideLight(s,outer,p,normal,face.normal);
    int dark=contactShade(s,pixel,x,y);
    light.red-=dark;light.green-=dark;light.blue-=dark;
    int detail=finish>=SteelSurface && finish<=EnamelSurface ?
               gloss(s,room,p,normal,finish,light) : variation(finish,p,room);
    if (distant) {
        float amount=clamp((1/pixel->depth-18)*.0062f);
        unsigned color=litPixel(pixel->color,light,detail);
        float r=(color>>16)&255,g=(color>>8)&255,b=color&255;
        Color mist=s.light==Daylight ? 0xb1c2b8 : s.light==Sunset ? 0xcfaa91 : 0x29384c;
        return ((unsigned)(r+amount*((int)(mist>>16)-r))<<16)|
               ((unsigned)(g+amount*((int)(mist>>8&255)-g))<<8)|(unsigned)(b+amount*((int)(mist&255)-b));
    }
    return litPixel(pixel->color,light,detail);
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
                    if (b.depth<-1e7f || b.face!=a.face || b.color!=a.color) break;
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
