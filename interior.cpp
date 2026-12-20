#include "model.h"
#include "fittings.h"

static constexpr Color oak=0xd29f6b;
static constexpr Color walnut=0x905f42;
static constexpr Color steel=0x566b6b;
static constexpr Color porcelain=0xfdfefa;

void modelPlant(double x, double y, double z, double size) {
    cylinder(x,y,z,.46*size,.86*size,0xe1b58e);
    cylinder(x,y,z+.83*size,.51*size,.13*size,0xf1c9a9);
    cylinder(x,y,z+.96*size,.42*size,.03*size,0x765441);
    for (int i=0;i<7;++i) {
        double a=i*2.4,d=(.31+.13*sin(i))*size;
        ellipsoid(x+cos(a)*d,y+sin(a)*d,z+size*(1.56+i*.08),size*.34,size*.3,size*.69,
                  i%3==0 ? 0x558c60 : i%3==1 ? 0x87a971 : 0x447758,8);
    }
}

void modelTree(double x, double y, double r, int variant) {
    const Color tones[][3]={{0x659653,0x81ae61,0x98bc66},{0x809f57,0x96b960,0xb4cc6f},{0x498261,0x639958,0x80b271}};
    const Color *colors=tones[variant%3];
    treeShadow(x,y,r);
    cylinder(x,y,0,r*.11,r*1.84,walnut);
    for (int i=0;i<8;++i) {
        double a=i*2.4+variant,d=(.52-.04*i)*r;
        ellipsoid(x+cos(a)*d,y+sin(a)*d,r*(1.29+i*.115),r*.66,r*.67,r*.72,colors[i%3],9);
    }
    ellipsoid(x-.09*r,y+.04*r,r*2.11,.58*r,.56*r,.62*r,colors[2],9);
}

static void faucet(double x,double y,double z,double height,Color finish,double turn=0) {
    surfaceFinish(SteelSurface);
    cylinder(x,y,z,.092,.028,finish);
    cylinder(x,y,z+.028,.072,.319,finish);
    double radius=height>.95 ? .303 : .229;
    double base=z+height-radius;
    double dx=sin(turn),dy=cos(turn);
    cylinder(x,y,z+.347,.044,base-z-.347,finish);
    Vertex ring[16];
    for (int i=0;i<=20;++i) {
        double angle=i*pi/20;
        Vertex next[16];
        for (int j=0;j<16;++j) {
            double a=j*pi/8,r=radius+.044*sin(a);
            double length=radius-r*cos(angle);
            next[j]={x+.044*cos(a)*dy+length*dx,y+length*dy-.044*cos(a)*dx,base+r*sin(angle)};
        }
        if (i) for (int j=0;j<16;++j) {
            int k=(j+1)%16;
            panel(ring[j],ring[k],next[k],next[j],finish);
        }
        for (int j=0;j<16;++j) ring[j]=next[j];
    }
    double spout=y+radius*2*dy,end=x+radius*2*dx;
    cylinder(end,spout,base-.112,.052,.131,finish);
    cylinder(end,spout,base-.124,.046,.012,0xbec5ca);
    rod(x,y,z+.223,x+.132,y,z+.223,.066,finish);
    rod(x+.126,y,z+.223,x+.12,y-.045,z+.524,.019,finish);
    surfaceFinish(PlainSurface);
    cylinder(end,spout,base-.133,.034,.01,0x303c3c);
}

static void drain(double x,double y,double z,bool basket) {
    double r=basket ? mm(45) : mm(31);
    surfaceFinish(SteelSurface);
    cylinder(x,y,z,r,.008,0xbfc9ca);
    cylinder(x,y,z+.008,r*.8,.005,0x364246);
    cylinder(x,y,z+.013,r*.68,.007,0xb5c0c3);
    surfaceFinish(PlainSurface);
    if (basket) {
        for (int i=0;i<10;++i)
            cylinder(x+r*.49*cos(i*pi*.2),y+r*.49*sin(i*pi*.2),z+.02,.012,.002,0x445357);
        cylinder(x,y,z+.02,.024,.018,steel);
    }
}

static void slab(Rect r,double z,double h,Color color,Rect opening) {
    if (opening.w<=0) {
        block(r.x,r.y,z,r.w,r.h,h,color,.039);
        return;
    }
    block(r.x,r.y,z,r.w,opening.y-r.y,h,color);
    block(r.x,bottom(opening),z,r.w,bottom(r)-bottom(opening),h,color);
    block(r.x,opening.y,z,opening.x-r.x,opening.h,h,color);
    block(right(opening),opening.y,z,right(r)-right(opening),opening.h,h,color);
}

void wallTiles(double x,double y,double z,double w,double h,const Decor &decor) {
    constexpr SurfaceFinish finish[]={BrickSurface,JadeSurface,MarbleSurface,ClaySurface,NavySurface};
    surfaceFinish(finish[decor.tile]);
    block(x,y,z,w,.016,h,tileColor(decor.tile,decor.palette));
    surfaceFinish(PlainSurface);
}

static void cabinetDoor(double x,double y,double z,double w,double h,const Decor &decor,bool upper) {
    Color wood=materials[decor.palette].cabinet;
    Color metal=hardwareColor(decor.metal,decor.palette);
    bool solidWood=decor.palette==Natural || decor.palette==Walnut;
    if (solidWood) surfaceFinish(TimberSurface);
    if (decor.front==Handleless) {
        block(x,y-.08,z,w,.043,h,0x514f47);
        block(x,y-.036,z+(upper ? .078 : 0),w,.061,h-.078,wood);
        surfaceFinish(PlainSurface);
        return;
    }
    bool framed=decor.front==ShakerFront;
    block(x,y-.073,z,w,framed ? .035 : .071,h,wood);
    if (framed) {
        double edge=fmin(.183,h*.17);
        for (int k=0;k<2;++k) {
            block(k ? x+w-edge : x,y-.038,z,edge,.042,h,wood);
            block(x+edge,y-.038,k ? z+h-edge : z,w-2*edge,.042,edge,wood);
        }
    } else if (decor.front==FlutedFront) {
        int count=(int)fmax(4,round(w/mm(42)));
        for (int i=0;i<count;++i)
            block(x+i*w/count,y-.002,z,w/count*.76,.031,h,wood);
    }
    surfaceFinish(SteelSurface);
    double rail=fmin(w*.54,.77);
    double center=upper ? z+.215 : z+h-.204;
    if (framed && h>.98) {
        cylinder(x+w*.5,y+.081,center-.047,.065,.093,metal);
        block(x+w*.5-.026,y,center-.028,.052,.093,.056,metal);
    } else {
        for (int i=0;i<2;++i) block(x+(w-rail)*.5+i*(rail-.046),y,center-.019,.046,.062,.038,metal);
        block(x+(w-rail)*.5-.025,y+.054,center-.025,rail+.05,.051,.05,metal,.024);
    }
    surfaceFinish(PlainSurface);
}

static void counter(double w,double d,double top,double thickness,const Decor &decor,Rect opening) {
    SurfaceFinish finish=decor.worktop==WoodTop ? OakSurface : decor.worktop==TerrazzoTop ? ChipSurface :
                         decor.worktop==QuartzTop ? MarbleSurface : StoneSurface;
    surfaceFinish(finish);
    slab({0,0,w,d},top-thickness,thickness,worktopColor(decor.worktop,decor.palette),opening);
    surfaceFinish(PlainSurface);
}

static void cabinetRun(double left,double right,double depth,const Decor &decor,bool island) {
    double span=right-left;
    if (span<mm(18)) return;
    if (span<mm(180)) {
        block(left+.012,depth-.14,mm(108),span-.024,.07,mm(733),materials[decor.palette].cabinet);
        return;
    }
    int n=(int)fmax(1,round(span/mm(550)));
    for (int i=0;i<n;++i) {
        double width=span/n,x=left+i*width;
        int count=i%3==1 || island ? 3 : 1;
        for (int j=0;j<count;++j) {
            double h=mm(737)/count,z=mm(108)+j*h;
            cabinetDoor(x+.014,depth-.07,z,width-.028,h-.016,decor,false);
        }
    }
}

static void ovenFront(double x,double y,const Decor &decor) {
    const double w=mm(600),base=mm(234);
    Color trim=hardwareColor(decor.metal,decor.palette);
    cabinetDoor(x+.014,y-.07,mm(108),w-.028,mm(120),decor,false);
    block(x+.01,y-.143,base,w-.02,.124,mm(600),0x262f33,.03);
    block(x+.073,y-.019,base+.09,w-.146,.015,1.37,0x414846,.03);
    block(x+.15,y-.004,base+.21,w-.30,.01,.98,0x1b2226,.027);
    for (int i=0;i<3;++i) block(x+.185,y+.006,base+.36+i*.28,w-.37,.009,.013,0x5b6665);
    block(x+.02,y-.017,base+1.54,w-.04,.03,.385,0x3b4549);
    block(x+w*.5-.21,y+.015,base+1.635,.42,.012,.18,0x15222b);
    for (int i=0;i<2;++i) {
        double end=x+.226+i*(w-.452);
        rod(end,y,base+1.733,end,y+.105,base+1.733,.092,trim);
        block(end-.011,y+.104,base+1.76,.022,.008,.042,0x243335);
        block(end-.034,y,base+1.37,.068,.14,.064,trim);
    }
    block(x+.15,y+.12,base+1.335,w-.3,.071,.089,trim,.032);
    surfaceFinish(LightSurface);
    for (int i=0;i<4;++i) block(x+w*.5-.16+i*.089,y+.027,base+1.681,.044,.008,.087,0xf2c08e);
    surfaceFinish(PlainSurface);
}

static void cupboards(double w,double d,const Decor &decor,bool island,double ovenCenter,Rect sink) {
    const double height=mm(900);
    shadow(.03,.08,0,w-.06,d-.08);
    block(.074,.04,.01,w-.148,d-.26,mm(110),0x574e45);
    slab({.02,.015,w-.04,d-.158},mm(105),mm(740),materials[decor.palette].cabinet,sink);
    block(.029,d-.146,mm(107),w-.058,.013,mm(737),0x594335);
    if (ovenCenter>0) {
        cabinetRun(0,ovenCenter-mm(300),d,decor,false);
        ovenFront(ovenCenter-mm(300),d,decor);
        cabinetRun(ovenCenter+mm(300),w,d,decor,false);
    } else cabinetRun(0,w,d,decor,island);
    counter(w,d,height,mm(55),decor,sink);
}

static void kitchenUnit(double w,double d,Article article,Configuration layout,const Decor &decor,Span window) {
    const Materials &style=materials[decor.palette];
    Color metal=hardwareColor(decor.metal,decor.palette);
    bool island=article==IslandUnit;
    Worktop appliancesOnTop={};
    if (article==KitchenUnit) appliancesOnTop=appliances(layout,w,decor);
    cupboards(w,d,decor,island,decor.oven ? midX(appliancesOnTop.hob) : 0,appliancesOnTop.sink);
    double top=mm(900);
    if (article!=KitchenUnit) {
        if (w>3.6) {
            if (island) {
                ellipsoid(w*.66,d*.5,top+.12,.62,.53,.18,style.accent);
                for (int i=0;i<6;++i)
                    ellipsoid(w*.66+.29*cos(i*2.4),d*.5+.24*sin(i*2.4),top+.29+i*.023,.16,.17,.16,
                              i%2 ? 0xf4ac47 : 0x94aa55,10);
                for (int i=0;i<2;++i) {
                    cylinder(w*.27+i*.6,d*.6,top,.22,.44,0xd5e2e4);
                    cylinder(w*.27+i*.6,d*.6,top+.441,.163,.014,0x674132);
                }
            } else modelPlant(w*.68,d*.5,top,.46);
        }
        return;
    }
    Rect sink=appliancesOnTop.sink,hob=appliancesOnTop.hob;
    double rim=top+mm(5),depth=mm(185);
    Rect bowl=sinkBowl(sink,decor.sink,decor.sinkRight,0);
    for (int i=0;i<(decor.sink==TwinSink ? 2 : 1);++i) {
        Rect r=i ? sinkBowl(sink,decor.sink,decor.sinkRight,1) : bowl;
        Rect surround=sink;
        if (decor.sink==TwinSink) {
            surround.w*=.5;
            surround.x+=i*surround.w;
        }
        surfaceFinish(SteelSurface);
        slab(surround,top-mm(8),mm(13),0xc2ccce,r);
        recessedBowl(r,rim,depth,mm(51),0xbec9cc);
        drain(midX(r),midY(r),rim-depth,true);
    }
    if (decor.sink==DrainboardSink) {
        double x=decor.sinkRight ? sink.x+.09 : right(bowl)+.053;
        for (int i=0;i<6;++i)
            block(x,sink.y+.139+i*.213,rim,sink.w-bowl.w-.218,.042,.021,0xb5c4c3,.019);
    }
    faucet(decor.sink==TwinSink ? midX(sink) : midX(bowl),.18,top,mm(360),metal,decor.sink==TwinSink ? -.62 : 0);
    surfaceFinish(GlazedSurface);
    block(hob.x,hob.y,top,hob.w,hob.h,.075,0x162026,.073);
    surfaceFinish(PlainSurface);
    int columns=hob.w<1.72 ? 1:2;
    for (int i=0;i<columns;++i) for (int j=0;j<2;++j) {
        double x=hob.x+hob.w*(i+.5)/columns,y=hob.y+hob.h*(j+.5)/2;
        double radius=i==j ? .28 : .236;
        if (decor.cooktop==Gas) {
            cylinder(x,y,top+.079,radius*.87,.056,0xb1a998);
            cylinder(x,y,top+.134,radius*.71,.067,0x393f41);
            for (int k=0;k<4;++k) {
                double dx=cos(k*pi*.5),dy=sin(k*pi*.5);
                rod(x+dx*.35,y+dy*.35,top+.082,x+dx*.308,y+dy*.308,top+.232,.036,0x677274);
                rod(x+dx*.308,y+dy*.308,top+.232,x+dx*.15,y+dy*.15,top+.232,.036,0x5b676b);
            }
            continue;
        }
        cylinder(x,y,top+.076,radius,.013,0xa7b5af);
        cylinder(x,y,top+.09,radius-.029,.005,0x273538);
        cylinder(x,y,top+.096,.13,.025,0x455257);
    }
    for (int i=0;i<2*columns;++i) {
        double x=midX(hob)+.226*(i-columns+.5);
        if (decor.cooktop==Gas) cylinder(x,bottom(hob)-.042,top+.078,.075,.097,metal);
        else cylinder(x,bottom(hob)-.072,top+.077,.032,.023,0xe9eee6);
    }
    Rect first=decor.sinkRight ? hob : sink,last=decor.sinkRight ? sink : hob;
    if (last.x-right(first)>1.65) {
        double x=right(first)+.28;
        block(x,.53,top,1.05,.86,.064,oak,.11);
        ellipsoid(x+.38,.91,top+.18,.14,.16,.15,0xce5537);
        ellipsoid(x+.71,1.06,top+.19,.14,.16,.14,0xb14128);
    }
    pointLight(midX(hob),.94,5.29,.43);
    if (decor.storage!=NoUpperUnits) pointLight(midX(sink),.91,4.69,.62);
    if (!showWallFixtures()) return;
    wallTiles(0,0,top,w,1.89,decor);
    double left=layout==ThreeWalls ? 1.09 : 0;
    double end=layout==CornerKitchen || layout==ThreeWalls ? w-1.09 : w;
    int n=(int)ceil((end-left)/2);
    for (int i=0;i<n && decor.storage!=NoUpperUnits;++i) {
        double span=(end-left)/n,x=left+i*span;
        if (x<right(hob) && x+span>hob.x) continue;
        if (window.end>window.start && x<window.end+.2 && x+span>window.start-.2) continue;
        if (decor.storage==OpenShelves || (decor.storage==MixedStorage && i==1 && n>4)) {
            for (int k=0;k<3;++k) {
                double z=4.95+k*1.06;
                block(x,0,z,span,.93,.077,walnut);
                int display=(k+2*i)%5;
                if (display==0) {
                    modelPlant(x+span*.5,.43,z+.079,.39);
                } else if (display==1) {
                    for (int dish=0;dish<5;++dish) cylinder(x+span*.5,.46,z+.08+dish*.067,.392,.058,porcelain);
                } else if (display==2) {
                    for (int j=0;j<2;++j) {
                        double center=x+span*(.29+.42*j);
                        cylinder(center,.45,z+.08,.164,.315,j ? style.accent : porcelain);
                        cylinder(center+.188,.46,z+.201,.073,.092,j ? style.accent : porcelain);
                        cylinder(center,.45,z+.396,.123,.007,0x71452a);
                    }
                } else {
                    for (int j=0;j<3;++j) {
                        double center=x+span*(.2+.3*j);
                        double h=.39+((i+k+j)%3)*.137;
                        cylinder(center,.51,z+.08,.16,h,j==1 ? 0xb69c7b : display==3 ? porcelain : style.accent);
                        cylinder(center,.51,z+.08+h,.165,.044,oak);
                    }
                }
            }
            continue;
        }
        block(x+.014,.024,4.82,span-.028,1,3.02,style.cabinet);
        cabinetDoor(x+.014,1.09,4.82,span-.028,3.02,decor,true);
        surfaceFinish(LightSurface);
        block(x+.054,.81,4.79,span-.108,.16,.03,0xffefc1);
        surfaceFinish(PlainSurface);
    }
    surfaceFinish(SteelSurface);
    block(midX(hob)-.58,0,5.45,1.16,.88,2.39,steel,.076);
    block(hob.x-.06,.02,5.36,hob.w+.12,1.57,.21,0x414c4d,.063);
    block(hob.x+.04,1.56,5.405,hob.w-.08,.045,.11,0x293234);
    surfaceFinish(PlainSurface);
    for (int i=-1;i<=1;++i) {
        cylinder(midX(hob)+i*.1,1.606,5.432,.021,.043,i ? 0x8ea2a8 : 0xffda9b);
        block(midX(hob)+i*.1-.019,1.625,5.449,.038,.007,.006,0x405056);
    }
}

static void toiletModel(double w,double d,Toilet toilet,Color metal) {
    double x=w*.5;
    if (toilet==SquatPan) {
        block(0,0,.019,w,d,.115,porcelain,.21);
        block(x-.39,.11,.136,.78,d-.22,.012,0x99afb1,.36);
        block(x-.31,.2,.15,.62,d-.41,.011,0xc0d6d8,.29);
        cylinder(x,.49,.163,.184,.016,0x506a70);
        for (int i=0;i<2;++i) for (int j=0;j<7;++j)
            block(i ? w-.42 : .1,.31+j*.2,.137,.32,.057,.036,0xdce4e1,.02);
        if (showWallFixtures()) {
            cylinder(x,.087,.15,.063,2.31,steel);
            block(x-.42,.03,2.4,.84,.094,.65,metal,.067);
            block(x-.18,.13,2.61,.36,.034,.23,0xdfedef,.04);
        }
        return;
    }
    surfaceFinish(PolishedSurface);
    double y=d-.84;
    bool mounted=toilet==WallHung;
    shadow(.07,.07,.016,w-.14,d-.14,.28);
    if (mounted) {
        block(.13,0,.64,w-.26,.59,.65,porcelain,.11);
        if (showWallFixtures()) {
            block(x-.42,0,3.08,.84,.055,.5,metal,.057);
            block(x-.31,.056,3.17,.36,.029,.31,porcelain,.035);
            block(x+.08,.056,3.17,.23,.029,.31,porcelain,.035);
        }
    } else {
        block(.14,.04,.015,w-.28,d-.53,.83,porcelain,.34);
        if (toilet==FloorMounted) {
            block(.02,.02,.86,w-.04,.54,1.75,porcelain,.13);
            block(0,.007,2.6,w,.58,.08,0xe4e5db,.14);
            cylinder(x,.29,2.685,.096,.023,metal);
        } else {
            block(.045,.02,.23,w-.09,.78,1.13,porcelain,.24);
            block(.12,.16,1.33,w-.24,.66,.22,0xe3edeb,.18);
            block(x-.21,.801,1.434,.42,.033,.047,0x3888a0);
        }
    }
    profile(x,y-.082,.58,w*.325,.54,x,y-.026,.79,w*.452,.735,porcelain);
    profile(x,y-.026,.79,w*.452,.735,x,y,1.076,w*.49,.817,porcelain);
    profile(x,y,1.076,w*.49,.817,x,y,1.25,w*.494,.829,porcelain);
    ovalRim(x,y,1.249,w*.494,.829,.121,.045,porcelain);
    profile(x,y,1.251,w*.494-.121,.708,x,y,1.108,w*.344,.616,0xf3f5f2);
    profile(x,y,1.108,w*.344,.616,x,y-.118,.89,w*.212,.343,0xbacbc8);
    cylinder(x,y-.118,.874,w*.224,.025,0x98b4b8);
    ovalRim(x,y+.008,1.3,w*.49,.815,.153,.056,0xfdfbf7);
    ovalRim(x,y+.008,1.356,w*.49-.021,.794,.114,.029,0xfffef8);
    surfaceFinish(PlainSurface);
    for (int i=-1;i<=1;i+=2) block(x+i*.31-.064,y-.784,1.273,.128,.135,.111,metal,.043);
}

static void vanity(double w,double d,const Decor &decor) {
    const Materials &style=materials[decor.palette];
    Color metal=hardwareColor(decor.metal,decor.palette);
    double x=w*.5;
    bool bowl=decor.basin==Vessel;
    bool pedestal=decor.basin==Pedestal;
    double top=bowl ? mm(732) : mm(800);
    Rect opening=bowl ? Rect{} : Rect{.19,.31,w-.38,d-.47};
    if (pedestal) {
        surfaceFinish(PolishedSurface);
        shadow(.2,.13,0,w-.4,d-.23,.26);
        profile(x,d*.46,.01,.31,.28,x,d*.46,1.92,.245,.24,porcelain);
        profile(x,d*.46,1.92,.245,.24,x,d*.46,2.39,.42,.351,porcelain);
        slab({.024,.019,w-.048,d-.042},2.33,top-2.33,porcelain,opening);
        surfaceFinish(PlainSurface);
    } else {
        slab({.04,.05,w-.08,d-.18},.77,top-.89,style.cabinet,opening);
        double drawer=(top-.92)*.5;
        for (int j=0;j<2;++j) cabinetDoor(.05,d-.06,.77+j*drawer,w-.1,drawer-.016,decor,false);
        counter(w,d,top,.139,decor,opening);
    }
    surfaceFinish(PolishedSurface);
    if (bowl) {
        double r=fmin((d-.26)*.48,w*.42),y=d-r-.039;
        profile(x,y,top,r*.64,r*.64,x,y,top+.222,r*.953,r*.953,porcelain);
        profile(x,y,top+.222,r*.953,r*.953,x,y,top+.324,r,r,porcelain);
        ovalRim(x,y,top+.323,r,r,.073,.113,porcelain);
        profile(x,y,top+.331,r-.073,r-.073,x,y,top+.159,r*.707,r*.707,porcelain);
        profile(x,y,top+.159,r*.707,r*.707,x,y,top+.083,r*.53,r*.53,0xe2e7e6);
        cylinder(x,y,top+.069,r*.53,.014,0xcedad9);
        drain(x,y,top+.083,false);
        faucet(x,.113,top,mm(310),metal);
    } else {
        slab({.12,.22,w-.24,d-.32},top,.14,porcelain,opening);
        recessedBowl(opening,top+.14,mm(126),mm(72),porcelain);
        drain(midX(opening),midY(opening),top+.14-mm(126),false);
        faucet(w*.5,.13,top,.75,metal);
    }
    double width=w-.12,height=decor.mirror==RoundMirror ? width : 2.93;
    double base=5.04-height*.5;
    pointLight(x,.41,base+height,.64);
    if (!showWallFixtures()) return;
    surfaceFinish(SteelSurface);
    mirrorPanel(x,.095,base,width,height,decor.mirror,metal);
    surfaceFinish(MirrorSurface);
    mirrorPanel(x,.108,base+.069,width-.134,height-.138,decor.mirror,0x9ab2bb);
    surfaceFinish(LightSurface);
    block(.11,.027,base+height+.061,w-.22,.218,.078,0xffedc6);
    surfaceFinish(PlainSurface);
}

static void showerHose(double x,double wall,double z,double end,double height,double drop,Color metal) {
    double a=x,b=wall,c=z;
    for (int i=1;i<=10;++i) {
        double t=i*.1;
        double nextX=x+(end-x)*(.5-.5*cos(t*pi)),nextY=wall+.135*sin(t*pi);
        double nextZ=z+(height-z)*t-4*drop*t*(1-t);
        rod(a,b,c,nextX,nextY,nextZ,.023,metal);
        a=nextX;b=nextY;c=nextZ;
    }
}

static void showerSet(double x,double wall,ShowerType type,Color metal) {
    if (type!=HandShower) {
        cylinder(x,wall+.15,3.18,.048,3.94,metal);
        block(x-.046,wall+.093,7.01,.092,1.26,.114,metal,.045);
        if (type==RoundShower) {
            cylinder(x,wall+1.22,6.94,.411,.12,metal);
            cylinder(x,wall+1.22,6.91,.369,.042,0xc2ccc9);
        } else {
            block(x-.55,wall+.67,6.948,1.1,1.1,.116,metal,.042);
            block(x-.506,wall+.714,6.93,1.012,1.012,.021,0xc5d2d1);
            for (int i=0;i<5;++i) for (int j=0;j<5;++j)
                cylinder(x-.38+i*.19,wall+.84+j*.19,6.901,.027,.03,steel);
        }
    }
    if (type==HandShower || type==DualShower) {
        double rail=type==DualShower ? x-.58 : x;
        cylinder(rail,wall+.176,3.54,.041,2.55,metal);
        for (int i=0;i<2;++i) block(rail-.051,wall,3.59+i*2.34,.102,.206,.1,metal);
        block(rail-.078,wall+.13,5.023,.16,.239,.136,metal);
        showerHose(x+.14,wall+.299,3.19,rail,4.906,2.29,metal);
        rod(rail,wall+.299,4.906,rail,wall+.52,5.564,.063,metal);
        rod(rail,wall+.51,5.54,rail,wall+.614,5.509,.225,metal);
        rod(rail,wall+.61,5.51,rail,wall+.629,5.504,.19,0xd3e3e0);
    }
    block(x-.31,wall+.01,3.12,.62,.22,.38,metal,.086);
    block(x-.13,wall+.205,3.22,.26,.122,.17,0xc8d7d5,.037);
}

static void bathroomUnit(double w,double d,Article article,const Decor &decor) {
    const Materials &style=materials[decor.palette];
    Color metal=hardwareColor(decor.metal,decor.palette);
    if (article==ToiletBowl) {
        toiletModel(w,d,decor.toilet,metal);
        if (decor.rinseSpray && showWallFixtures()) {
            double x=w+.198;
            block(x-.064,.015,2.42,.13,.155,.13,metal,.04);
            block(x-.072,.06,2.961,.144,.172,.093,metal,.028);
            showerHose(x,.137,2.48,x+.093,2.895,1.745,metal);
            rod(x+.093,.146,2.89,x-.015,.201,3.368,.056,metal);
            rod(x-.015,.2,3.368,x-.045,.394,3.349,.081,metal);
        }
        return;
    }
    if (article==Basin) {vanity(w,d,decor);return;}
    if (article==BathBody) {
        shadow(.05,.08,0,w-.08,d-.1,.29);
        if (decor.ovalTub) {
            double x=w*.5,y=d*.5;
            profile(x,y,.023,x*.76,y*.73,x,y,.486,x*.87,y*.85,porcelain);
            profile(x,y,.486,x*.87,y*.85,x,y,1.86,x,y,porcelain);
            ovalRim(x,y,1.857,x,y,.115,.092,porcelain);
            ovalRim(x,y,1.823,x-.079,y-.079,y-.079,.02,0xb2d7dd);
            ovalRim(x,y,1.847,x-.198,y-.198,.015,.007,0xc3e2e5);
            if (showWallFixtures()) {
                block(x-.36,.011,2.188,.72,.13,.251,metal,.062);
                block(x-.058,.126,2.281,.116,.584,.082,metal,.025);
                cylinder(x,.644,2.237,.057,.073,metal);
            }
            return;
        }
        block(0,0,.023,w,d,1.68,porcelain,.41);
        block(.142,.142,1.7,w-.284,d-.284,.044,0xd4e3df,.59);
        block(.21,.21,1.749,w-.42,d-.42,.019,0x9bcbd4,.63);
        cylinder(.69,d*.5,1.769,.086,.016,steel);
        faucet(.49,.11,1.76,.82,metal);
        block(w-1.52,d-.35,1.78,1.04,.46,.063,style.textile,.05);
        block(w-1.52,d-.026,.79,1.04,.053,1.03,style.textile,.026);
        return;
    }
    if (article==ShowerBase) {
        block(0,0,.015,w,d,.114,porcelain,.04);
        block(.084,.082,.131,w-.168,d-.164,.012,0xcfdeda,.054);
        block(.12,.17,.145,.046,d-.18,.084,metal);
        if (showWallFixtures()) {
            for (int i=0;i<2;++i) block(.113,.18+i*(d-.22),.155,.064,.07,6.52,metal);
            block(.109,.173,6.66,.075,d-.164,.085,metal);
            block(.109,d-.183,2.77,.091,.15,1.22,metal);
        }
    }
    double x=w*.5,y=d*.5;
    cylinder(x,y,article==Drain ? .035 : .145,.157,.017,steel);
}

void furnishModel(const Space &room,double height,WallFittings wall) {
    int turn=roomTurn(room);
    double w=turn%2 ? room.bounds.h : room.bounds.w;
    double d=turn%2 ? room.bounds.w : room.bounds.h;
    Fittings set=fittings(room.kind,room.decor,w,d);
    const Materials &style=materials[room.decor.palette];
    for (int i=0;i<set.count;++i) {
        Fitting item=set.pieces[i];
        Rect r=turnBounds(room.bounds,item.bounds,turn);
        modelOrigin(r,(turn+item.turn)%4,height);
        double width=item.turn%2 ? item.bounds.h : item.bounds.w;
        double depth=item.turn%2 ? item.bounds.w : item.bounds.h;
        identifyFurniture(i,width,depth);
        if (item.article==Wardrobe || item.article==Bookcase || item.article==Refrigerator || item.article==MediaUnit) {
            double top=item.article==MediaUnit ? 4.72 : item.article==Refrigerator ? 5.97 : 6.93;
            if (inFrontOfWalker(r,height+top)) {
                shadow(.04,.05,0,width-.08,depth-.1,.29);
                block(.03,.03,.02,width-.06,depth-.06,.62,style.cabinet,.024);
                block(.01,.01,.64,width-.02,depth-.02,.07,style.surface,.015);
                continue;
            }
        }
        if ((item.article==FruitTree || item.article==ShadeTree) && inFrontOfWalker(r,height+width*1.38)) {
            cylinder(width*.5,depth*.5,0,width*.06,.65,0x775039);
            continue;
        }
        if (item.article>=SingleFrame) {
            if (item.article==Car) parkedCar(width,depth);
            else furnishingModel(item.article,item.colour==paletteCount ? style : materials[item.colour],{width,depth});
        } else if (item.article==Refrigerator) {
            shadow(0,0,0,width,depth);
            bool black=room.decor.fridge==BlackSteel;
            bool panel=room.decor.fridge==CabinetPanel;
            Color shell=panel ? style.cabinet : black ? 0x323b3e : 0xb6c1c1;
            surfaceFinish(panel ? TimberSurface : SteelSurface);
            block(.02,.01,.052,width-.04,depth-.15,5.97,shell,.083);
            if (panel) {
                cabinetDoor(.033,depth-.061,.16,width-.066,1.69,room.decor,false);
                cabinetDoor(.033,depth-.061,1.9,width-.066,4.02,room.decor,true);
            } else {
                block(.033,depth-.143,.16,width-.066,.099,1.69,black ? 0x313c41 : 0xc9d2d2,.046);
                block(.033,depth-.143,1.9,width-.066,.099,4.02,black ? 0x414c51 : 0xdbe2df,.046);
                Color pull=black ? 0x1d272b : steel;
                block(.15,depth-.058,2.34,.084,.097,2.54,pull,.042);
                block(.15,depth-.058,1.54,width-.3,.096,.071,pull,.033);
                block(width-.61,depth-.039,4.59,.32,.027,.07,pull,.012);
            }
            surfaceFinish(PlainSurface);
        } else if (room.kind==Kitchen) {
            Span window={wall.kitchenWindow.start-item.bounds.x,wall.kitchenWindow.end-item.bounds.x};
            kitchenUnit(width,depth,item.article,set.layout,room.decor,window);
        }
        else {
            bathroomUnit(width,depth,item.article,room.decor);
            if ((item.article==Drain || item.article==ShowerBase) && wall.shower) {
                modelOrigin(room.bounds,wall.wetSide,height);
                if (showWallFixtures()) showerSet(wall.shower,insideWall,room.decor.shower,hardwareColor(room.decor.metal,room.decor.palette));
            }
        }
    }
}
