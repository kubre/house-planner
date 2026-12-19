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

static void garden(double w, double h) {
    for (double i = -h; i < w; i += 2.75) line(i,0,i+h,h,0xf1f5d5,.96,.26);
    double size = fmin(3.45,fmin(w*.24,h*.22));
    if (h > 12 && w > 8) {
        for (int i=0;i<6;++i) {
            double y = h-i*1.48-1.2;
            slab({w*.66-.8+.3*sin(i),y,1.8,1.1},0xf5f0dc,0xbdbc9f,.16,.045);
        }
        for (double y=1.2;y<h;y+=1.17) circle(.68,y,.79,0x75a566);
        for (double x=1.2;x<w;x+=1.17) circle(x,.65,.78,0x78a565);
    }
    drawSiteTree(size*1.26,size*1.31,size,0);
    drawSiteTree(w-size*1.03,size*1.05,size*.77,1);
    drawSiteTree(size*1.1,h-size*1.17,size*.89,2);
    if (h > size*5.5) {
        drawSiteTree(size*.61,size*2.64,size*.49,1);
        drawSiteTree(w-size*.59,h-size*.93,size*.47,0);
        drawSiteTree(size*.74,h-size*2.45,size*.56,1);
        for (int i = 0; i < 16; ++i) {
            double x = 1.4+cos(i)*.44, y = 1.6+i*(h-3)/16.;
            circle(x,y,.16,i%2 ? 0xf3e4b1 : 0xe3aa87);
        }
        slab({w-2.1,fmin(h*.25,7.),1.5,5},wood,walnut);
        for (int i=0;i<3;++i) line(w-1.83+i*.43, fmin(h*.25,7.)+.1, w-1.83+i*.43, fmin(h*.25,7.)+4.9,linen,.06);
    }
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

static void sofa(double x, double y, double length) {
    slab({x,y,length,2.9},0xe8ddd0,0x9d8e7d,.43);
    int seats = length > 6.1 ? 3 : 2;
    double w = (length-1)/seats;
    for (int i = 0; i < seats; ++i) {
        slab({x+.5+i*w,y+.56,w,2.15},0xfffcf4,0xb4a798,.28);
        fill({x+.51+i*w,y+.4,w-.02,.52},0xf4eadb,.2);
    }
    for (int i = 0; i < 2; ++i) {
        double left = x+.13 + i*(length-.61);
        slab({left,y+.4,.35,2.33},linen,0xb4a798,.15);
        cairo_save(pen);
        cairo_translate(pen,x+1.24+i*(length-2.48),y+1.48);
        cairo_rotate(pen,i==0 ? .22 : -.22);
        slab({-.57,-.57,1.14,1.14}, i ? 0x92ac98 : 0xd9956e, i ? 0x739380 : 0xb2785a,.19);
        cairo_restore(pen);
    }
}

static void lounge(double w, double h) {
    double length = fmin(w*.51,9.1);
    double x = w*.45-length/2;
    double y = fmin(h*.15,2.1);
    fill({x-1,y+1.33,length+2.9,7.1},0xe4c6a2,.18);
    border({x-.61,y+1.73,length+2.12,6.3},linen,.1,.1);
    for (double i=x-.7;i<x+length+1.7;i+=.29) line(i,y+8.44,i,y+8.68,0xc8aa82,.071);
    sofa(x,y,length);
    if (w>14) {
        cairo_save(pen);
        cairo_translate(pen,x-3.35,y+7.95);
        cairo_rotate(pen,-pi/2);
        sofa(0,0,5.8);
        cairo_restore(pen);
    }
    slab({w*.45-2.05,y+4.63,4.1,2.27},0xd9ac79,walnut,.7);
    fill({w*.45-1.37,y+5.03,1.1,1.39},0xf8f5ea,.07);
    line(w*.45-.94,y+5.24,w*.45-.56,y+5.24,slate,.08);
    plant(w*.45+1.04,y+5.8,.65);
    double stand=fmin(7.74,h-y-4.2);
    slab({w-2.13,y+.2,1.46,stand},wood,walnut);
    fill({w-1.63,y+1,.4,stand-1.65},0x32413f,.08);
    if (h>=16.5) plant(w-1.95,y+9.8,1.13);
    plant(1.63,1.6,1.21);
}

static void bed(double w, double h) {
    double d = fmin(w*.53,6.9);
    double x = w*.5-d*.5;
    slab({x,.62,d,7.4},linen,0xa17f6a,.25);
    fill({x,.35,d,.4},wood,.07);
    for (int i=0;i<2;++i) {
        slab({x+.21+i*d*.5,.91,d*.5-.46,1.58},paper,0xd0beb0,.23);
        if (x<2.05) continue;
        double a = i ? x+d+.4 : x-2;
        slab({a,.55,1.58,1.61},0xd6b18a,walnut,.15);
        circle(a+.79,1.35,.46,linen);
    }
    slab({x-.06,2.83,d+.12,5.25},0xc8a69d,0xaa8575,.24);
    fill({x-.12,2.78,d+.24,.86},0xf3e7d7,.18);
    fill({x-.12,6.46,d+.24,1.04},0xa17662,.14);
    if (h>12 && w>10.5) {
        for (int i=0;i<3;++i) slab({w-2.45,h-2.2*(i+1),2.25,2.2},0xe0c09f,walnut,.04);
        plant(1.55,h-1.49,1.16);
    }
}

static void kitchenTop(Rect base, Configuration layout, const Materials &style, bool working) {
    slab(base,style.surface,style.cabinet,.08);
    double step=base.w/fmax(1,round(base.w/mm(600)));
    for (double x=0;x<base.w-.01;x+=step)
        line(x+.02,base.h-.048,x+step-.02,base.h-.048,style.cabinet,.144);
    if (!working) {
        if (base.w>3.6) plant(base.w*.68,base.h*.5,.48);
        return;
    }
    Worktop top=appliances(layout,base.w);
    Rect sink=top.sink,hob=top.hob;
    slab(sink,0x9daeb1,slate,.15);
    fill(inset(sink,.097),0xbdcdd0,.12);
    circle(midX(sink),midY(sink),.094,slate);
    line(midX(sink),.17,midX(sink),.68,slate,.12);
    fill(hob,0x354348,.07);
    int n=hob.w<1.72 ? 1 : 2;
    for (int i=0;i<n;++i) for (int j=0;j<2;++j) {
        double x=hob.x+hob.w*(i+.5)/n,y=hob.y+hob.h*(j+.5)/2;
        ring(x,y,j==i ? .28 : .236,0xb6c1bc,.04);
        circle(x,y,.1,0x20272d);
    }
    if (hob.x-right(sink)>1.65) slab({right(sink)+.27,.54,1.05,.85},wood,walnut,.14,.04);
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

static void drawFittings(Kind kind, Decor decor, double w,double h) {
    const Materials &style=materials[decor.palette];
    Fittings set=fittings(kind,decor,w,h);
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
                kitchenTop(r,set.layout,style,item.article==KitchenUnit);
                break;
            case Refrigerator:
                slab(r,0xcfdbda,0x566668,.1);
                line(.03,r.h-.26,r.w-.03,r.h-.26,slate,.06);
                line(.25,r.h-.19,.25,r.h,slate,.12);break;
            case ToiletBowl: toiletTop(r,decor.toilet);break;
            case Basin:
                slab(r,style.surface,style.cabinet,.09);
                fill({.15,.28,r.w-.3,r.h-.4},0xb5ced1,.26);
                circle(midX(r),midY(r)+.11,.078,slate);
                line(midX(r),.07,midX(r),.44,slate,.106);break;
            case ShowerBase:
                slab(r,0xe5f0f1,0x86a4a7,.05);
                for (int n=0;n<4;++n) line(midX(r),midY(r),n%2*r.w,n/2*r.h,0x99b7b9,.031);
                circle(midX(r),midY(r),.14,slate);
                line(.03,0,.03,r.h,0x62999e,.09);
                line(midX(r),0,midX(r),.72,slate,.09);
                ring(midX(r),.76,.33,slate,.075);break;
            case BathBody:
                slab(r,paper,0x819ca4,.37);
                fill(inset(r,.22),0xc1dbe0,.6);
                circle(.67,r.h*.5,.12,slate);
                line(.06,r.h*.5,.55,r.h*.5,slate,.1);break;
            case Drain:
                fill(r,slate,.05);
                for (int n=0;n<4;++n) line(.06,.06+n*.085,r.w-.06,.06+n*.085,linen,.025);
                break;
        }
        cairo_restore(pen);
    }
}

void drawContents(Kind kind, Rect r, double scale, int turns, Decor decor) {
    if (r.w<10 || r.h<10 || scale<1) return;
    Rect footprint={0,0,r.w/scale,r.h/scale};
    turns=furnitureTurns(kind,footprint,turns,decor.layout);
    cairo_save(pen);
    clip(inset(r,1));
    cairo_translate(pen,midX(r),midY(r));
    cairo_rotate(pen,turns*pi/2);
    cairo_scale(pen,scale,scale);
    double w=(turns%2 ? r.h : r.w)/scale,h=(turns%2 ? r.w : r.h)/scale;
    cairo_translate(pen,-w/2,-h/2);
    if (decor.floor!=StandardFloor || (hasFittings(kind) && decor.palette!=Natural))
        fill({0,0,w,h},decor.floor==StandardFloor ? materials[decor.palette].tiles : floorColors[decor.floor]);
    if (kind==Garden) garden(w,h);
    else if (kind==Parking || hasFittings(kind)) {
        bool tile=tiledFloor(kind,decor.floor);
        double step=tile ? (kind==Parking ? 3.25 : mm(600)) : .75;
        for (double x=step;x<w;x+=step) line(x,0,x,h,paper,.066,.61);
        if (tile) for (double y=step;y<h;y+=step) line(0,y,w,y,paper,.066,.61);
        if (kind==Parking && carFits(footprint)) {
            int cars=w>=18 ? 2 : 1;
            double center=limit(h*.45,7.15,h-7.15);
            for (int i=0;i<cars;++i) {
                double x=w*(.5+i)/cars;
                for (int side=-1;side<=1;side+=2) {
                    line(x+side*3.8,center-7.1,x+side*3.8,center+7.1,paper,.14);
                    line(x+side*3.8,center-7.1,x+side*2.6,center-7.1,paper,.14);
                }
                car(x,center,1);
            }
        }
        if (hasFittings(kind)) drawFittings(kind,decor,w,h);
    } else if (kind==Stairs) {
        bool split=w>=5.8 && h>=8;
        double top=split ? fmin(h*.26,3) : 0;
        double step=(h-top)/fmax(2,round((h-top)/.92));
        for (double y=top;y<h-.01;y+=step) {
            fill({.1,y,w-.2,step*.28},0xceb99c);
            line(.12,y,w-.12,y,0x937f64,.055);
        }
        double x=split ? w*.25 : w*.5;
        if (split) {
            line(w*.5,top,w*.5,h,0x495b56,.19);
            line(x,top/2,w-x,top/2,slate,.085);
            line(w-x,h-.75,w-x,top/2,slate,.085);
            line(w-x,h-.75,w-x-.47,h-1.45,slate,.085);
            line(w-x,h-.75,w-x+.47,h-1.45,slate,.085);
        } else {
            line(x,.81,x-.53,1.6,slate,.09);
            line(x,.81,x+.53,1.6,slate,.09);
        }
        line(x,h-.75,x,split ? top/2 : .81,slate,.09);
    } else {
        for (double x=.66;x<w;x+=.84) line(x,0,x,h,0xb4936e,.031,.26);
        if (kind==Hall && w>=8-epsilon && h>=10-epsilon) lounge(w,h);
        if (kind==Bedroom && w>=7-epsilon && h>=8-epsilon) bed(w,h);
        if (kind==Balcony) {
            for (double x=0;x<w;x+=.72) line(x,h-.33,x,h,slate,.1);
            plant(1.5,h*.5,1.18); plant(w-1.6,h*.5,1.21);
        }
        if (kind==Dining && w>=6-epsilon && h>=6-epsilon) {
            double length=fmin(w-1.2,6.9),cx=w/2,cy=h*.46;
            int chairs=length>5.6 ? 3 : 2;
            for (int i=0;i<chairs;++i) {
                double x=cx-length*.5+length*(i+.5)/chairs;
                for (int side=-1;side<=1;side+=2) {
                    double y=cy+side*fmin(2.18,h*.27);
                    slab({x-.74,y-.72,1.48,1.44},linen,walnut,.35);
                    line(x-.52,y+side*.53,x+.52,y+side*.53,0xb59d83,.11);
                }
            }
            slab({cx-length*.5,cy-1.52,length,3.04},0xd7aa74,walnut,.42);
            plant(cx,cy,.58);
        }
        if (kind==Office && w>=5-epsilon && h>=5-epsilon) {
            slab({w*.5-2.28,.51,4.56,1.89},0xddbd98,walnut);
            slab({w*.5-1.1,3,2.2,1.96},slate,ink,.51);
            fill({w*.5-1.36,.82,2.72,.39},ink,.07);
            plant(.91,h-1.08,.85);
        }
        if (kind==Utility && h>=3) for (int i=0;i<2 && w>=2.7+i*2.55;++i) {
            slab({.2+i*2.55,.19,2.5,2.5},paper,slate);
            ring(1.45+i*2.55,1.5,.77,slate,.1);
        }
    }
    cairo_restore(pen);
}
