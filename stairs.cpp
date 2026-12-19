#include "model.h"

static constexpr Color oak=0xc08856;
static constexpr Color nosing=0xe7c393;
static constexpr Color steel=0x38464a;
static constexpr Color lining=0xeee3ce;

int linkedFlight(const Plan &plan,const Space &stairs,int direction) {
    if (stairs.floor+direction<0 || stairs.floor+direction>=plan.floors) return -1;
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        if (link.a!=stairs.id && link.b!=stairs.id) continue;
        int index=findSpace(plan,link.a==stairs.id ? link.b : link.a);
        if (index<0) continue;
        const Space &other=plan.spaces[index];
        if (other.floor==stairs.floor+direction && matchingStairs(stairs,other)) return index;
    }
    return -1;
}

void stairNotes(char *out,int size,const StairRun &s,bool metric) {
    int steps=s.risers*(s.folded ? 2 : 1);
    if (metric) snprintf(out,size,"%d rises of %.0f mm  /  %.0f mm tread",steps,s.rise*304.8,s.tread*304.8);
    else snprintf(out,size,"%d rises of %.2f″  /  %.2f″ tread",steps,s.rise*12,s.tread*12);
}

static void balustrade(double x,double from,double to,double z,const StairRun &s) {
    double h=(s.risers-1)*s.rise;
    for (int i=0;i<s.risers;++i) {
        double f=(double)i/(s.risers-1),y=from+(to-from)*f;
        double w=!i || i==s.risers-1 ? .096 : .046;
        cylinder(x,y,z+h*f-.11,w*.5,3.09,steel);
        if (!i || i==s.risers-1) cylinder(x,y,z+h*f,.091,.065,steel);
    }
    rod(x,from,z+2.92,x,to,z+h+2.92,.069,steel);
    rod(x,from,z+3,x,to,z+h+3,.086,oak);
    for (int i=1;i<=2;++i) rod(x,from,z+i*.93,x,to,z+h+i*.93,.024,steel);
}

void drawStairFlight(StairRun s,bool ascending,bool landing) {
    double z=ascending ? 0 : -storeyHeight;
    double w=s.width,d=s.depth;
    double left=insideWall,right=s.folded ? s.flight-.055 : w-insideWall;
    double start=s.nearY,end=s.farY;
    double half=s.risers*s.rise;
    if (landing) {
        double y=s.folded ? start : 0,len=s.folded ? d-start : end;
        block(0,y,z+storeyHeight-.54,w,len,.54,lining);
        block(.01,y,z+storeyHeight,w-.02,len,.026,0xead7bc);
        if (s.folded) {
            block(.15,start-.04,z+storeyHeight,.075,.09,3,steel);
            block(.13,start-.11,z+storeyHeight+2.97,s.flight-.105,.15,.12,oak);
            int count=(int)ceil(s.flight/.47);
            for (int i=1;i<=count;++i)
                block(.15+(s.flight-.18)*i/count,start-.067,z+storeyHeight,.04,.05,3,steel);
        }
    }
    if (s.folded) {
        block(.14,.14,z+half-.38,w-.28,end-.12,.36,lining);
        block(.14,.14,z+half-.048,w-.28,end-.065,.07,nosing);
        block(.14,end-.085,z+half+.022,w-.28,.042,.008,oak);
    }
    for (int k=0;k<(s.folded ? 2 : 1);++k) {
        double x=k ? s.flight+.055 : left;
        double width=right-left;
        double base=z+(k ? half : 0);
        for (int i=0;i<s.risers;++i) {
            double height=base+(i+1)*s.rise;
            double y=k ? end+i*s.tread : start-i*s.tread;
            block(x,y-.042,height-s.rise-.03,width,.084,s.rise,oak);
            if (i==s.risers-1) continue;
            double a=k ? y : y-s.tread;
            block(x,a,height-.34,width,s.tread+.02,.3,lining);
            block(x,a-.037,height-.06,width,s.tread+.082,.082,nosing,.013);
            block(x+.03,k ? a+.05 : a+s.tread-.068,height+.022,width-.06,.027,.008,oak);
        }
        balustrade(x+width-.09,k ? end : start,k ? start : end,base+s.rise,s);
        if (!k || !s.folded) balustrade(x+.094,start,end,base+s.rise,s);
    }
    if (s.folded) balustrade(s.flight+.15,end,start,z+half+s.rise,s);
}
