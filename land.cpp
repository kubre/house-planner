#include "planner.h"

Point gapPosition(Plot p, Field field) {
    Rect r=app.step==Margins ? envelope(p) : Rect{0,0,p.width,depth(p)};
    Point c=cutPoint(p,app.step==Margins);
    if (field==CutWidth) return c;
    if (field==Front || field==Back) {
        double y=field==Front ? bottom(r) : r.y;
        double x=midX(r);
        if (p.shape==Corner && (field==Front)==bool(p.corner&2))
            x=(c.x+(p.corner&1 ? right(r) : r.x))/2;
        return {x,y};
    }
    double x=field==Left ? r.x : right(r);
    double y=midY(r);
    if (p.shape==Corner && (field==Left)==bool(p.corner&1))
        y=(c.y+(p.corner&2 ? r.y : bottom(r)))/2;
    if (p.shape==Taper) {
        double slope=p.width*p.cutWidth*.5/depth(p);
        double factor=hypot(1,slope)-1;
        x+=(field==Left ? 1 : -1)*((depth(p)-y)*slope+(app.step==Margins ? gapValue(p,field)*factor : 0));
    }
    return {x,y};
}

int landHandle(Point mouse) {
    Plot plot=app.plan.plot;
    if (app.step==Land && plot.shape!=Rectangle) {
        Point cut=screen(cutPoint(plot,false));
        if (hypot(cut.x-mouse.x,cut.y-mouse.y)<22) return CutWidth;
    }
    double closest=24;
    int result=0;
    for (int i=Front;i<=Right;++i) {
        Point p=screen(gapPosition(plot,(Field)i));
        double d=hypot(p.x-mouse.x,p.y-mouse.y);
        if (d<closest) {closest=d;result=i;}
    }
    if (result) return result;
    Point points[6];
    int n=outline(plot,app.step==Margins,points);
    double distance=10;
    for (int i=0;i<n;++i) {
        Point a=screen(points[i]),b=screen(points[(i+1)%n]);
        double dx=b.x-a.x,dy=b.y-a.y;
        double t=limit(((mouse.x-a.x)*dx+(mouse.y-a.y)*dy)/fmax(1.,dx*dx+dy*dy),0,1);
        double d=hypot(mouse.x-a.x-t*dx,mouse.y-a.y-t*dy);
        if (d>distance) continue;
        distance=d;
        if (plot.shape==Corner && (i==1 || i==2)) {
            result=app.step==Land ? CutWidth : i==1 ? (plot.corner&1 ? Left : Right) : (plot.corner&2 ? Front : Back);
        } else if (fabs(dx)>fabs(dy)) result=a.y<screen({0,depth(plot)/2}).y ? Back : Front;
        else result=(a.x+b.x)/2<screen({plot.width/2,0}).x ? Left : Right;
    }
    return result;
}

static void handle(Point p, int side, bool hover) {
    bool cut=side==CutWidth;
    double radius=hover ? 19 : 16;
    circle(p.x,p.y+3,radius+3,0x173d30,.12);
    circle(p.x,p.y+1,radius+1,0x173d30,.14);
    circle(p.x,p.y,radius,hover || cut ? pine : paper);
    ring(p.x,p.y,radius,hover || cut ? paper : pine,1.8);
    cairo_save(pen);
    cairo_translate(pen,p.x,p.y);
    if (side==Front || side==Back) cairo_rotate(pen,pi/2);
    if (cut) cairo_rotate(pen,-pi/4);
    Color c=hover || cut ? paper : pine;
    line(-8,0,8,0,c,1.85);
    for (int d=-1;d<=1;d+=2) {
        line(d*8,0,d*4.2,-4,c,1.85);
        line(d*8,0,d*4.2,4,c,1.85);
    }
    cairo_restore(pen);
}

static void plotPath(Point *points, int count) {
    cairo_move_to(pen,points[0].x,points[0].y);
    for (int i=1;i<count;++i) cairo_line_to(pen,points[i].x,points[i].y);
    cairo_close_path(pen);
}

static void measure(Point p, double distance, Field field) {
    char n[32],text[60];
    number(n,sizeof(n),distance*unit(app.plan),2);
    snprintf(text,sizeof(text),"%s %s",n,lengthUnit());
    double width=textWidth(text,13,true)+18;
    Rect r={p.x-width/2,p.y-13,width,26};
    bool over=contains(r,app.mouse);
    fill(r,over ? pine : paper,8,.96);
    border(r,over ? pine : 0xd4e2da,1,8);
    label(text,p.x,p.y,13,over ? paper : 0x40594f,true,.5);
    target(r,EditField,field,"Click to enter an exact distance");
}

static void leaves(Rect r) {
    double radius=limit(fmin(r.w,r.h)*.065,11,39);
    drawSiteTree(r.x+radius*.94,r.y+radius*1.32,radius*.89,0);
    drawSiteTree(r.x+radius*2.1,r.y+radius*.66,radius*.64,1);
    drawSiteTree(r.x+radius*.69,r.y+radius*2.61,radius*.55,2);
    drawSiteTree(right(r)-radius*.95,bottom(r)-radius*1.4,radius,2);
    drawSiteTree(right(r)-radius*2.17,bottom(r)-radius*.79,radius*.65,1);
    drawSiteTree(right(r)-radius*2.97,bottom(r)-radius*.58,radius*.37,0);
}

void drawLand(Rect bounds) {
    Plot plot=app.plan.plot;
    bool margins=app.step==Margins;
    bool occupied=false;
    for (int i=0;i<app.plan.count;++i) {
        if (app.plan.spaces[i].floor==app.level) {occupied=true;break;}
    }
    Point outer[6],inside[6];
    int count=outline(plot,false,outer);
    outline(plot,true,inside);
    for (int i=0;i<count;++i) {outer[i]=screen(outer[i]);inside[i]=screen(inside[i]);}
    for (int i=6;i>0;--i) {
        cairo_save(pen); cairo_translate(pen,0,2*i);
        poly(outer,count,0x193f2a,0,.033);
        cairo_restore(pen);
    }
    cairo_save(pen); cairo_translate(pen,0,5); poly(outer,count,0x91b38e); cairo_restore(pen);
    cairo_save(pen);
    plotPath(outer,count);cairo_clip(pen);
    cairo_pattern_t *pattern=cairo_pattern_create_linear(bounds.x,bounds.y,right(bounds),bottom(bounds));
    cairo_pattern_add_color_stop_rgb(pattern,0,.78,.88,.72);
    cairo_pattern_add_color_stop_rgb(pattern,.58,.853,.919,.762);
    cairo_pattern_add_color_stop_rgb(pattern,1,.73,.846,.673);
    cairo_set_source(pen,pattern);cairo_paint(pen);cairo_pattern_destroy(pattern);
    double spacing=limit(app.view.scale*(app.plan.metric ? 1/metresPerFoot : 4),22,80);
    for (double x=bounds.x;x<right(bounds);x+=spacing) line(x,bounds.y,x,bottom(bounds),paper,1.25,.38);
    for (double y=bounds.y;y<bottom(bounds);y+=spacing) line(bounds.x,y,right(bounds),y,paper,1.25,.38);
    if (app.furniture) leaves(bounds);
    cairo_restore(pen);
    poly(outer,count,margins ? 0x668668 : pine,margins ? 1.5 : 2.5);
    if (!margins && !occupied && plot.front+plot.back+plot.left+plot.right>epsilon) {
        poly(inside,count,paper,0,.24);
        dash(7,5);
        poly(inside,count,0x719672,1.4);
        dash();
    }
    if (margins || occupied) {
        poly(inside,count,0xfffdf7);
        cairo_save(pen);
        plotPath(inside,count);cairo_clip(pen);
        for (double x=bounds.x;x<right(bounds);x+=spacing) line(x,bounds.y,x,bottom(bounds),0xb8c8b8,1,.35);
        for (double y=bounds.y;y<bottom(bounds);y+=spacing) line(bounds.x,y,right(bounds),y,0xb8c8b8,1,.35);
        cairo_restore(pen);
        if (occupied) drawFloorContents(app.plan,app.level,true);
        if (margins || !occupied) {dash(8,5);poly(inside,count,pine,2.5);dash();}
    }
    Rect center=plot.shape==Corner ? screenRect(layout(plot)) : bounds;
    if (margins && plot.shape!=Corner) center=screenRect(envelope(plot));
    double x=midX(center),y=midY(center);
    char n[44],value[70];
    number(n,sizeof(n),(margins ? buildableArea(plot) : plot.area)*squareUnit(app.plan),2);
    snprintf(value,sizeof(value),"%s %s",n,areaUnit());
    double size=limit(fmin(center.w*.102,center.h*.114),16,42);
    double available=fmax(30,center.w-60);
    if (!occupied && center.h>85 && center.w>100) {
        bool start=!margins && !app.plan.count && !app.hand && center.w>=279 && center.h>=242 &&
                   (app.drag==NoDrag || app.drag==PickOnLand) && contains(app.view.canvas,{x,y});
        double tileWidth=limit((center.w-74)*.5,99,135);
        double tileHeight=limit(center.h*.21,76,97);
        if (start) y-=tileHeight*.5+27;
        const char *caption=margins ? "Space for your home" : "Fixed area";
        double offset=textWidth(caption,14,true)/2;
        if (!margins) icon(LockIcon,x-offset-5,y-size*.84,pine,17);
        label(caption,x+(margins ? 0 : 8),y-size*.84,14,pine,true,.5,available);
        label(value,x,y+size*.1,size,0x143f32,true,.5,available);
        if (!margins && !app.hand) {
            double width=fmin(available,textWidth(value,size,true)+10);
            target({x-width/2,y-size*.55,width,size*1.25},EditField,Area,"Change the total area");
        }
        if (start) {
            double top=y+size*.67+23;
            label("Start on the ground floor",x,top,14,0x254d3e,true,.5,available);
            groundOption({x-tileWidth-6,top+17,tileWidth,tileHeight},GardenAndParking,true);
            groundOption({x+6,top+17,tileWidth,tileHeight},LivingRooms,true);
        }
    }
    int hot=landHandle(app.mouse);
    for (int i=Front;i<=Right;++i) {
        Point position=screen(gapPosition(plot,(Field)i));
        if (margins) {
            double distance=gapValue(plot,(Field)i);
            Point m=position;
            if (i==Front || i==Back) {
                m.x+=57;
                if (occupied) m.y+=i==Front ? 16 : -16;
            } else {
                if (occupied) m.x+=i==Left ? -53 : 53;
                else m.y+=41;
            }
            measure(m,distance,(Field)i);
        }
        handle(position,i,hot==i || (app.drag!=NoDrag && app.handle==i));
    }
    if (!margins && plot.shape!=Rectangle) handle(screen(cutPoint(plot,false)),CutWidth,hot==CutWidth);
    if (!margins) {
        measure({midX(bounds),bounds.y-40},plot.width,Width);
        measure({bounds.x-63,midY(bounds)},depth(plot),Depth);
    }
    double road=bottom(bounds)+30;
    fill({bounds.x-17,road,bounds.w+34,30},0xdfe4e2,8);
    dash(13,10);line(bounds.x-6,road+15,right(bounds)+6,road+15,paper,2);dash();
    fill({midX(bounds)-60,road,120,30},0xdfe4e2);
    label("Front  ·  Road",midX(bounds),road+15,13,0x556a61,true,.5);
}
