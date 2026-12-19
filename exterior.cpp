#include "model.h"

static constexpr Color slate=0x596865;
static constexpr Color frame=0x33484a;
static constexpr Color wood=0xb27a51;

static void frontDoor(double x, double width) {
    block(x-.13,-.23,.04,width+.26,.26,7.58,frame);
    block(x,-.26,.12,width,.1,7.29,wood);
    for (int i=1;i<9;++i) block(x,-.275,i*.795,width,.04,.035,0x8b5f44);
    block(x+width-.35,-.38,2.83,.09,.11,1.82,0xe6d6b2);
    block(x-.32,-.58,.015,width+.64,.6,.11,0xd6cfbd);
    block(x-.48,-1.33,7.72,width+.96,1.37,.18,slate);
}

static void glazing(double x, double width, double sill, double height, bool shade) {
    double top=sill+height;
    block(x-.14,-.215,sill-.12,width+.28,.25,height+.25,frame);
    int count=(int)limit(ceil(width/2.9),1,6);
    double pane=width/count;
    for (int i=0;i<count;++i) {
        double a=x+pane*i+.064,w=pane-.128;
        surfaceFinish(GlassSurface);
        block(a,-.235,sill,w,.08,height,0x8eafb5);
        block(a,-.246,sill+height*.46,w,.05,height*.54,0xb5d4d7);
        block(a,-.25,top-height*.097,w,.04,height*.097,0x72979e);
        block(a+.11,-.254,sill,.09,.04,height*.88,0xc8e0dc);
        surfaceFinish(PlainSurface);
    }
    block(x-.23,-.37,sill-.17,width+.46,.4,.15,0xc3bfae);
    if (shade) {
        block(x-.4,-.79,top+.16,width+.8,.83,.22,slate);
        block(x-.36,-.8,top+.13,width+.72,.8,.066,wood);
    }
}

static void flowerBox(double x, double width, double z) {
    block(x,-.89,z,width,.86,.62,0xcfc7b4);
    block(x+.05,-.84,z+.61,width-.1,.74,.07,0x73583c);
    int count=(int)limit(ceil(width/.58),2,17);
    for (int i=0;i<count;++i) {
        double h=.81+.16*sin(i*2.4);
        ellipsoid(x+(i+.5)*width/count,-.52,z+h,.45,.39,h-.34,
                  i%3==0 ? 0x527953 : i%3==1 ? 0x759754 : 0x9aae63,7);
    }
}

static void outsideWall(Kind kind, double start, double end, double door, double doorWidth, bool roof, bool front, Color plaster, bool cabinets) {
    double length=end-start;
    if (length<.12) return;
    if (deck(kind)) {
        block(start,0,0,length,.36,.51,plaster);
        block(start,-.02,.51,length,.4,.07,slate);
        int n=(int)limit(ceil(length/.42),1,170);
        for (int i=0;i<=n;++i) {
            double size=i%8 && i<n ? .045 : .103;
            block(start+i*length/n-size*.5,.17-size*.5,.58,size,size,2.85,frame);
        }
        block(start,.1,.69,length,.14,.07,frame);
        block(start,.1,3.27,length,.14,.12,frame);
        block(start,.04,3.39,length,.26,.12,wood,.045);
        return;
    }
    block(start,-.075,0,length,.12,.36,slate);
    block(start,-.21,9.43,length,.27,.15,0x847665);
    block(start,-.28,9.58,length,.36,.42,plaster);
    if (roof) {
        block(start,-.15,10,length,.46,.79,plaster);
        block(start,-.22,10.78,length,.59,.115,slate);
    }
    if (doorWidth && door>=start && door<=end) {
        frontDoor(door-doorWidth*.5,doorWidth);
        if (door-start>5) glazing(start+1,door-start-doorWidth*.5-2,2.3,5.1,false);
        if (end-door>5) glazing(door+doorWidth*.5+1,end-door-doorWidth*.5-2,2.3,5.1,false);
        return;
    }
    if (length<3.1 || cabinets) return;
    double middle=(start+end)*.5;
    if (kind==Stairs || kind==Passage) {
        double width=fmin(4.1,length-.9);
        block(middle-width*.5,-.23,1.23,width,.3,7.65,0x769496);
        int n=(int)ceil(width/.46);
        for (int i=0;i<=n;++i)
            block(middle-width*.5+i*width/n-.086,-.46,1.14,.17,.35,7.82,wood);
        return;
    }
    bool small=kind==Bath || kind==Utility;
    double width=fmin(small ? 3.5 : kind==Hall ? 10 : 7,length*.62);
    double x=middle-width*.5;
    double sill=small ? 5.85 : kind==Kitchen ? 3.52 : kind==Hall ? 1.05 : 2.53;
    if (front && !small && length>6) {
        block(x-.51,-.082,.36,width+1.02,.12,9.08,wood);
        int n=(int)limit(ceil(width/.42),4,24);
        for (int i=1;i<n;++i) block(x-.51+i*(width+1.02)/n,-.105,.36,.035,.03,9.07,0x936343);
    }
    glazing(x,width,sill,7.95-sill,!small);
    if (!small && front && sill>=2 && width>3) flowerBox(x+.05,width-.1,sill-1.12);
}

static void supports(const Plan &plan, const Space &room) {
    Rect r=room.bounds;
    Color plaster=wallColors[plan.appearance.finish];
    for (int i=0;i<4;++i) {
        double x=i&1 ? r.w-.39 : .39,y=i&2 ? r.h-.39 : .39;
        Point p={r.x+x,r.y+y};
        bool clear=true;
        for (int j=0;j<plan.spaces.count && clear;++j) {
            const Space &other=plan.spaces[j];
            if (other.floor==room.floor-1 && contains(other.bounds,p)) {
                if (other.kind==Parking) clear=!contains(inset(other.bounds,.55),p);
                else clear=other.kind==Garden || deck(other.kind);
            } else if (other.floor==room.floor && other.id<room.id && contains(inset(other.bounds,-.65),p))
                clear=false;
        }
        if (!clear) continue;
        block(x-.27,y-.27,-storeyHeight,.54,.54,storeyHeight,plaster);
        block(x-.3,y-.3,-storeyHeight,.6,.6,.74,slate);
    }
}

static void outsideEdges(const Plan &plan,const Space &room,double z,int highest,const Opening *entry) {
    Rect r=room.bounds;
    Color plaster=wallColors[plan.appearance.finish];
    for (int side=0;side<4;++side) {
        modelOrigin(r,side,z);
        double length=side%2 ? r.h : r.w;
        double width=entry && side==entry->side ? entry->width : 0;
        double door=!width ? 0 : side==0 ? entry->center.x-r.x : side==1 ? entry->center.y-r.y :
                    side==2 ? right(r)-entry->center.x : bottom(r)-entry->center.y;
        struct Span {double start,end;};
        Records<Span> covered;
        int count=0;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &other=plan.spaces[j];
            if (other.floor!=room.floor || other.id==room.id) continue;
            Rect b=other.bounds;
            double gap=side==0 ? r.y-bottom(b) : side==1 ? right(r)-b.x : side==2 ? bottom(r)-b.y : r.x-right(b);
            if (fabs(gap)>epsilon) continue;
            double begin=side==0 ? b.x-r.x : side==1 ? b.y-r.y : side==2 ? right(r)-right(b) : bottom(r)-bottom(b);
            double end=fmin(length,begin+(side%2 ? b.h : b.w));
            begin=fmax(0,begin);
            if (end-begin<epsilon) continue;
            if (!deck(room.kind) && !enclosed(other.kind)) {
                if (!width && linked(plan,room.id,other.id)) {
                    Opening exit=opening(room,other);
                    door=side==0 ? exit.center.x-r.x : side==1 ? exit.center.y-r.y :
                         side==2 ? right(r)-exit.center.x : bottom(r)-exit.center.y;
                    width=exit.width;
                }
                continue;
            }
            covered.resize(count+1);
            int k=count++;
            while (k && covered[k-1].start>begin) {covered[k]=covered[k-1];--k;}
            covered[k]={begin,end};
        }
        double x=0;
        for (int i=0;i<=count;++i) {
            double end=i<count ? covered[i].start : length;
            outsideWall(room.kind,x,end,door,width,room.floor==highest && !plan.appearance.pitched,side==plan.plot.mainRoad,plaster,
                        room.kind==Kitchen && side==roomTurn(room));
            if (i<count) x=covered[i].end;
        }
    }
}

void terraceRail(const Plan &plan,const Space &room,double height) {
    outsideEdges(plan,room,height,room.floor,nullptr);
}

void exteriorRoom(const Plan &plan,const Space &room,int highest,const Opening *entry) {
    Rect r=room.bounds;
    Color plaster=wallColors[plan.appearance.finish];
    double z=storeyHeight*room.floor+.2;
    modelOrigin(r,0,z);
    if (room.floor) supports(plan,room);
    if (!deck(room.kind)) {
        Color wall=room.kind==Stairs || room.kind==Passage ? slate : plaster;
        block(0,0,-.2,r.w,r.h,10.2,wall);
        block(-.08,-.08,9.58,r.w+.16,r.h+.16,.42,0xe7e3d6);
    }
    outsideEdges(plan,room,z,highest,entry);
}
