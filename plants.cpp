#include "model.h"

static double randomFraction(unsigned &state) {
    state=1664525u*state+1013904223u;
    return (state>>8)*(1./16777216.);
}

static void plantMark(unsigned char *pixels,double x,double y,double angle,double length,double radius,int tone) {
    double u=cos(angle),v=sin(angle);
    double cx=x+u*length*.5,cy=y+v*length*.5;
    double w=fabs(u*length)*.5+fabs(v)*radius,h=fabs(v*length)*.5+fabs(u)*radius;
    int left=(int)fmax(0,cx-w),right=(int)fmin(foliageWidth,cx+w+1);
    int bottom=(int)fmax(0,cy-h),top=(int)fmin(foliageWidth,cy+h+1);
    for (int j=bottom;j<top;++j) {
        for (int i=left;i<right;++i) {
            double dx=i+.5-x,dy=j+.5-y;
            double along=(dx*u+dy*v)/length;
            if (along<0 || along>1) continue;
            double across=dy*u-dx*v;
            if (fabs(across)>radius*4*along*(1-along)) continue;
            pixels[j*foliageWidth+i]=(unsigned char)limit(tone+along*22+(across>0 ? 9 : -9),1,255);
        }
    }
}

const unsigned char *foliagePattern(int variant) {
    static unsigned char patterns[4][foliageWidth*foliageWidth];
    static bool drawn[4];
    int index=variant&3;
    unsigned char *pixels=patterns[index];
    if (drawn[index]) return pixels;
    unsigned state=4321+index*120071;
    auto sample=[&]() {return randomFraction(state);};
    for (int i=0;i<38;++i) {
        double angle=i*2.39996+sample()*.43;
        double length=i<9 ? 9+sample()*21 : 21+46*sqrt(sample());
        double x=foliageWidth*.5,y=x;
        if (i%3==0) plantMark(pixels,x,y,angle,length+6,.74,93);
        double a=x+cos(angle)*length,b=y+sin(angle)*length;
        for (int j=0;j<4;++j) {
            double direction=angle+(sample()-.5)*3.9;
            double spread=sample()*18;
            double u=a+cos(direction)*spread,v=b+sin(direction)*spread;
            plantMark(pixels,a,b,direction,spread+2,.78,92);
            int tone=(int)(74+sample()*84+v*.2);
            for (int k=0;k<9;++k) {
                double leaf=direction+(sample()-.5)*5.4;
                plantMark(pixels,u,v,leaf,6+sample()*10,1.85+sample()*2.1,tone+(int)(sample()*53)-23);
            }
        }
    }
    drawn[index]=true;
    return pixels;
}

void modelTree(double x,double y,double r,int variant,bool distant) {
    constexpr Color colors[][3]={{0x47704b,0x72964e,0xaac461},{0x5c7340,0x8f9e4e,0xbdc865},{0x3f6953,0x658d59,0x9cb864}};
    const Color *tones=colors[variant%3];
    if (!distant) treeShadow(x,y,r);
    double phase=sin(x*13.1+y*31.9+variant)*3;
    double cx=x+cos(phase)*.068*r,cy=y+sin(phase)*.068*r;
    double fork=r*(.72+.09*cos(phase));
    profile(x,y,distant ? -.25 : 0,r*.092,r*.096,cx,cy,fork,r*.059,r*.059,0x6e533d);
    int count=distant ? 7 : 10;
    for (int i=0;i<count;++i) {
        double t=i/(count-1.);
        double angle=i*2.39996+phase,dx=cos(angle),dy=sin(angle);
        double reach=r*(.64-.57*t*t);
        double a=cx+dx*reach,b=cy+dy*reach;
        double z=r*(1.11+1.08*t+.115*cos(i+phase));
        double start=fork*(.7+.3*t);
        profile(cx,cy,start,r*.043,r*.043,a,b,z,r*.015,r*.015,0x69503d);
        double radius=r*(.64+.085*sin(phase+i));
        int layers=distant ? 2 : 3;
        for (int j=0;j<layers;++j) {
            double turn=angle+j*1.79;
            double u=cos(turn),v=sin(turn);
            double bank=j==0 ? -.4 : j==1 ? .37 : .87;
            double lift=sqrt(1-bank*bank);
            Vertex at={a+u*radius*.18,b+v*radius*.18,z+radius*(j*.14-.08)};
            Color green=tones[t>.66 || (t>.2 && j>=2) ? 2 : t>.25 || j ? 1 : 0];
            foliage(at,{v*radius,-u*radius,0},{u*bank*radius,v*bank*radius,lift*radius},green,variant+i*3+j);
        }
    }
}

static void blade(double x,double y,double z,double size,double angle,double rise,double reach,double width,Color tone) {
    double u=cos(angle)*size,v=sin(angle)*size;
    Vertex left={x,y,z},center=left,right=left;
    for (int i=1;i<=4;++i) {
        double t=i*.25;
        double r=t*reach,h=t*rise+4*t*(1-t)*.32;
        double w=width*4*t*(1-t);
        Vertex a={x+r*u-w*v,y+r*v+w*u,z+size*h};
        Vertex b={x+r*u,y+r*v,z+size*(h-.29*w)};
        Vertex c={x+r*u+w*v,y+r*v-w*u,z+size*h};
        panel(left,center,b,a,tone);
        panel(center,right,c,b,tone+0x081208);
        left=a;center=b;right=c;
    }
}

void modelPlant(double x,double y,double z,double size) {
    double base=z+.91*size;
    surfaceFinish(PlasterSurface);
    profile(x,y,z,.369*size,.369*size,x,y,base,.494*size,.494*size,0xd7a57e);
    ovalRim(x,y,base-.095*size,.51*size,.51*size,.062*size,.125*size,0xf1c9a9);
    surfaceFinish(PlainSurface);
    cylinder(x,y,base-.05*size,.46*size,.044*size,0x574031);
    for (int i=0;i<15;++i) {
        double angle=i*2.39996,level=i/14.;
        double reach=.84-.45*level;
        double rise=.04+1.4*level+.16*cos(angle*2);
        double u=size*cos(angle)*.125,v=size*sin(angle)*.125;
        rod(x+u*.2,y+v*.2,base-.03*size,x+u,y+v,base+.26*size,.017*size,0x4b7344);
        Color green=i%3==0 ? 0x3e7853 : i%3==1 ? 0x729847 : 0x2a6448;
        blade(x+u,y+v,base+.26*size,size,angle,rise,reach,.156+.053*cos(i*1.3),green);
    }
}

void plantingBed(double x,double y,double z,double width,double depth,bool flowers) {
    int count=(int)limit(ceil(width/.38),3,34);
    for (int i=0;i<count;++i) {
        double a=x+width*(i+.5)/count,b=y+depth*(.5+.19*cos(i*2.4));
        double size=.44+.07*cos(i);
        for (int j=0;j<8;++j) {
            double angle=j*2.39996+i;
            Color tone=j%3 ? 0x3b7842 : 0x749744;
            blade(a,b,z,size,angle,.08+.87*(j%4)*.34,.86,.189,tone);
        }
        if (!flowers) continue;
        for (int j=0;j<2;++j) {
            double u=a+.16*cos(j*3.17+i),v=b+.14*sin(i*2.39+j);
            double h=z+size*(1.14+.47*cos(i*3.12+j*1.78));
            rod(a,b,z,u,v,h,.012,0x527641);
            Color petal=i%3 ? 0xe46750 : 0xf6e7d0;
            for (int k=0;k<5;++k) {
                double angle=k*pi*.4+i;
                blade(u,v,h,.094,angle,.27,.99,.43,petal);
            }
            cylinder(u,v,h,.033,.044,0xf6be5c);
        }
    }
}
