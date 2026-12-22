#include "drawing.h"
#include "fittings.h"

constexpr Color wood = 0xc99362;
constexpr Color walnut = 0x9c714d;
constexpr Color linen = 0xfff9ed;
constexpr Color slate = 0x45575b;

static void slab(Rect r, Color top, Color outline, double radius = .18, double weight = .065) {
    fill({r.x+.07,r.y+.14,r.w,r.h},ink,radius,.12);
    fill(r,top,radius);
    border(r,outline,weight,radius);
}

static void plant(double x, double y, double radius) {
    cairo_save(pen);
    cairo_translate(pen,x,y);
    cairo_scale(pen,radius,radius);
    circle(.08,.12,.91,ink,.12);
    circle(0,0,.6,linen);
    ring(0,0,.6,walnut,.06);
    for (int i=0;i<10;++i) {
        cairo_rotate(pen,2.39);
        double length = .95-.045*i;
        cairo_move_to(pen,0,0);
        cairo_curve_to(pen,-.32,-.18,-.28,-length*.9,0,-length);
        cairo_curve_to(pen,.29,-length*.85,.27,-.15,0,0);
        color(i%3==0 ? 0x4f8358 : i%3==1 ? 0x7ca663 : 0x305f44);
        cairo_fill(pen);
        line(0,-.04,0,-length*.78,0xc0d78c,.025);
    }
    cairo_restore(pen);
}

void drawSiteTree(double x, double y, double radius, int variant) {
    cairo_save(pen);
    cairo_translate(pen,x,y);
    cairo_scale(pen,radius,radius);
    cairo_rotate(pen,variant*.67);
    Color dark[] = {0x4e875d,0x65965a,0x41785b};
    Color green[] = {0x73a763,0x8db767,0x65a278};
    Color light[] = {0x98c175,0xb2ce78,0x8bbb78};
    int index = variant%3;
    circle(.09,.13,.96,0x2b5239,.18);
    circle(0,0,.84,dark[index]);
    for (int i = 0; i < 14; ++i) {
        double angle = i*2*pi/14;
        double distance = .61+.05*cos(i*2.2);
        double size = .34+.06*sin(i*1.7);
        double a = cos(angle)*distance, b = sin(angle)*distance;
        circle(a,b,size,dark[index]);
        circle(a-.025,b-.035,size*.92,green[index]);
    }
    for (int i = 0; i < 9; ++i) {
        double a = cos(i*2.4), b = sin(i*2.4);
        line(0,0,a*.8,b*.8,dark[index],.028,.7);
        line(a*.48,b*.48,a*.6+b*.19,b*.6-a*.19,dark[index],.021,.75);
        circle(a*.42-.05,b*.42-.08,.29,light[index],.85);
    }
    circle(-.03,-.05,.32,green[index]);
    for (int i = 1; i <= 45; ++i) {
        double d = sqrt(i/50.)*.93, a = cos(2.4*i)*d, b = sin(2.4*i)*d;
        circle(a,b,.032+.015*sin(i),i%3 ? 0xedf1ae : 0x315a46,.55);
    }
    cairo_restore(pen);
}

static void grass(double w,double d) {
    for (double i=-d;i<w;i+=3.2) line(i,0,i+d,d,0xf1f5d5,1.38,.22);
}

static void car(double x, double y, double scale) {
    cairo_save(pen);
    cairo_translate(pen,x,y);
    cairo_scale(pen,scale,scale);
    fill({-2.85,-6.15,6.14,13.18},ink,1.8,.16);
    for (int i = -1; i <= 1; i += 2) {
        for (int j = -1; j <= 1; j += 2) fill({i*2.83-.23,j*4.1-1,.46,2},ink,.23);
    }
    slab({-2.91,-6.58,5.82,13.16},0xfffefa,0x6d8388,1.47,.1);
    fill({-2.64,-4,5.28,9.3},0x344853,1.2);
    fill({-2.39,-3.83,4.78,8.71},0x5e7984,1.15);
    Point glare[]={{-2.1,-2.55},{-1.09,-3.57},{.07,-3.57},{-2.1,-1.4}};
    poly(glare,4,paper,0,.21);
    for (int i=-1;i<=1;i+=2) {
        line(i*2.57,-3.25,i*1.94,-1.4,0xf2f3ef,.16);
        line(i*2.55,4.65,i*1.91,3.1,0xf2f3ef,.17);
        line(i*2.58,.9,i*1.84,.9,ink,.2);
        fill({i*2.98-.42,-2.99,.84,.52},paper,.22);
        border({i*2.98-.42,-2.99,.84,.52},0x627579,.06,.22);
        line(i*1.16,-6.06,i*2.21,-5.79,0x82a1ac,.26);
        line(i*1.05,6.06,i*2.24,5.85,0xc67358,.27);
        line(i*1.49,-5.65,i*1.83,-4.23,0xd6dfe1,.1);
    }
    fill({-2.07,-1.58,4.14,4.98},0xfafbf9,.57);
    border({-2.07,-1.58,4.14,4.98},0xc3cfd1,.08,.57);
    fill({-1,-6.32,2,.23},slate,.12);
    cairo_restore(pen);
}

static void sofa(Rect r,const Materials &m) {
    double w=r.w,d=r.h;
    slab(r,m.textile,slate,.34);
    int seats=w>6 ? 3 : w>4 ? 2 : 1;
    double part=(w-.88)/seats;
    for (int i=0;i<seats;++i) {
        slab({.44+i*part,.49,part,d-.67},m.textile,slate,.23,.04);
        fill({.44+i*part,.4,part-.02,.52},linen,.19,.56);
    }
    for (int i=0;i<2;++i) {
        if (d<4) slab({.065+i*(w-.43),.35,.365,d-.51},m.textile,slate,.16,.046);
        if (i && seats==1) continue;
        cairo_save(pen);
        cairo_translate(pen,1.06+i*(w-2.12),1.34);
        cairo_rotate(pen,i==0 ? .22 : -.22);
        slab({-.49,-.49,.98,.98},i ? m.cabinet : m.accent,slate,.16,.037);
        cairo_restore(pen);
    }
}

static void bed(Rect r,const Materials &m) {
    double w=r.w,h=r.h;
    slab(r,m.cabinet,walnut,.1);
    slab({.065,.33,w-.13,h-.44},linen,walnut,.17);
    int pillows=w<4 ? 1 : 2;
    for (int i=0;i<pillows;++i) {
        double step=(w-.42)/pillows;
        slab({.22+i*step,.58,step-.08,1.34},paper,0xbcac9c,.24,.042);
        line(.29+i*step,.79,.29+i*step,1.72,m.textile,.077);
    }
    slab({.02,2.07,w-.04,h-2.09},m.textile,0x987968,.12);
    fill({.028,2.08,w-.056,.78},0xfffaf2,.11,.66);
    fill({.014,h-1.43,w-.028,.9},m.accent,.091);
    for (int j=0;j<2;++j) line(.07,h-1.31+.65*j,w-.07,h-1.31+.65*j,linen,.033,.8);
}

static void tableSetting(Rect r,Article article,const Materials &m) {
    double w=r.w,d=r.h,cx=w*.5,cy=d*.5;
    bool round=article==PedestalTable;
    int chairs=article==DiningPair ? 1 : article==DiningSix ? 3 : 2;
    for (int i=0;i<chairs*2;++i) {
        cairo_save(pen);
        if (round) {
            cairo_translate(pen,cx,cy);cairo_rotate(pen,i*pi*.5);cairo_translate(pen,0,-cy+.68);
        } else {
            cairo_translate(pen,w*(i/2+.5)/chairs,i%2 ? d-.68 : .68);
            if (i%2) cairo_rotate(pen,pi);
        }
        slab({-.72,-.65,1.44,1.34},m.textile,walnut,.24);
        line(-.52,-.52,.52,-.52,m.accent,.13);
        cairo_restore(pen);
    }
    if (round) {circle(cx,cy,1.87,m.cabinet);ring(cx,cy,1.87,walnut,.062);}
    else slab({.075,1.26,w-.15,d-2.52},m.cabinet,walnut,.29);
    for (int i=0;i<chairs*2;++i) {
        double x=round ? cx+1.21*sin(i*pi*.5) : w*(i/2+.5)/chairs;
        double y=round ? cy-1.21*cos(i*pi*.5) : i%2 ? d-1.88 : 1.88;
        circle(x,y,.39,linen);ring(x,y,.297,m.tiles,.039);
    }
    plant(cx,cy,.46);
}

static void fitnessPlan(Rect r,Article article,const Materials &m) {
    double w=r.w,d=r.h,x=w*.5;
    if (article==ExerciseMat) {
        slab(r,m.accent,slate,.11,.034);
        for (double y=.25;y<d-.2;y+=.12) line(.12,y,w-.12,y,linen,.012,.44);
        ring(x,.57,.23,linen,.032);
    } else if (article==Treadmill) {
        slab(r,slate,ink,.17);
        fill({.19,.68,w-.38,d-.91},0x242e35,.1);
        for (int i=0;i<2;++i) line(.12+i*(w-.24),.57,.12+i*(w-.24),2.66,0x91a3aa,.145);
        slab({.14,.28,w-.28,.84},ink,slate,.16);
        fill({x-.69,.38,1.38,.43},0x6d999b,.08);
        circle(x,.96,.085,0xe98c54);
    } else if (article==ExerciseBike) {
        for (int i=0;i<2;++i) line(.12,.28+i*(d-.56),w-.12,.28+i*(d-.56),slate,.23);
        line(x,.19,x,d-.19,ink,.38);line(.29,.66,w-.29,.66,slate,.18);
        line(.31,d*.54,w-.31,d*.54,m.accent,.17);
        slab({x-.54,d*.56,1.08,1.05},ink,slate,.42);
    } else if (article==DumbbellRack) {
        slab(r,slate,ink,.1);
        for (int i=0;i<4;++i) {
            double p=w*(i+.5)/4;
            line(p,.26,p,d-.26,0x91a3aa,.12);
            for (int j=0;j<2;++j) fill({p-.36,.16+j*(d-.71),.72,.39},0x263338,.07);
        }
    } else {
        slab({x-.79,.32,1.58,d-1.69},slate,ink,.24);
        slab({x-.79,d-1.29,1.58,1.25},slate,ink,.21);
        line(.19,1.26,w-.19,1.26,0x9fadb3,.15);
        for (int i=0;i<2;++i) {
            fill({.29+i*(w-1.04),.59,.46,1.34},ink,.09);
            fill({.41+i*(w-1.04),.64,.18,1.24},m.accent,.075);
        }
    }
}

static void tankPlan(double x,double y,double radius) {
    circle(x+.07,y+.14,radius,ink,.13);
    circle(x,y,radius,0x2f3b42);
    ring(x,y,radius*.86,0x56666e,.07);
    ring(x,y,radius*.6,0x56666e,.06);
    circle(x,y,radius*.33,0x56666e);
    ring(x,y,radius*.33,0x8b9aa1,.05);
}

static void solarPlan(double w,double d) {
    int panels=(int)fmax(1,round(w/mm(1140)));
    double step=w/panels;
    fill({.07,.14,w,d},ink,.05,.14);
    for (int i=0;i<panels;++i) {
        Rect r={i*step+.035,0,step-.07,d};
        fill(r,0x1f3f66);
        for (int j=1;j<6;++j) line(r.x+r.w*j/6,0,r.x+r.w*j/6,d,0x587da6,.025);
        for (int j=1;j<12;++j) line(r.x,d*j/12,right(r),d*j/12,0x587da6,j==6 ? .06 : .025);
        border(r,0xc9d3d9,.09);
    }
    line(0,d-.03,w,d-.03,0x8b9aa1,.1);
}

static void heaterPlan(double w,double d) {
    fill({.07,.14,w,d},ink,.08,.12);
    fill({.1,.6,w-.2,d-.6},0xd6dfe2,.05);
    for (int i=0;i<14;++i) line(.35+i*(w-.7)/13,1,.35+i*(w-.7)/13,d-.18,0x2d4465,.19);
    fill({.1,d-.24,w-.2,.2},0x8b9aa1,.05);
    fill({0,0,w,1.45},paper,.5);
    border({0,0,w,1.45},0x8b9aa1,.07,.5);
    line(.4,.45,w-.4,.45,0xdde4e6,.12);
}

void productPlan(Article article,const Materials &m,ItemSize p) {
    double w=p.width,d=p.depth,x=w*.5,y=d*.5;
    Rect r={0,0,w,d};
    switch (article) {
        case SingleFrame: case DoubleFrame: case QueenFrame: case KingFrame: bed(r,m);break;
        case SmallSofa: case LargeSofa: case Armchair: case Chaise: case GardenChair: sofa(r,m);break;
        case Nightstand: case EndTable: case CoffeeTable:
            slab(r,m.cabinet,walnut,article==CoffeeTable ? .63 : .16);
            if (article==Nightstand) {circle(x,y,.45,linen);ring(x,y,.45,m.hardware,.058);}
            else plant(w*.64,y,.46);
            if (article==CoffeeTable) {
                slab({.54,.49,.99,.97},linen,walnut,.045,.032);
                line(.68,.72,1.29,.72,m.accent,.076);
            }
            break;
        case Wardrobe: case Chest: case MediaUnit: case Bookcase:
            slab(r,m.cabinet,walnut,.065);
            if (article==MediaUnit) fill({.25,y-.19,w-.5,.32},0x25353a,.047);
            else for (int i=1;i<4;++i) line(w*i/4,0,w*i/4,d,walnut,.042);
            line(.04,d-.12,w-.04,d-.12,m.hardware,.06);break;
        case WovenRug:
            fill(r,m.textile,.17);border(inset(r,.13),m.accent,.073,.13);
            border(inset(r,.33),linen,.062,.11);
            for (double i=.15;i<w-.1;i+=.15) line(i,d-.14,i,d,walnut,.041);
            break;
        case DiningPair: case DiningFour: case DiningSix: case PedestalTable: case OutdoorTable:
            tableSetting(r,article,m);break;
        case Desk: case WritingTable: case Piano:
            slab({0,0,w,1.95},article==Piano ? ink : m.cabinet,walnut,.106);
            if (article==Piano) {
                for (int i=0;i<40;++i) fill({.12+i*(w-.24)/40,1.17,(w-.24)/40-.016,.64},linen);
                for (int i=1;i<40;++i) if (i%7!=3 && i%7) fill({.074+i*(w-.24)/40,1.14,.077,.42},ink);
            } else {
                fill({x-1.21,.42,2.42,.26},ink,.067);
                slab({x-.81,1.02,1.62,.62},0xe0e4df,slate,.058,.045);
            }
            slab({x-.91,d-1.79,1.82,1.77},slate,ink,.32);
            if (article!=Piano) line(x-.74,d-.19,x+.74,d-.19,m.accent,.22);
            break;
        case FloorLamp: circle(x,y,x,linen);ring(x,y,x,m.hardware,.07);circle(x,y,.21,m.accent);break;
        case Houseplant: case LargePlant: plant(x,y,x);break;
        case WeightBench: case DumbbellRack: case Treadmill: case ExerciseBike: case ExerciseMat:
            fitnessPlan(r,article,m);break;
        case ShadeTree: case FruitTree:
            drawSiteTree(x,y,x,article==ShadeTree ? 0 : 1);
            if (article==FruitTree) for (int i=0;i<12;++i) circle(x+x*.71*cos(i*2.4),y+y*.68*sin(i*2.4),.112,0xf8b44f);
            break;
        case Flowers: case Herbs:
            slab(r,m.cabinet,walnut,.11);fill(inset(r,.12),0x79563a,.06);
            for (int i=0;i<7;++i) {
                double u=w*(i+.5)/7;
                plant(u,y+.12*sin(i),.52);
                if (article==Flowers) circle(u,y+.14*cos(i),.17,i%2 ? 0xfbf5cf : 0xf17f68);
            }
            break;
        case GardenBench: case SunLounger:
            slab(r,m.cabinet,walnut,.08);
            for (double i=.13;i<d;i+=.31) line(.05,i,w-.05,i,walnut,.036);
            if (article==SunLounger) {fill(inset(r,.16),m.textile,.23);slab({.23,.47,w-.46,1.42},linen,walnut,.14);}
            break;
        case Brazier: case WaterBowl:
            circle(x,y,x,m.cabinet);ring(x,y,x,walnut,.064);
            circle(x,y,x-.18,article==Brazier ? 0x6e4c40 : 0x79bcc4);
            ring(x,y,x*.58,linen,.057);circle(x,y,.37,article==Brazier ? 0xef964f : 0xeef7fa);
            break;
        case Washer: case Dryer:
            slab(r,paper,slate,.075);line(.04,d-.21,w-.04,d-.21,slate,.06);
            circle(w-.38,d-.4,.12,m.accent);break;
        case Car: car(x,y,1);break;
        case Motorcycle:
            for (int i=0;i<2;++i) fill({x-.26,i*(d-1.58),.52,1.58},ink,.22);
            slab({x-.7,.82,1.4,d-1.63},m.accent,slate,.55);
            fill({x-.56,d*.47,1.12,d*.35},ink,.35);line(.12,1.6,w-.12,1.6,slate,.23);
            break;
        case WaterTank: tankPlan(x,y,x-.05);break;
        case TankTower:
            for (int i=0;i<2;++i) {
                line(.15,.15+i*(d-.3),w-.15,.15+i*(d-.3),0x6f7f87,.17);
                line(.15+i*(w-.3),.15,.15+i*(w-.3),d-.15,0x6f7f87,.17);
            }
            for (int i=0;i<4;++i) fill({i%2 ? w-.36 : 0,i/2 ? d-.36 : 0,.36,.36},slate,.04);
            tankPlan(x,y,mm(545));
            break;
        case SolarPanels: solarPlan(w,d);break;
        case SolarHeater: heaterPlan(w,d);break;
        default: break;
    }
}

static void kitchenTop(Rect base, Configuration layout, const Decor &decor, bool working, bool island) {
    const Materials &style=materials[decor.palette];
    slab(base,worktopColor(decor.worktop,decor.palette),style.cabinet,.08);
    double step=base.w/fmax(1,round(base.w/mm(600)));
    for (double x=0;x<base.w-.01;x+=step)
        line(x+.02,base.h-.048,x+step-.02,base.h-.048,style.cabinet,.144);
    if (!working) {
        if (island) {
            circle(base.w*.66,base.h*.5,.57,style.accent);
            for (int i=0;i<6;++i)
                circle(base.w*.66+.29*cos(i*2.4),base.h*.5+.24*sin(i*2.4),.165,i%2 ? 0xf4ac47 : 0x94aa55);
            for (int i=0;i<2;++i) circle(base.w*.27+i*.6,base.h*.6,.22,0xa6bab8);
        } else if (base.w>3.6) plant(base.w*.68,base.h*.5,.48);
        return;
    }
    Worktop top=appliances(layout,base.w,decor);
    Rect sink=top.sink,hob=top.hob;
    slab(sink,0x9daeb1,slate,.15);
    Rect bowl=sinkBowl(sink,decor.sink,decor.sinkRight,0);
    for (int i=0;i<(decor.sink==TwinSink ? 2 : 1);++i) {
        Rect r=i ? sinkBowl(sink,decor.sink,decor.sinkRight,1) : bowl;
        fill(r,0xbdcdd0,.12);
        circle(midX(r),midY(r),.094,slate);
    }
    if (decor.sink==DrainboardSink) {
        double x=decor.sinkRight ? sink.x+.09 : right(bowl)+.053;
        for (int i=0;i<6;++i)
            line(x,sink.y+.16+i*.213,x+sink.w-bowl.w-.218,sink.y+.16+i*.213,slate,.03);
    }
    double tap=decor.sink==TwinSink ? midX(sink) : midX(bowl);
    line(tap,.17,tap,.68,hardwareColor(decor.metal,decor.palette),.12);
    if (decor.oven) line(midX(hob)-mm(300),base.h-.038,midX(hob)+mm(300),base.h-.038,0x293337,.096);
    fill(hob,0x354348,.07);
    int n=hob.w<1.72 ? 1 : 2;
    for (int i=0;i<n;++i) for (int j=0;j<2;++j) {
        double x=hob.x+hob.w*(i+.5)/n,y=hob.y+hob.h*(j+.5)/2;
        ring(x,y,j==i ? .28 : .236,0xb6c1bc,.04);
        circle(x,y,.1,0x20272d);
        if (decor.cooktop==Gas) for (int k=0;k<4;++k) {
            double dx=cos(k*pi*.5),dy=sin(k*pi*.5);
            line(x+dx*.143,y+dy*.143,x+dx*.33,y+dy*.33,0x929da0,.067);
        }
    }
    Rect first=decor.sinkRight ? hob : sink,last=decor.sinkRight ? sink : hob;
    if (last.x-right(first)>1.65) slab({right(first)+.27,.54,1.05,.85},wood,walnut,.14,.04);
}

static void toiletTop(Rect r, Toilet toilet) {
    double x=midX(r);
    if (toilet==SquatPan) {
        slab(r,paper,0x859fa0,.22);
        for (int i=0;i<2;++i) for (int j=0;j<7;++j) {
            double left=i ? r.w-.42 : .1,y=.34+j*.2;
            line(left,y,left+.31,y,0x9bb3b0,.054);
        }
        fill({x-.34,.16,.68,r.h-.32},0xb4c7c7,.34);
        circle(x,.49,.22,0x577276);
        return;
    }
    double tank=toilet==WallHung ? .16 : .63;
    slab({.01,tank-.06,r.w-.02,r.h-tank+.06},paper,0x789398,.58);
    if (toilet!=WallHung) {
        slab({0,0,r.w,tank},toilet==Washlet ? 0xdde4e3 : paper,0x89a0a2,.12);
        circle(x,tank*.5,.088,0x95a9ac);
    }
    fill({.22,tank+.15,r.w-.44,r.h-tank-.36},0xc4d8da,.42);
    border({.19,tank+.12,r.w-.38,r.h-tank-.3},0x91aaa9,.046,.45);
    if (toilet==Washlet) line(.23,tank+.15,r.w-.23,tank+.15,pine,.105);
}

static void drawFittings(const Fittings &set,const Decor &decor) {
    const Materials &style=materials[decor.palette];
    for (int i=0;i<set.count;++i) {
        Fitting item=set.pieces[i];
        Rect p=item.bounds;
        Rect r={0,0,item.turn%2 ? p.h : p.w,item.turn%2 ? p.w : p.h};
        cairo_save(pen);
        cairo_translate(pen,midX(p),midY(p));
        cairo_rotate(pen,item.turn*pi*.5);
        cairo_translate(pen,-r.w*.5,-r.h*.5);
        switch (item.article) {
            case KitchenUnit: case SideUnit: case IslandUnit:
                kitchenTop(r,set.layout,decor,item.article==KitchenUnit,item.article==IslandUnit);
                break;
            case Refrigerator:
                slab(r,decor.fridge==BrushedSteel ? 0xcfdbda : decor.fridge==BlackSteel ? 0x394849 : style.cabinet,0x566668,.1);
                line(.03,r.h-.26,r.w-.03,r.h-.26,slate,.06);
                line(.25,r.h-.19,.25,r.h,slate,.12);break;
            case ToiletBowl:
                toiletTop(r,decor.toilet);
                if (decor.rinseSpray) {
                    line(r.w+.214,0,r.w+.214,.34,hardwareColor(decor.metal,decor.palette),.086);
                    circle(r.w+.214,.316,.094,slate);
                }
                break;
            case Basin:
                slab(r,decor.basin==Pedestal ? 0xfdfefa : worktopColor(decor.worktop,decor.palette),style.cabinet,
                     decor.basin==Pedestal ? .31 : .09);
                if (decor.basin==Vessel) {
                    double radius=fmin((r.h-.26)*.48,r.w*.42);
                    circle(midX(r),r.h-radius-.039,radius,paper);
                    circle(midX(r),r.h-radius-.039,radius-.073,0xc5d3d3);
                } else fill({.15,.28,r.w-.3,r.h-.4},0xb5ced1,.26);
                circle(midX(r),midY(r)+.11,.078,slate);
                line(midX(r),.07,midX(r),.44,hardwareColor(decor.metal,decor.palette),.106);break;
            case ShowerBase:
                slab(r,0xe5f0f1,0x86a4a7,.05);
                for (int n=0;n<4;++n) line(midX(r),midY(r),n%2*r.w,n/2*r.h,0x99b7b9,.031);
                circle(midX(r),midY(r),.14,slate);
                line(.03,0,.03,r.h,0x62999e,.09);
                break;
            case BathBody:
                if (decor.ovalTub) {
                    cairo_save(pen);
                    cairo_translate(pen,midX(r),midY(r));
                    cairo_scale(pen,r.w/r.h,1);
                    circle(0,0,r.h*.5,paper);
                    ring(0,0,r.h*.485,0x819ca4,.044);
                    circle(0,0,r.h*.422,0xb2d7dd);
                    cairo_restore(pen);
                    line(midX(r),0,midX(r),.67,hardwareColor(decor.metal,decor.palette),.1);
                    break;
                }
                slab(r,paper,0x819ca4,.37);
                fill(inset(r,.22),0xc1dbe0,.6);
                circle(.67,r.h*.5,.12,slate);
                line(.06,r.h*.5,.55,r.h*.5,slate,.1);break;
            case Drain:
                fill(r,slate,.05);
                for (int n=0;n<4;++n) line(.06,.06+n*.085,r.w-.06,.06+n*.085,linen,.025);
                break;
            default: productPlan(item.article,item.colour==paletteCount ? style : materials[item.colour],{r.w,r.h});break;
        }
        cairo_restore(pen);
    }
}

static void stairRoute(const StairRun &run) {
    Rect clear=run.clear;
    double start=run.nearY,end=run.farY;
    double x=clear.x+run.flight*.5,other=x+run.flight;
    double point=run.folded ? (clear.y+end)*.5 : end-.44;
    double entry=(start+bottom(clear))*.5;
    circle(x,entry,.15,pine);
    line(x,entry,x,point,pine,.105);
    if (run.folded) {
        line(midX(clear),end,midX(clear),start,0x495b56,.17);
        line(x,point,other,point,pine,.105);
        line(other,entry,other,point,pine,.105);
        line(other,entry,other-.47,entry-.76,pine,.11);
        line(other,entry,other+.47,entry-.76,pine,.11);
    } else {
        line(x,point,x-.46,point+.82,slate,.09);
        line(x,point,x+.46,point+.82,slate,.09);
    }
}

static void drawContents(Kind kind, Rect r, double scale, int turns, const Decor &decor,const Plan *plan,const Space *room) {
    if (r.w<10 || r.h<10 || scale<1) return;
    Rect footprint={0,0,r.w/scale,r.h/scale};
    turns=room ? roomTurn(*room) : furnitureTurns(kind,footprint,turns,decor.layout);
    cairo_save(pen);
    clip(inset(r,1));
    cairo_translate(pen,midX(r),midY(r));
    cairo_rotate(pen,turns*pi/2);
    cairo_scale(pen,scale,scale);
    double w=(turns%2 ? r.h : r.w)/scale,h=(turns%2 ? r.w : r.h)/scale;
    cairo_translate(pen,-w/2,-h/2);
    if (decor.floor!=StandardFloor || (hasFittings(kind) && decor.palette!=Natural))
        fill({0,0,w,h},decor.floor==StandardFloor ? materials[decor.palette].tiles : floorColors[decor.floor]);
    if (kind==Garden && decor.floor==StandardFloor) grass(w,h);
    if (kind!=Stairs) {
        if (kind!=Garden || decor.floor!=StandardFloor) {
            bool tile=tiledFloor(kind,decor.floor);
            double step=tile ? (kind==Parking ? 3.25 : mm(600)) : .75;
            for (double x=step;x<w;x+=step) line(x,0,x,h,tile ? paper : 0xb4936e,tile ? .066 : .031,tile ? .61 : .34);
            if (tile) for (double y=step;y<h;y+=step) line(0,y,w,y,paper,.066,.61);
        }
        if (room) drawFittings(roomFittings(*plan,*room),decor);
        else drawFittings(fittings(kind,decor,w,h),decor);
    } else if (kind==Stairs) {
        StairRun run=room ? stairRun(*plan,*room) : stairRun(w,h);
        Rect clear=run.clear;
        if (run.rightFirst) {cairo_translate(pen,midX(clear)*2,0);cairo_scale(pen,-1,1);}
        double start=run.nearY,end=run.farY;
        fill({clear.x,end,clear.w,start-end},0xf6dfbf);
        for (int i=0;i<run.risers;++i) {
            double y=end+i*run.tread;
            if (i+1<run.risers) fill({clear.x,y,clear.w,run.tread*.22},0xceb99c);
            line(clear.x,y,right(clear),y,0x937f64,.055);
        }
        stairRoute(run);
    }
    cairo_restore(pen);
}

void drawStairArrow(const Plan &plan,const Space &room,Rect r,double scale) {
    if (r.w<10 || r.h<10 || scale<1) return;
    int turns=roomTurn(room);
    StairRun run=stairRun(plan,room);
    cairo_save(pen);
    cairo_translate(pen,midX(r),midY(r));
    cairo_rotate(pen,turns*pi/2);
    cairo_scale(pen,scale,scale);
    cairo_translate(pen,(turns%2 ? r.h : r.w)/scale*-.5,(turns%2 ? r.w : r.h)/scale*-.5);
    if (run.rightFirst) {cairo_translate(pen,midX(run.clear)*2,0);cairo_scale(pen,-1,1);}
    stairRoute(run);
    cairo_restore(pen);
}

void drawContents(const Plan &plan,const Space &room,Rect r,double scale) {
    drawContents(room.kind,r,scale,room.turns,room.decor,&plan,&room);
}

void drawContents(Kind kind,Rect r,double scale,int turns,const Decor &decor) {
    drawContents(kind,r,scale,turns,decor,nullptr,nullptr);
}
