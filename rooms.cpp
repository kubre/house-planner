#include "model.h"

static constexpr Color frame=0x475659;
static constexpr Color timber=0xb78558;
static constexpr double ceiling=9.45;
static constexpr double lintel=7.35;

static void wall(double x,double length,double height,Color paint,WallView view,SurfaceFinish finish,double depth) {
    if (length<.001) return;
    surfaceFinish(finish);
    double back=.145-depth;
    block(x,back,0,length,depth,height,paint);
    surfaceFinish(PlainSurface);
    if (view==FullWall) {
        block(x,0,0,length,.17,.34,0xe4d4bd);
        block(x,0,.34,length,.18,.042,0xfff8e6);
        block(x,0,height-.19,length,.16,.19,0xe6dece);
        block(x,0,height-.09,length,.175,.09,0xfaf6ea);
        shadow(x+.07,.16,0,length-.14,.11,.2);
    } else {
        block(x,back,height,length,depth,.066,0xd3c0a7);
        block(x,back,.025,length,depth,.23,0xd4c4ae);
        shadow(x,0,0,length,.29,.23);
    }
}

static void windowCover(const WindowOpening &window,double top,Palette palette) {
    double x=window.start,w=window.width;
    bool full=top>=window.head;
    if (window.cover==Uncovered) return;
    if (full) {
        block(x-.21,.14,top+.13,w+.42,.18,.12,timber,.03);
        block(x-.19,.17,top+.119,w+.38,.21,.04,frame);
    }
    if (window.cover==Drapes) {
        double length=fmin(.89,w*.21);
        unsigned cloth=materials[palette].textile;
        double bottom=window.sill>3.1 ? window.sill+.05 : .19;
        surfaceFinish(FabricSurface);
        for (int side=0;side<2;++side) {
            double start=x+(side ? w-length+.21 : -.21);
            block(start,.245,bottom,length,.051,top-bottom+.134,cloth);
            for (int i=0;i<6;++i) {
                double a=start+(i+.5)*length/6;
                cylinder(a,.307,bottom+.04*cos(i*2),length*.097,top-bottom+.112,cloth);
                if (full) cylinder(a,.299,top+.087,.029,.12,frame);
            }
        }
        surfaceFinish(PlainSurface);
    } else if (window.cover==SlattedBlind) {
        int count=(int)ceil((window.head-window.sill)/.18);
        double interval=(window.head-window.sill)/count;
        surfaceFinish(TimberSurface);
        for (int i=0;i<count;++i) {
            double z=window.sill+interval*i+.043;
            if (z>top) break;
            block(x,.142,z,w,.12,.061,timber);
        }
        surfaceFinish(PlainSurface);
        for (int i=0;i<2;++i)
            block(x+(i ? .85 : .15)*w,.243,window.sill,.024,.028,top-window.sill,frame);
    } else {
        surfaceFinish(FabricSurface);
        block(x,.172,window.sill+.04,w,.04,top-window.sill,0xe3dbc5);
        surfaceFinish(PlainSurface);
        block(x-.019,.15,window.sill+.015,w+.038,.107,.085,timber);
        cylinder(x+w+.127,.28,window.sill+.36,.014,top-window.sill-.25,frame);
        cylinder(x+w+.127,.28,window.sill+.19,.042,.18,timber);
    }
}

void interiorWall(double x,double length,double height,const WindowOpening *window,const Space &room,WallView view,WallFinish finish,double depth) {
    if (length<.001) return;
    SurfaceFinish surface=finish==OakSlats ? SlatSurface : finish==LimestoneWall ? AshlarSurface : PlainSurface;
    Color paint=wallColor(room,finish);
    if (view==FullWall) height=ceiling;
    if (!window || height<=window->sill+.32) {
        wall(x,length,height,paint,view,surface,depth);
        return;
    }
    double a=window->start,w=window->width,b=a+w;
    wall(x,a-x,height,paint,view,surface,depth);
    wall(b,x+length-b,height,paint,view,surface,depth);
    double low=window->sill,high=fmin(window->head,height);
    surfaceFinish(surface);
    double back=.145-depth;
    block(a,back,0,w,depth,low,paint);
    surfaceFinish(PlainSurface);
    block(a,back,0,w,depth,.34,0xe4d4bd);
    if (height>high) {
        surfaceFinish(surface);
        block(a,back,high,w,depth,height-high,paint);
        surfaceFinish(PlainSurface);
        if (view==FullWall) block(a,back,height-.19,w,depth,.19,0xe6dece);
        else block(a,back,height,w,depth,.066,0xd3c0a7);
    }
    block(a-.12,back,low-.081,w+.24,depth+.09,.105,0xe7c8a2,.032);
    double plane=.145-depth*.5;
    if (view!=FullWall || window->frosted) {
        surfaceFinish(GlassSurface);
        block(a,plane-.042,low,w,.084,high-low,window->frosted ? 0xc6d6d5 : 0xaed0d7);
        surfaceFinish(PlainSurface);
    }
    for (int i=0;i<=window->panes;++i)
        block(a+i*w/window->panes-.048,plane-.097,low,.096,.194,high-low,frame);
    for (int i=0;i<2;++i) block(a,plane-.096,i ? high-.103 : low,w,.192,.103,frame);
    if (window->head-low>3.4 && high>window->head-1.31)
        block(a,plane-.067,window->head-1.31,w,.134,.083,frame);
    windowCover(*window,high,room.decor.palette);
}

void doorFrame(double start,double width,Color paint,DoorType type,double height,double depth) {
    if (type==NoPartition) return;
    double end=start+width;
    if (height>lintel) {
        block(start,.145-depth,lintel,width,depth,height-lintel,paint);
        block(start,0,height-.19,width,.16,.19,0xe6dece);
    }
    if (type==OpenPassage) return;
    if (depth>.145 && type!=Archway) {
        for (int i=0;i<2;++i) block(i ? end-.05 : start-.05,.145-depth,0,.1,depth-.145,fmin(height,lintel),timber);
        if (height>lintel) block(start,.145-depth,lintel-.03,width,depth-.145,.03,timber);
    }
    if (type==Archway) {
        archLintel(start,width,lintel,height,paint);
        return;
    }
    if (type==PocketDoor) {
        Color wood=0x956043;
        for (int i=0;i<2;++i) {
            double x=i ? end-.055 : start-.185;
            block(x,0,0,.24,.174,fmin(height,lintel+.1),frame);
            surfaceFinish(TimberSurface);
            block(x+.022,.036,.06,.196,.151,fmin(height,lintel)-.06,wood);
            surfaceFinish(PlainSurface);
            if (height>3.47) block(x+.084,.181,2.8,.077,.056,.66,0xe1ba7b);
        }
        if (height>=lintel+.1) {
            block(start-.2,0,lintel,width+.4,.21,.11,frame);
            block(start-.2,.184,lintel+.06,width+.4,.087,.16,wood);
        }
        return;
    }
    for (int i=0;i<2;++i) {
        double x=i ? end-.05 : start-.19;
        block(x,0,0,.24,.186,fmin(height,lintel+.17),timber);
        block(x+.032,0,.03,.176,.201,fmin(height-.03,lintel+.1),0xd5aa7e);
        block(x+(i ? 0 : .185),0,0,.055,.145,fmin(height,lintel),0x846247);
    }
    if (height>lintel+.22) {
        block(start-.19,0,lintel,width+.38,.19,.22,timber);
        block(start-.16,0,lintel+.027,width+.32,.2,.166,0xd7ad85);
    }
    block(start,0,.015,width,.17,.03,0xc59d72);
}

void roomDetails(const Space &room,bool upward,bool cutaway) {
    int turn=roomTurn(room);
    double w=turn%2 ? room.bounds.h : room.bounds.w;
    double d=turn%2 ? room.bounds.w : room.bounds.h;
    if (!enclosed(room)) return;
    if (room.kind==Stairs && upward) {
        Color paint=wallPaint(room);
        if (stairRun(room).folded) {
            double width=fmin(4.4,w-.94),left=(w-width)*.5;
            block(left,.162,7.8,width,.082,5.62,0x76533e);
            int count=(int)ceil(width/.168);
            for (int i=0;i<count;++i)
                block(left+i*width/count,.217,7.8,width/count-.039,.096,5.62,timber);
            block(w*.5-.055,.308,8.46,.11,.11,3.87,frame);
            block(w*.5-.03,.413,8.56,.06,.074,3.66,0xffedc2);
            for (int i=-1;i<=1;i+=2) {
                block(w*.5+i*.52-.055,.308,9.12,.11,.11,2.55,frame);
                block(w*.5+i*.52-.03,.413,9.2,.06,.074,2.39,0xffedc2);
            }
        }
        for (int i=0;i<2;++i) {
            block(i ? w-.146 : 0,0,ceiling,.146,d,storeyHeight-ceiling,paint);
            block(0,i ? d-.146 : 0,ceiling,w,.146,storeyHeight-ceiling,paint);
        }
        return;
    }
    CeilingLamp lamp=room.decor.lamp;
    if (lamp==AutoLamp) lamp=room.kind==Dining || room.kind==Hall ? WovenShade : Downlights;
    double x=w*.5,y=d*.5;
    if (lamp==WovenShade) pointLight(x,y,7.17,1.42);
    if (lamp==GlobeCluster) pointLight(x,y,7.53,1.86);
    if (lamp==LinearPendant) pointLight(x,y,7.35,1.63);
    if (cutaway) return;
    block(0,0,ceiling,w,d,.17,0xffffff);
    double lamps=w>16 ? 3 : w>9 ? 2 : 1;
    int rows=d>16 ? 3 : d>9 ? 2 : 1;
    for (int i=0;i<lamps;++i) for (int j=0;j<rows;++j) {
        double x=w*(i+.5)/lamps,y=d*(j+.5)/rows;
        block(x-.26,y-.26,ceiling-.04,.52,.52,.041,0xece3cd);
        surfaceFinish(LightSurface);
        block(x-.21,y-.21,ceiling-.052,.42,.42,.012,0xffffee);
        surfaceFinish(PlainSurface);
    }
    if (lamp==WovenShade) {
        cylinder(x,y,7.79,.038,ceiling-7.79,frame);
        surfaceFinish(LightSurface);
        cylinder(x,y,7.14,.84,.68,0xe8b778);
        surfaceFinish(PlainSurface);
        for (int i=0;i<18;++i) {
            double a=i*2*pi/18;
            cylinder(x+.84*cos(a),y+.84*sin(a),7.14,.026,.67,0xc48a53);
        }
        surfaceFinish(LightSurface);
        ellipsoid(x,y,7.14,.81,.81,.12,0xfff0c1,12);
        surfaceFinish(PlainSurface);
    } else if (lamp==GlobeCluster) {
        cylinder(x,y,9.34,.49,.11,frame);
        for (int i=0;i<3;++i) {
            double cx=x+.42*cos(i*2*pi/3),cy=y+.42*sin(i*2*pi/3),z=7.36+i*.45;
            cylinder(cx,cy,z,.023,9.36-z,frame);
            cylinder(cx,cy,z+.27,.121,.18,0xc59452);
            surfaceFinish(LightSurface);
            ellipsoid(cx,cy,z,.34,.34,.34,0xffedc9,14);
            surfaceFinish(PlainSurface);
        }
    } else if (lamp==LinearPendant) {
        double half=fmin(fmax(w,d)*.32,2.5);
        bool along=w>=d;
        for (int i=-1;i<=1;i+=2)
            cylinder(x+(along ? i*half*.71 : 0),y+(along ? 0 : i*half*.71),7.59,.018,ceiling-7.59,frame);
        double a=along ? half : .123,b=along ? .123 : half;
        block(x-a,y-b,7.45,2*a,2*b,.2,0x2c3335,.043);
        surfaceFinish(LightSurface);
        block(x-a+.027,y-b+.027,7.414,2*a-.054,2*b-.054,.042,0xfff3d7,.03);
        surfaceFinish(PlainSurface);
    }
}
