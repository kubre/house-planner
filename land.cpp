#include "planner.h"

Point gapPosition(const Plot &p, Field field) {
    bool margins=app.step==Margins || app.menu==HouseIdeas;
    Rect r=margins ? envelope(p) : Rect{0,0,p.width,depth(p)};
    Point c=cutPoint(p,margins);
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
        x+=(field==Left ? 1 : -1)*((depth(p)-y)*slope+(margins ? gapValue(p,field)*factor : 0));
    }
    return {x,y};
}

Field plotSide(const Plot &plot, int edge) {
    if (plot.shape!=Corner) {
        const Field sides[]={Back,Right,Front,Left};
        return sides[edge];
    }
    if (edge==0 || edge==2) return plot.corner&2 ? Front : Back;
    if (edge==4) return plot.corner&2 ? Back : Front;
    if (edge==5) return plot.corner&1 ? Right : Left;
    return plot.corner&1 ? Left : Right;
}

static double edgeDistance(Point mouse, Point a, Point b) {
    double dx=b.x-a.x,dy=b.y-a.y;
    double t=limit(((mouse.x-a.x)*dx+(mouse.y-a.y)*dy)/fmax(epsilon,dx*dx+dy*dy),0,1);
    return hypot(mouse.x-a.x-t*dx,mouse.y-a.y-t*dy);
}

Field marginAt(const Plot &plot, Point mouse) {
    Point p=world(mouse,app.view);
    if (onPlot(plot,p,true)) return NoField;
    bool inside=onPlot(plot,p,false);
    Point outlinePoints[6];
    int count=outline(plot,false,outlinePoints);
    double best=1+epsilon;
    Field side=NoField;
    for (int i=0;i<count;++i) {
        Field candidate=plotSide(plot,i);
        double margin=inside ? gapValue(plot,candidate) : 6/app.view.scale;
        if (margin<=epsilon) continue;
        double distance=edgeDistance(p,outlinePoints[i],outlinePoints[(i+1)%count])/margin;
        if (distance<best) {best=distance;side=candidate;}
    }
    return side;
}

int landHandle(Point mouse) {
    if (app.anchored) return 0;
    const Plot &plot=app.plan.plot;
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
    if (app.step==Margins) {
        Field side=marginAt(plot,mouse);
        if (side) return side;
    }
    Point points[6];
    int n=outline(plot,app.step==Margins,points);
    double distance=10;
    for (int i=0;i<n;++i) {
        double d=edgeDistance(mouse,screen(points[i]),screen(points[(i+1)%n]));
        if (d>distance) continue;
        distance=d;
        result=app.step==Land && plot.shape==Corner && (i==1 || i==2) ? CutWidth : plotSide(plot,i);
    }
    return result;
}

void drawEdgeHandle(Point p, int side, bool hover) {
    bool cut=side==CutWidth;
    double radius=hover ? 15 : 13;
    Rect frame={p.x-radius,p.y-radius,2*radius,2*radius};
    fill(frame,hover || cut ? pine : paper,3);
    border(frame,pine,1.5,3);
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

void drawGapHandles(const Plot &plot) {
    for (int side=Front;side<=Right;++side) {
        Point center=screen(gapPosition(plot,(Field)side));
        Rect r={center.x-18,center.y-18,36,36};
        if (!contains(inset(app.view.canvas,19),center)) continue;
        bool active=app.drag==SetGap ? app.handle==side : app.activeEdge==side || contains(r,app.mouse);
        drawEdgeHandle(center,side,active);
        target(r,SelectEdge,side);
    }
}

void drawFlatHandles() {
    const Plot &plot=app.plan.plot;
    int hot=landHandle(app.mouse);
    for (int side=Front;side<=Right;++side)
        drawEdgeHandle(screen(gapPosition(plot,(Field)side)),side,hot==side || (app.drag!=NoDrag && app.handle==side));
    if (plot.shape!=Rectangle) drawEdgeHandle(screen(cutPoint(plot,false)),CutWidth,hot==CutWidth);
}

static void plotPath(Point *points, int count) {
    cairo_move_to(pen,points[0].x,points[0].y);
    for (int i=1;i<count;++i) cairo_line_to(pen,points[i].x,points[i].y);
    cairo_close_path(pen);
}

static void measure(Point p, double distance, Field field) {
    char text[60];
    lengthText(text,sizeof(text),distance,app.plan.metric);
    double width=textWidth(text,13,true)+18;
    p.x=limit(p.x,app.view.canvas.x+width*.5+4,right(app.view.canvas)-width*.5-4);
    Rect r={p.x-width/2,p.y-13,width,26};
    bool over=contains(r,app.mouse);
    fill(r,over ? pine : paper,2,.96);
    border(r,over ? pine : edge,1,2);
    label(text,p.x,p.y,12.5,over ? paper : ink,true,.5);
    target(r,SelectEdge,field,"Click to adjust this edge");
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
    const Plot &plot=app.plan.plot;
    bool margins=app.step==Margins;
    bool sample=showGroundChoices() && app.sampleGround>=0 && app.sampleFits;
    bool occupied=false;
    for (int i=0;i<app.plan.spaces.count;++i) {
        if (app.plan.spaces[i].floor==app.level) {occupied=true;break;}
    }
    Point outer[6],inside[6];
    int count=outline(plot,false,outer);
    outline(plot,true,inside);
    for (int i=0;i<count;++i) {outer[i]=screen(outer[i]);inside[i]=screen(inside[i]);}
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
    bool parcels=false;
    for (int i=0;i<4;++i) if (markedLand(plot,i)) parcels=true;
    if (app.furniture && !parcels) leaves(bounds);
    cairo_restore(pen);
    poly(outer,count,margins ? 0x668668 : pine,margins ? 1.5 : 2.5);
    bool gaps=hasSetbacks(plot);
    if (!margins && !occupied && gaps) {
        poly(inside,count,paper,0,.72);
        dash(7,5);
        poly(inside,count,pine,2);
        dash();
    }
    if (margins || occupied || sample) {
        poly(inside,count,0xfffdf7);
        cairo_save(pen);
        plotPath(inside,count);cairo_clip(pen);
        for (double x=bounds.x;x<right(bounds);x+=spacing) line(x,bounds.y,x,bottom(bounds),0xb8c8b8,1,.35);
        for (double y=bounds.y;y<bottom(bounds);y+=spacing) line(bounds.x,y,right(bounds),y,0xb8c8b8,1,.35);
        cairo_restore(pen);
        if (sample) drawFloorContents(proposedHome,0,true);
        else if (occupied) {
            drawFloorContents(app.plan,app.level,true);
            drawProblems(app.plan,app.level);
        }
        if (margins) {dash(8,5);poly(inside,count,pine,2.5);dash();}
    }
    if (!occupied && !sample) {
        drawSunOnPlan(app.plan,app.level);
        if (app.sitePanel && app.siteTab==SetbacksTab) drawSetbackLimit(plot,app.siteSide);
        if (!margins && gaps && plot.shape==Rectangle && (!app.sitePanel || app.siteTab==SetbacksTab))
            drawSetbackDistances(bounds,true);
    }
    Rect center=screenRect(layout(plot));
    double x=midX(center),y=midY(center);
    char n[44],value[70];
    if (margins) squareText(value,sizeof(value),buildableArea(plot),app.plan.metric);
    else {
        number(n,sizeof(n),plot.area*squareUnit(app.plan),3);
        snprintf(value,sizeof(value),"%s %s",n,areaUnit());
    }
    double size=limit(fmin(center.w*.102,center.h*.114),16,32);
    double available=fmax(30,center.w-60);
    if (!occupied && !sample && !app.anchored && center.h>85 && center.w>100) {
        const char *caption=margins ? (estimatedSetbacks(plot) ? "Estimated outline" : "Inside setbacks") :
                              parcels ? app.plan.name : "Area stays fixed";
        double offset=fmin(available,textWidth(caption,14,true))/2;
        bool sizes=parcels && plot.shape==Rectangle && center.h>=135 && center.w>=136;
        bool summary=sizes && !margins && gaps && center.h>=164;
        if (sizes) y-=summary ? 23 : 12;
        double captionY=y-fmax(21,size*.84);
        if (!margins) icon(LockIcon,x-offset-5,captionY,pine,17);
        label(caption,x+(margins ? 0 : 8),captionY,14,pine,true,.5,available);
        label(value,x,y+size*.1,size,ink,true,.5,available);
        double controls=y+size*.63+9;
        if (sizes) {
            char width[28],length[28];
            siteLength(width,sizeof(width),margins ? envelope(plot).w : plot.width);
            siteLength(length,sizeof(length),margins ? envelope(plot).h : depth(plot));
            snprintf(value,sizeof(value),"%s × %s",width,length);
            label(value,x,controls,14,pine,true,.5,available);
            controls+=20;
            if (summary) {
                char inside[36];
                squareText(inside,sizeof(inside),buildableArea(plot),app.plan.metric);
                snprintf(value,sizeof(value),"%s  %s",estimatedSetbacks(plot) ? "Inside ≈" : "Inside",inside);
                label(value,x,controls,14,ink,true,.5,center.w-20);
                controls+=21;
            }
        }
        if (center.h>=134 && center.w>=174 && !app.hand && app.drag==NoDrag && !app.activeEdge && !app.sitePanel) {
            Rect add={x-68,controls,136,36};
            bool over=contains(add,app.mouse);
            fill(add,over ? pine : paper,3,.97);
            border(add,pine,1,3);
            icon(AddIcon,x-49,midY(add),over ? paper : pine,17);
            label("Add a space",x+8,midY(add),13.5,over ? paper : pine,true,.5);
        }
    }
    drawYard(app.plan,0);
    drawTanks(app.plan);
    drawSurroundings(bounds,plot,true);
    if (app.sitePanel) return;
    int hot=landHandle(app.mouse);
    for (int i=Front;i<=Right;++i) {
        Point position=screen(gapPosition(plot,(Field)i));
        if (app.anchored || (margins && sample)) break;
        if (margins && (!app.touch || (center.w>214 && center.h>134))) {
            double distance=gapValue(plot,(Field)i);
            Point m=position;
            if (i==Front || i==Back) {
                m.x+=57;
                if (occupied) m.y+=i==Front ? 16 : -16;
            } else {
                if (occupied && !app.touch) m.x+=i==Left ? -53 : 53;
                else m.y+=41;
            }
            measure(m,distance,(Field)i);
        }
        drawEdgeHandle(position,i,hot==i || app.activeEdge==i || (app.drag!=NoDrag && app.handle==i));
    }
    if (!margins && !app.anchored) {
        if (plot.shape!=Rectangle) drawEdgeHandle(screen(cutPoint(plot,false)),CutWidth,hot==CutWidth);
        if (!app.sitePanel || app.hand) {
            if (plot.sides[BackSide]==OpenLand && !markedLand(plot,BackSide)) measure({midX(bounds),bounds.y-40},plot.width,Right);
            if (plot.sides[LeftSide]==OpenLand && !markedLand(plot,LeftSide)) measure({bounds.x-(app.touch ? 28 : 63),midY(bounds)-(app.touch ? 53 : 0)},depth(plot),Front);
        }
    }
}
