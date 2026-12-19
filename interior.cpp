#include "model.h"
#include "fittings.h"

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

static void faucet(double x,double y,double z,double height,Color finish) {
    cylinder(x,y,z,.1,.067,finish);
    cylinder(x,y,z+.067,.062,height-.067,finish);
    block(x-.055,y-.052,z+height-.052,.11,.62,.105,finish,.054);
    cylinder(x,y+.51,z+height-.16,.065,.19,finish);
    block(x+.065,y-.035,z+height*.47,.18,.07,.078,finish);
}

static void cupboards(double w,double d,const Materials &style,bool island) {
    double height=mm(900);
    shadow(.03,.08,0,w-.06,d-.08);
    block(.074,.04,.01,w-.148,d-.26,mm(110),0x574e45);
    block(.02,.015,mm(105),w-.04,d-.136,mm(739),style.cabinet);
    int n=(int)fmax(1,round(w/mm(550)));
    for (int i=0;i<n;++i) {
        double width=w/n,x=i*width;
        bool drawers=i%3==1 || island;
        int count=drawers ? 3 : 1;
        for (int j=0;j<count;++j) {
            double h=mm(737)/count,z=mm(108)+j*h;
            block(x+.014,d-.134,z,width-.028,.075,h-.016,style.cabinet,.015);
            double rail=fmin(width*.55,.78);
            block(x+(width-rail)*.5,d-.06,z+h-.225,rail,.083,.052,style.hardware,.025);
        }
    }
    block(0,0,height-mm(55),w,d,mm(55),style.surface,.043);
}

static void kitchenUnit(double w,double d,Article article, Configuration layout,const Materials &style) {
    bool island=article==IslandUnit;
    cupboards(w,d,style,island);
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
            } else plant(w*.68,d*.5,top,.46);
        }
        return;
    }
    Worktop appliancesOnTop=appliances(layout,w);
    Rect sink=appliancesOnTop.sink,hob=appliancesOnTop.hob;
    block(sink.x,sink.y,top,sink.w,sink.h,.048,steel,.16);
    block(sink.x+.06,sink.y+.06,top+.05,sink.w-.12,sink.h-.12,.017,0x9fb4b6,.14);
    block(sink.x+.16,sink.y+.14,top+.068,sink.w-.32,sink.h-.28,.009,0x859b9f,.12);
    cylinder(midX(sink),midY(sink),top+.078,.097,.012,steel);
    faucet(midX(sink),.18,top,mm(360),style.hardware);
    block(hob.x,hob.y,top,hob.w,hob.h,.075,0x253335,.073);
    int columns=hob.w<1.72 ? 1:2;
    for (int i=0;i<columns;++i) for (int j=0;j<2;++j) {
        double x=hob.x+hob.w*(i+.5)/columns,y=hob.y+hob.h*(j+.5)/2;
        double radius=i==j ? .28 : .236;
        cylinder(x,y,top+.076,radius,.013,0xa7b5af);
        cylinder(x,y,top+.09,radius-.029,.005,0x273538);
        cylinder(x,y,top+.096,.13,.025,0x455257);
    }
    for (int i=0;i<4;++i)
        cylinder(midX(hob)+.14*(i-1.5),bottom(hob)-.072,top+.077,.032,.023,0xe9eee6);
    if (hob.x-right(sink)>1.65) {
        double x=right(sink)+.28;
        block(x,.53,top,1.05,.86,.064,oak,.11);
        ellipsoid(x+.38,.91,top+.18,.14,.16,.15,0xce5537);
        ellipsoid(x+.71,1.06,top+.19,.14,.16,.14,0xb14128);
    }
    if (!showWallFixtures()) return;
    block(0,0,top,w,.028,1.83,style.tiles);
    for (int j=0;j<5;++j) {
        double z=top+j*.366;
        block(0,.031,z,w,.014,.018,0xfff6ed);
        for (double x=(j%2)*.48;x<w-.02;x+=.96) block(x,.031,z,.017,.014,.366,0xfff6ed);
    }
    double left=layout==ThreeWalls ? 1.09 : 0;
    double end=layout==CornerKitchen || layout==ThreeWalls ? w-1.09 : w;
    int n=(int)ceil((end-left)/2);
    for (int i=0;i<n;++i) {
        double span=(end-left)/n,x=left+i*span;
        if (x<right(hob) && x+span>hob.x) continue;
        if (i==1 && n>4) {
            for (int k=0;k<3;++k) {
                double z=4.95+k*1.06;
                block(x,0,z,span,.93,.077,walnut);
                for (int j=0;j<3;++j) {
                    double center=x+span*(.2+.3*j);
                    cylinder(center,.51,z+.08,.16,.42+j*.065,k==0 ? porcelain : style.accent);
                    cylinder(center,.51,z+.5+j*.065,.165,.044,oak);
                }
            }
            continue;
        }
        block(x+.014,.024,4.82,span-.028,1.06,3.02,style.cabinet,.027);
        block(x+.058,1.087,4.86,span-.116,.037,2.94,style.cabinet);
        block(x+span*.26,1.12,5.06,span*.48,.066,.043,style.hardware);
        block(x+.054,.81,4.79,span-.108,.16,.03,0xffefc1);
    }
    block(midX(hob)-.58,0,5.45,1.16,.88,2.39,steel,.076);
    block(hob.x-.06,.02,5.36,hob.w+.12,1.57,.21,0x414c4d,.063);
    block(hob.x+.04,1.56,5.405,hob.w-.08,.045,.11,0x293234);
    block(midX(hob)-.16,1.61,5.43,.32,.01,.038,0xffda9b);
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
    ellipsoid(x,y,.88,w*.488,.84,.377,porcelain,16);
    block(.01,y-.765,1.18,w-.02,1.54,.102,porcelain,.605);
    ellipsoid(x,y+.015,1.283,w*.374,.65,.04,0xa3b7b9,16);
    ovalRim(x,y+.015,1.304,w*.49,.816,.149,.098,0xfffef8);
}

static void bathroomUnit(double w,double d,Article article, Toilet toilet,const Materials &style) {
    if (article==ToiletBowl) {toiletModel(w,d,toilet,style.hardware);return;}
    if (article==Basin) {
        block(.04,.05,.77,w-.08,d-.09,1.7,style.cabinet,.066);
        block(.04,d-.046,1.56,w-.08,.021,.028,walnut);
        block(0,0,2.47,w,d,.15,style.surface,.075);
        block(.12,.22,2.62,w-.24,d-.32,.21,porcelain,.21);
        block(.19,.31,2.834,w-.38,d-.47,.01,0xb2cbcd,.19);
        cylinder(w*.5,d*.57,2.847,.083,.012,steel);
        faucet(w*.5,.13,2.62,.75,style.hardware);
        if (showWallFixtures()) {
            block(.06,0,3.52,w-.12,.085,2.93,style.hardware,.052);
            block(.116,.087,3.6,w-.232,.024,2.78,0xaac1c5,.035);
            block(.11,.02,6.51,w-.22,.23,.084,0xffefcd);
        }
        return;
    }
    if (article==BathBody) {
        shadow(.05,.08,0,w-.08,d-.1,.29);
        block(0,0,.023,w,d,1.68,porcelain,.41);
        block(.142,.142,1.7,w-.284,d-.284,.044,0xd4e3df,.59);
        block(.21,.21,1.749,w-.42,d-.42,.019,0x9bcbd4,.63);
        cylinder(.69,d*.5,1.769,.086,.016,steel);
        faucet(.49,.11,1.76,.82,style.hardware);
        block(w-1.52,d-.35,1.78,1.04,.46,.063,style.textile,.05);
        block(w-1.52,d-.026,.79,1.04,.053,1.03,style.textile,.026);
        return;
    }
    if (article==ShowerBase) {
        block(0,0,.015,w,d,.114,porcelain,.04);
        block(.084,.082,.131,w-.168,d-.164,.012,0xcfdeda,.054);
        block(.12,.17,.145,.046,d-.18,.084,style.hardware);
        if (showWallFixtures()) {
            for (int i=0;i<2;++i) block(.113,.18+i*(d-.22),.155,.064,.07,6.52,style.hardware);
            block(.109,.173,6.66,.075,d-.164,.085,style.hardware);
            block(.109,d-.183,2.77,.091,.15,1.22,style.hardware);
        }
    }
    double x=w*.5,y=d*.5;
    cylinder(x,y,article==Drain ? .035 : .145,.157,.017,steel);
    if (!showWallFixtures()) return;
    double wall=article==Drain ? -.54 : 0;
    cylinder(x,wall+.15,3.18,.048,3.94,style.hardware);
    block(x-.046,wall+.093,7.01,.092,1.26,.114,style.hardware,.045);
    cylinder(x,wall+1.22,6.94,.411,.12,style.hardware);
    cylinder(x,wall+1.22,6.91,.369,.042,0xc2ccc9);
    block(x-.31,wall+.01,3.12,.62,.22,.38,style.hardware,.086);
    block(x-.13,wall+.205,3.22,.26,.122,.17,0xc8d7d5,.037);
}

static void installedFittings(const Space &room,int turn,double w,double d,double height) {
    Fittings set=fittings(room.kind,room.decor,w,d);
    const Materials &style=materials[room.decor.palette];
    for (int i=0;i<set.count;++i) {
        Fitting item=set.pieces[i];
        Rect r=turnBounds(room.bounds,item.bounds,turn);
        modelOrigin(r,(turn+item.turn)%4,height);
        double width=item.turn%2 ? item.bounds.h : item.bounds.w;
        double depth=item.turn%2 ? item.bounds.w : item.bounds.h;
        if (item.article==Refrigerator) {
            shadow(0,0,0,width,depth);
            block(.02,.01,.052,width-.04,depth-.09,5.97,0xb6c1c1,.083);
            block(.033,depth-.096,.16,width-.066,.097,1.69,0xc9d2d2,.046);
            block(.033,depth-.096,1.9,width-.066,.097,4.02,0xdbe2df,.046);
            block(.15,depth,2.34,.084,.097,2.54,steel,.042);
            block(.15,depth,1.54,width-.3,.096,.071,steel,.033);
        } else if (room.kind==Kitchen) kitchenUnit(width,depth,item.article,set.layout,style);
        else bathroomUnit(width,depth,item.article,room.decor.toilet,style);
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

void furnishModel(const Space &room,double height) {
    int turn=roomTurn(room);
    double w=turn%2 ? room.bounds.h : room.bounds.w;
    double d=turn%2 ? room.bounds.w : room.bounds.h;
    if (hasFittings(room.kind)) {installedFittings(room,turn,w,d,height);return;}
    modelOrigin(room.bounds,turn,height);
    Kind kind=room.kind;
    switch (kind) {
        case Garden: garden(w,d);break;
        case Parking: parking(w,d);break;
        case Bedroom: bedroom(w,d);break;
        case Hall: lounge(w,d);break;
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
