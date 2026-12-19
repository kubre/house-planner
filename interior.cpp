#include "model.h"

static constexpr Color oak=0xd29f6b;
static constexpr Color walnut=0x905f42;
static constexpr Color linen=0xfffbef;
static constexpr Color steel=0x566b6b;
static constexpr Color porcelain=0xfdfefa;

static void plant(double x, double y, double z, double size) {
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

static void garden(double w, double d) {
    double r=fmin(3.25,fmin(w,d)*.219);
    for (double i=0;i<d;i+=3.8) block(0,i,.008,w,fmin(1.9,d-i),.008,0xa5c786);
    if (w>5 && d>5) {
        int n=(int)fmin(20,ceil(d/1.49));
        double step=d/n;
        for (int i=0;i<n;++i) {
            double y=d-(i+.92)*step;
            block(w*.64-.95+sin(i*.78)*.28,y,.03,1.9,step*.74,.085,0xf1e6cc,.11);
        }
        block(.03,.05,.01,.67,d-.12,.67,0x649050,.1);
        block(.05,.03,.01,w-.12,.65,.69,0x719a54,.12);
        for (double i=.8;i<d;i+=1.13)
            ellipsoid(.53,i,.81,.48,.79,.54,0x76a35c,8);
        for (double i=.85;i<w;i+=1.02)
            ellipsoid(i,.49,.81,.78,.49,.51,0x88af5d,8);
    }
    if (r<.65) return;
    modelTree(1.26*r,1.3*r,r,0);
    modelTree(w-1.05*r,1.06*r,r*.77,1);
    modelTree(1.13*r,d-1.2*r,r*.79,2);
    if (d>11 && w>8) {
        double y=d*.49-2.5;
        shadow(w-1.95,y,0,1.65,5);
        for (int i=0;i<2;++i) block(w-1.89,y+.32+i*4,.07,1.29,.24,1.28,steel);
        for (int i=0;i<3;++i) block(w-2+i*.47,y,1.33,.41,5,.15,oak,.04);
        for (int i=0;i<2;++i) block(w-.58,y,1.6+i*.49,.15,5,.4,oak,.05);
        for (int i=0;i<13;++i) {
            double x=1.18+.37*sin(i),v=2.5+i*(d-5)/13.;
            ellipsoid(x,v,.56,.2,.21,.2,i%3 ? 0xf8d794 : 0xe18174,6);
        }
    }
}

static void automobile(double x, double y) {
    shadow(x-2.84,y-6.21,.018,5.68,12.42,.4);
    for (int i=-1;i<=1;i+=2) {
        for (int j=-1;j<=1;j+=2) {
            ellipsoid(x+i*2.63,y+j*4.12,1.03,.54,1.02,1.04,0x293337,12);
            ellipsoid(x+i*3.07,y+j*4.12,1.03,.107,.58,.58,0xb3bfc1,10);
            ellipsoid(x+i*3.16,y+j*4.12,1.03,.05,.25,.25,0x455559,8);
        }
    }
    block(x-2.83,y-6.48,.72,5.66,12.96,.68,0x435258,.89);
    block(x-2.94,y-6.54,1.32,5.88,13.08,1.11,0xf3f3ed,1.03);
    block(x-2.8,y-6.48,2.39,5.6,12.86,.35,0xfcfbf6,1.25);
    block(x-2.64,y-3.65,2.73,5.28,8.72,.71,0x364c55,1.03);
    block(x-2.48,y-2.92,3.41,4.96,7.42,.47,0x536d79,1);
    block(x-2.34,y-2.05,3.86,4.68,5.81,.34,0x637f89,1.01);
    block(x-2.22,y-1.62,4.18,4.44,4.87,.17,0xfafbf7,.91);
    for (int i=-1;i<=1;i+=2) {
        block(x+i*2.97-.34,y-2.35,2.7,.68,.74,.24,linen,.29);
        block(x+i*1.83-.67,y-6.52,1.93,1.34,.31,.46,0xd7edf2,.14);
        block(x+i*1.8-.62,y+6.28,1.91,1.24,.28,.44,0xc85345,.11);
        block(x+i*2.6-.08,y+.36,2.75,.16,.24,.77,0xebeee8);
    }
    block(x-1.04,y+6.5,1.13,2.08,.09,.58,0xf9edce);
}

static void parking(double w, double h) {
    if (w<8-epsilon || h<15-epsilon) return;
    int count=w>=18 ? 2 : 1;
    double y=limit(h*.46,7.25,h-7.25);
    for (int i=0;i<count;++i) {
        double x=w*(i+.5)/count;
        block(x-3.91,y-7.22,.019,.106,14.44,.014,porcelain);
        block(x+3.8,y-7.22,.019,.106,14.44,.014,porcelain);
        automobile(x,y);
    }
}

static void couch(double x, double y, double width) {
    shadow(x,y,0,width,3.1);
    block(x,y,.18,width,3,.88,0xc8b39e,.26);
    block(x,y,.55,width,.69,2.26,0xe3d2b9,.26);
    int count=width>6 ? 3 : 2;
    for (int i=0;i<count;++i) {
        double length=(width-1.04)/count,position=x+.52+i*length;
        block(position,y+.67,1.04,length-.06,2.34,.56,0xfff8e9,.19);
        block(position,y+.36,1.46,length-.05,.66,1.28,0xfff9ed,.26);
    }
    for (int i=0;i<2;++i) {
        block(x+i*(width-.54),y+.23,.86,.54,2.8,1.21,0xeee0cf,.22);
        ellipsoid(x+1.11+i*(width-2.22),y+1.39,2.05,.66,.32,.64,i ? 0x789b88 : 0xd48460);
    }
}

static void lounge(double w, double d) {
    if (w<8 || d<10) return;
    double length=fmin(w*.57,9),x=w*.43-length*.5,y=fmin(d*.16,2.65);
    double width=fmin(w-2,length+2.4);
    block(fmax(.35,x-.84),y+.9,.018,width,6.84,.027,0xd5ac89,.1);
    block(fmax(.46,x-.73),y+1.06,.045,width-.24,6.54,.013,0xf2dec3,.1);
    block(fmax(.58,x-.6),y+1.22,.058,width-.5,6.19,.012,0xe0c3a0,.1);
    couch(x,y,length);
    double cx=w*.43,cy=y+5.39;
    shadow(cx-1.88,cy-1,.07,3.76,2.07);
    block(cx-1.6,cy-.76,.09,3.2,1.52,1.04,walnut,.4);
    block(cx-1.94,cy-1.08,1.1,3.88,2.16,.22,0xe2b47f,.59);
    block(cx-1.27,cy-.47,1.32,1.18,.86,.08,0xfff8e3);
    block(cx-1.13,cy-.36,1.41,.91,.61,.07,0x638879);
    plant(cx+1,cy,1.33,.41);
    double span=fmin(7.45,d-4.4);
    shadow(w-1.75,y,0,1.52,span);
    block(w-1.74,y,.21,1.48,span,1.34,oak,.06);
    block(w-1.81,y-.02,1.55,1.62,span+.04,.16,0xc68e5f,.03);
    block(w-.97,y+.55,1.8,.17,span-1.1,2.85,0x354848,.066);
    block(w-1,y+.69,1.94,.03,span-1.38,2.58,0x52676c);
    if (w>10.1) plant(1.13,1.19,.08,.9);
    if (d>14.4) plant(w-1.56,d-1.42,.06,1.12);
}

static void bedroom(double w, double d) {
    if (w<7 || d<8) return;
    double wide=fmin(w*.55,6.7),x=(w-wide)/2;
    shadow(x,.46,0,wide,7.38);
    block(x-.06,.41,.18,wide+.12,7.19,.89,walnut,.1);
    block(x-.18,.21,.21,wide+.36,.35,3.15,0xbf8c69,.15);
    block(x,.56,1,wide,7.16,.89,linen,.18);
    for (int i=0;i<2;++i) {
        double left=x+.17+i*wide*.5;
        block(left,.76,1.92,wide*.5-.34,1.49,.41,porcelain,.36);
        if (x>1.95) {
            double a=i ? x+wide+.28 : x-1.87;
            shadow(a,.59,0,1.61,1.58);
            block(a,.59,.13,1.57,1.58,1.72,oak,.09);
            cylinder(a+.77,1.35,1.85,.27,.56,0x9a7960);
            cylinder(a+.77,1.35,2.41,.49,.71,0xffefd0);
        }
    }
    block(x-.065,2.54,1.86,wide+.13,5.24,.27,0xd0a497,.16);
    block(x-.09,2.59,2.11,wide+.18,.83,.17,0xf8e8d6,.08);
    block(x-.07,6.24,2.13,wide+.14,1.12,.06,0xa36b59,.035);
    if (d>12 && w>10.5) {
        for (int i=0;i<3;++i) {
            double y=d-2.12*(i+1)-.34;
            block(w-2.28,y,.04,2.06,2.09,4.25,0xd8b189);
            block(w-2.32,y+1.75,1.7,.06,.11,1.13,walnut);
        }
        plant(1.47,d-1.44,.08,1.03);
    }
}

static void kitchen(double w, double d) {
    if (w<5 || d<5) return;
    int n=(int)ceil((w-.6)/2);
    double width=(w-.6)/n;
    shadow(.3,.29,0,w-.6,2.19);
    for (int i=0;i<n;++i) {
        double x=.3+i*width;
        block(x,.25,.18,width-.046,2.12,2.59,0x98ae9d,.03);
        block(x+width*.28,2.36,2.29,width*.44,.08,.09,0x536760);
    }
    block(.26,.23,2.76,w-.52,2.31,.19,0xfffaf0,.06);
    double sink=fmin(3.23,w*.37);
    block(.62,.58,2.95,sink,1.49,.04,steel,.19);
    block(.76,.7,3.,sink-.28,1.24,.026,0xb5cbcc,.15);
    cylinder(.65+sink*.5,.46,2.96,.083,.92,steel);
    block(.56+sink*.5,.39,3.8,.18,.77,.13,steel,.08);
    double stove=fmin(3,w*.38);
    block(w-stove-.63,.51,2.96,stove,1.7,.13,0x3d5050,.09);
    for (int i=0;i<4;++i) {
        double x=w-.63-stove*(.25+.5*(i%2)),y=.97+i/2*.82;
        cylinder(x,y,3.09,.324,.044,0x93a5a0);
        cylinder(x,y,3.14,.256,.046,0x283c3e);
    }
    if (w>8 && d>=9.3) {
        block(w-2.4,2.45,.13,2.1,d-6.81,2.61,0x8da596);
        block(w-2.54,2.49,2.74,2.31,d-6.73,.2,0xfffaf1);
        plant(w-1.39,d-5.14,2.94,.56);
    }
}

static void bathroom(double w, double d) {
    if (w<3.5 || d<5) return;
    double width=fmin(6.4,w-.64),length=fmin(2.75,d-3.1);
    block(.3,.31,.05,width,length,1.67,porcelain,.5);
    block(.5,.49,1.72,width-.4,length-.39,.031,0xd1e9ea,.48);
    block(.62,.62,1.76,width-.64,length-.66,.02,0xadd4db,.43);
    cylinder(.48,length*.5,.24,.096,1.85,steel);
    double y=d>7.5 ? d-4.45 : d-2.59;
    block(w-2.07,y+1.69,.12,1.77,.58,2.6,porcelain,.12);
    ellipsoid(w-1.2,y+1,.86,.83,1.11,.81,porcelain);
    ellipsoid(w-1.2,y+1,1.59,.83,1.12,.18,0xf9fbf7);
    if (d>8 && w>5) {
        block(.37,d-1.79,.35,1.96,1.46,2.12,oak);
        block(.3,d-1.88,2.42,2.09,1.65,.27,porcelain,.14);
    }
}

static void table(double w, double d) {
    if (w<5 || d<5) return;
    double length=fmin(w-1.2,6.9),cx=w/2,cy=d*.46;
    shadow(cx-length*.5,cy-1.49,0,length,3);
    for (int i=0;i<4;++i) block(cx+(i%2 ? length*.5-.41 : -length*.5+.25),cy+(i/2 ? 1.12 : -1.3),0,.19,.19,2.46,walnut);
    block(cx-length*.5,cy-1.52,2.42,length,3.04,.21,oak,.33);
    int chairs=length>5.6 ? 3 : 2;
    for (int i=0;i<chairs;++i) {
        double x=cx-length*.5+length*(i+.5)/chairs;
        for (int j=-1;j<=1;j+=2) {
            double y=cy+j*fmin(2.18,d*.27);
            block(x-.58,y-.55,0,1.16,1.1,1.45,0xa5724d,.07);
            block(x-.74,y-.72,1.38,1.48,1.44,.31,linen,.19);
            block(x-.76,y+j*.69-.09,1.41,1.52,.19,1.52,0xe1cdb1,.08);
            cylinder(x,cy+j*.97,2.64,.39,.037,porcelain);
        }
    }
    plant(cx,cy,2.65,.58);
}

static void stairs(double w, double d) {
    bool folded=w>=5.6 && d>=7.5;
    double landing=folded ? fmin(3,d*.27) : 0;
    int steps=(int)limit(round((d-landing)/.94),3,17);
    double tread=(d-landing)/steps,width=folded ? w/2 : w;
    for (int i=0;i<steps;++i) {
        double y=landing+tread*i;
        double h=(steps-i)*.44;
        block(.16,y,0,width-.22,tread,h,0xd3ad86);
        block(.15,y,h,width-.2,tread-.065,.077,0xf3ddbc);
        if (folded) {
            double second=steps*.44+(i+1)*.22;
            block(width+.06,y,0,width-.21,tread,second,0xcaa581);
            block(width+.045,y,second,width-.19,tread-.065,.08,0xf1d3a8);
            block(width+.045,y+tread-.15,second+.082,width-.19,.08,.015,0xb68153);
        }
    }
    if (folded) {
        block(.15,.15,0,w-.3,landing-.15,steps*.44,0xeac9a1);
        block(width-.062,landing,0,.124,d-landing,steps*.66+.36,steel);
    }
}

void furnishModel(Kind kind, double w, double d) {
    switch (kind) {
        case Garden: garden(w,d);break;
        case Parking: parking(w,d);break;
        case Bedroom: bedroom(w,d);break;
        case Hall: lounge(w,d);break;
        case Kitchen: kitchen(w,d);break;
        case Bath: bathroom(w,d);break;
        case Dining: table(w,d);break;
        case Stairs: stairs(w,d);break;
        case Office:
            if (w<5 || d<5) break;
            block(w*.5-2.28,.5,0,4.56,1.89,2.49,oak,.08);
            block(w*.5-1.21,1.1,2.55,2.42,.16,1.55,steel,.07);
            cylinder(w*.5,3.58,0,.67,1.57,steel);
            block(w*.5-.88,2.95,1.55,1.76,1.71,.31,0x4b6161,.24);
            block(w*.5-.86,4.47,1.58,1.72,.29,1.88,0x4b6161,.12);
            plant(.85,d-1.03,.04,.65);break;
        case Balcony:
            block(0,d-.16,.7,w,.14,1.65,0xa1c4c1);
            block(0,d-.19,2.35,w,.19,.11,steel);
            if (w>4) {plant(1,d*.56,.03,.71);plant(w-1,d*.56,.03,.82);}
            break;
        case Utility:
            if (d<3) break;
            for (int i=0;i<2 && w>=2.59*(i+1);++i) {
                block(.17+i*2.54,.18,.03,2.43,2.39,2.91,porcelain,.09);
                ellipsoid(1.38+i*2.54,2.57,1.46,.83,.13,.83,steel,12);
            }
            break;
        default: break;
    }
}
