#include "model.h"

static constexpr Color plaster=0xfff9ed;
static constexpr Color frame=0x475659;
static constexpr Color timber=0xb78558;
static constexpr double ceiling=9.45;
static constexpr double lintel=7.35;

static void wall(double x, double length, Color paint) {
    if (length<.001) return;
    block(x,-.145,0,length,.29,ceiling,paint);
    block(x,-.17,0,length,.34,.34,0xe4d4bd);
    block(x,-.18,.34,length,.36,.042,0xfff8e6);
    block(x,-.16,ceiling-.19,length,.32,.19,0xe6dece);
    block(x,-.175,ceiling-.09,length,.35,.09,0xfaf6ea);
    shadow(x+.07,.16,0,length-.14,.11,.2);
}

void interiorWall(double x, double length, bool window, bool outside) {
    if (length<.001) return;
    Color paint=outside ? 0xfff8e8 : plaster;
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

void doorFrame(double start, double width) {
    double end=start+width;
    block(start,-.145,lintel,width,.29,ceiling-lintel,plaster);
    block(start,-.16,ceiling-.19,width,.32,.19,0xe6dece);
    for (int i=0;i<2;++i) {
        double x=i ? end-.05 : start-.19;
        block(x,-.186,0,.24,.372,lintel+.17,timber);
        block(x+.032,-.201,.03,.176,.402,lintel+.1,0xd5aa7e);
        block(x+(i ? 0 : .185),-.146,0,.055,.29,lintel,0x846247);
    }
    block(start-.19,-.19,lintel,width+.38,.38,.22,timber);
    block(start-.16,-.2,lintel+.027,width+.32,.4,.166,0xd7ad85);
    block(start,-.17,.015,width,.34,.03,0xc59d72);
}

static void stairFlight(double w, double d, bool ascending) {
    bool folded=w>=5.5 && d>=7.5;
    double landing=folded ? fmin(2.5,d*.2) : 0;
    double walk=folded ? fmin(2.65,d*.24) : fmin(1.8,d*.15);
    int count=folded ? 9 : 17;
    double step=(d-landing-walk)/count;
    double flight=folded ? w*.5 : w;
    double rise=storeyHeight/(folded ? 2*count : count);
    if (!ascending) {
        for (int i=0;i<2;++i) {
            double x=i ? w-.23 : .15;
            block(x,.28,.02,.08,d-walk,3.04,frame);
            block(x-.043,.24,3.05,.16,d-walk+.1,.12,timber);
        }
        block(.15,.2,.02,w-.3,d-walk-.16,.012,0x8c7863);
        for (int i=0;i<10;++i) block(.23,.23+i*(d-walk-.23)/10,.037,w-.46,.036,.013,0xecd4b7);
        return;
    }
    for (int i=0;i<count;++i) {
        double y=d-walk-(i+1)*step;
        double z=rise*(i+1);
        block(.16,y,z-rise-.04,flight-.19,step+.05,rise,timber);
        block(.14,y,z-.044,flight-.15,step+.094,.078,0xf3d6ae);
        if (folded) {
            double height=storeyHeight-z+rise;
            block(flight+.03,y,height-rise-.04,flight-.19,step+.05,rise,0xbc9067);
            block(flight+.01,y,height-.044,flight-.15,step+.09,.078,0xf3d6ae);
            block(flight-.044,y,z,.088,.08,2.94,frame);
            block(flight-.078,y,z+2.94,.156,step+.07,.095,timber);
        }
    }
    if (folded) block(.15,.15,storeyHeight/2-.22,w-.3,landing-.13,.22,0xe4c096);
}

void roomDetails(const Space &room, int level, bool upward) {
    int turn=furnitureTurns(room.kind,room.bounds,room.turns);
    double w=turn%2 ? room.bounds.h : room.bounds.w;
    double d=turn%2 ? room.bounds.w : room.bounds.h;
    if (!enclosed(room.kind)) return;
    if (room.kind==Stairs && (upward || level>0)) stairFlight(w,d,upward);
    if (room.kind==Stairs && upward) return;
    block(0,0,ceiling,w,d,.17,0xffffff);
    double lamps=w>16 ? 3 : w>9 ? 2 : 1;
    int rows=d>16 ? 3 : d>9 ? 2 : 1;
    for (int i=0;i<lamps;++i) for (int j=0;j<rows;++j) {
        double x=w*(i+.5)/lamps,y=d*(j+.5)/rows;
        block(x-.26,y-.26,ceiling-.04,.52,.52,.041,0xece3cd);
        block(x-.21,y-.21,ceiling-.052,.42,.42,.012,0xffffee);
    }
    if (room.kind==Dining || room.kind==Hall) {
        double x=w*.5,y=d*.46;
        cylinder(x,y,7.79,.038,ceiling-7.79,frame);
        cylinder(x,y,7.14,.84,.68,0xe8b778);
        for (int i=0;i<18;++i) {
            double a=i*2*pi/18;
            cylinder(x+.84*cos(a),y+.84*sin(a),7.14,.026,.67,0xc48a53);
        }
        ellipsoid(x,y,7.14,.81,.81,.12,0xfff0c1,12);
    }
}
