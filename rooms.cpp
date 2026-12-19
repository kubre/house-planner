#include "model.h"

static constexpr Color frame=0x475659;
static constexpr Color timber=0xb78558;
static constexpr double ceiling=9.45;
static constexpr double lintel=7.35;

static void wall(double x, double length, Color paint) {
    if (length<.001) return;
    block(x,0,0,length,.145,ceiling,paint);
    block(x,0,0,length,.17,.34,0xe4d4bd);
    block(x,0,.34,length,.18,.042,0xfff8e6);
    block(x,0,ceiling-.19,length,.16,.19,0xe6dece);
    block(x,0,ceiling-.09,length,.175,.09,0xfaf6ea);
    shadow(x+.07,.16,0,length-.14,.11,.2);
}

void interiorWall(double x, double length, bool window, Color paint) {
    if (length<.001) return;
    if (!window || length<4.6) {wall(x,length,paint);return;}
    double w=fmin(7.5,length*.61);
    double gap=(length-w)/2;
    double a=x+gap,b=a+w;
    wall(x,gap,paint);wall(b,gap,paint);
    block(a,-.145,0,w,.29,2.9,paint);
    block(a,-.17,0,w,.34,.34,0xe4d4bd);
    block(a,-.145,7.9,w,.29,ceiling-7.9,paint);
    block(a,-.16,ceiling-.19,w,.32,.19,0xe6dece);
    block(a-.12,-.28,2.85,w+.24,.71,.16,0xe7c8a2,.032);
    for (int i=0;i<3;++i) block(a+i*w*.5-.063,-.082,3,.126,.164,4.9,frame);
    for (int i=0;i<2;++i) block(a,-.085,i ? 7.76 : 3,w,.17,.14,frame);
    block(a,-.06,6.56,w,.12,.09,frame);
    block(a-.22,.16,8.14,w+.44,.25,.17,timber);
    for (int i=0;i<6;++i) {
        double d=.062*i;
        block(a-.06,.195,8.05-d,w+.12,.13,.049,0xe5ceaa);
    }
}

void doorFrame(double start, double width, Color paint) {
    double end=start+width;
    block(start,0,lintel,width,.145,ceiling-lintel,paint);
    block(start,0,ceiling-.19,width,.16,.19,0xe6dece);
    for (int i=0;i<2;++i) {
        double x=i ? end-.05 : start-.19;
        block(x,0,0,.24,.186,lintel+.17,timber);
        block(x+.032,0,.03,.176,.201,lintel+.1,0xd5aa7e);
        block(x+(i ? 0 : .185),0,0,.055,.145,lintel,0x846247);
    }
    block(start-.19,0,lintel,width+.38,.19,.22,timber);
    block(start-.16,0,lintel+.027,width+.32,.2,.166,0xd7ad85);
    block(start,0,.015,width,.17,.03,0xc59d72);
}

void roomDetails(const Space &room, bool upward) {
    int turn=roomTurn(room);
    double w=turn%2 ? room.bounds.h : room.bounds.w;
    double d=turn%2 ? room.bounds.w : room.bounds.h;
    if (!enclosed(room.kind)) return;
    if (room.kind==Stairs && upward) {
        Color paint=wallPaint(room);
        if (stairRun(w,d).folded) {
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
    if (room.kind==Dining || room.kind==Hall) {
        double x=w*.5,y=d*.46;
        cylinder(x,y,7.79,.038,ceiling-7.79,frame);
        pointLight(x,y,7.17,1.42);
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
    }
}
