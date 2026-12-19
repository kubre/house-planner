#include "planner.h"

static const char *sideNames[]={"Back","Right","Front","Left"};
static const char *settings[]={"Open","Road","Trees","House"};

Side nearestSide(Plot p, Point point) {
    double x=point.x/p.width-.5,y=point.y/depth(p)-.5;
    return fabs(x)>fabs(y) ? (x>0 ? RightSide : LeftSide) : (y>0 ? FrontSide : BackSide);
}

static Rect strip(Rect b, Side side, double offset, double size) {
    if (side==FrontSide) return {b.x,bottom(b)+offset-size*.5,b.w,size};
    if (side==BackSide) return {b.x,b.y-offset-size*.5,b.w,size};
    if (side==LeftSide) return {b.x-offset-size*.5,b.y,size,b.h};
    return {right(b)+offset-size*.5,b.y,size,b.h};
}

void drawSurroundings(Rect bounds, Plot p, bool land) {
    bool interactive=!app.exporting && !app.hand && !app.confirmation && (!app.menu || app.menu==HouseIdeas);
    bool drag=app.drag==MoveRoad && app.moved;
    Side to=drag ? nearestSide(p,world(app.mouse,app.view)) : p.mainRoad;
    if (drag) moveRoad(p,(Side)app.handle,to);
    for (int i=0;i<4;++i) {
        Side side=(Side)i;
        Surrounding kind=p.sides[i];
        if (kind==OpenLand && !drag && !(interactive && app.sitePanel)) continue;
        bool vertical=i%2;
        Rect bar=strip(bounds,side,land ? (vertical ? (app.touch ? 39 : 62) : 44) : (vertical ? 32 : 28),land ? 30 : 27);
        if (!overlaps(bar,app.view.canvas)) continue;
        bool over=interactive && !drag && contains(bar,app.mouse);
        bool selected=(drag && side==to) || (app.sitePanel && side==app.siteSide);
        bool primary=kind==Road && side==p.mainRoad;
        Color base=kind==Trees ? 0xd6e6d1 : kind==Neighbour ? 0xe7e1d9 : primary ? 0xd3e0e4 : 0xdfe5e9;
        Color textColor=primary ? 0x345865 : 0x586d78;
        if (over || selected) {base=pine;textColor=paper;}
        cairo_save(pen);
        cairo_translate(pen,midX(bar),midY(bar));
        if (vertical) cairo_rotate(pen,-pi*.5);
        double width=vertical ? bar.h : bar.w,height=vertical ? bar.w : bar.h;
        fill({-width*.5,-height*.5,width,height},base,2,kind==OpenLand && !selected && !over ? .66 : 1);
        if (kind==Road) {
            dash(12,9);line(-width*.5+6,0,width*.5-6,0,paper,1.7,.88);dash();
        } else if (kind==Trees) {
            for (double x=-width*.5+14;x<width*.5-6;x+=22) {
                circle(x,1,8,0x8aaa77);circle(x-1,-1,6,0xa4c190);
            }
        } else if (kind==Neighbour) {
            for (double x=-width*.5+15;x<width*.5-10;x+=35) icon(HomeIcon,x,0,0xb8afa4,16);
        }
        char content[90],dimension[44]={};
        if (side==LeftSide || side==BackSide) {
            char amount[25];
            number(amount,sizeof(amount),(vertical ? depth(p) : p.width)*unit(app.plan),2);
            snprintf(dimension,sizeof(dimension),"   /   %s %s",amount,lengthUnit());
        }
        const char *name=kind==Road && primary ? "Main road" : settings[kind];
        if (width>207) snprintf(content,sizeof(content),"%s   ·   %s%s",sideNames[i],name,dimension);
        else snprintf(content,sizeof(content),"%s%s",settings[kind],dimension);
        double title=fmin(width,textWidth(content,12,true)+24);
        fill({-title*.5,-height*.5,title,height},base,2);
        label(content,0,0,12,textColor,true,.5,fmax(1,title-10));
        cairo_restore(pen);
        if (interactive && !drag) target(bar,SelectBoundary,i,kind==Road ? "Click to edit, or drag the road to a different side" : "Change what is beside the plot");
    }
}

void drawSitePanel(Rect panel, const Plan &plan) {
    fill(panel,paper);
    line(right(panel)-.5,panel.y,right(panel)-.5,bottom(panel),edge);
    double x=panel.x+15,y=panel.y+26,w=panel.w-30;
    label("Roads & surroundings",x,y,17,ink,true,0,w-36);
    button({x+w-30,y-15,30,30},EditRoads,0,CloseIcon,nullptr);
    Plot p=plan.plot;
    int roads=0;
    for (Surrounding kind:p.sides) roads+=kind==Road;
    char text[80];
    if (roads) snprintf(text,sizeof(text),"%d road%s   ·   Main road at %s",roads,roads>1 ? "s" : "",sideNames[p.mainRoad]);
    else snprintf(text,sizeof(text),"Choose a road to reach the house.");
    label(text,x,y+29,13,roads ? muted : warning,false,0,w);
    bool compact=panel.h<690;
    y+=compact ? 52 : 64;
    Rect site={x+45,y+39,w-90,compact ? 87. : 120.};
    fill(site,0xe9f1e2,2);
    border(site,0x8ca596,1,2);
    double scale=fmin((site.w-14)/p.width,(site.h-10)/depth(p));
    Point center={midX(site),midY(site)};
    Point origin={center.x-p.width*scale*.5,center.y-depth(p)*scale*.5};
    Point points[6];
    int n=outline(p,false,points);
    for (int i=0;i<n;++i) points[i]={points[i].x*scale+origin.x,points[i].y*scale+origin.y};
    poly(points,n,paper);
    poly(points,n,0x728b7c,1.3);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor) continue;
        Rect r=s.bounds;
        Rect room={origin.x+r.x*scale,origin.y+r.y*scale,r.w*scale,r.h*scale};
        fill(room,types[s.kind].fill);
        border(room,0x495d5e,1);
    }
    if (!plan.spaces.count) icon(HomeIcon,center.x,center.y,pine,28);
    for (int i=0;i<4;++i) {
        Side side=(Side)i;
        Rect r=strip(site,side,i%2 ? 24 : 21,i%2 ? 39 : 34);
        bool street=p.sides[i]==Road;
        fill(r,street ? pine : contains(r,app.mouse) ? mint : canvas,3);
        if (side==app.siteSide) border(inset(r,-2),pine,1.3,4);
        cairo_save(pen);
        cairo_translate(pen,midX(r),midY(r));
        if (i%2) cairo_rotate(pen,-pi/2);
        Color c=street ? paper : ink;
        icon(street ? RoadIcon : AddIcon,-23,0,c,16);
        label(sideNames[i],7,0,13,c,true,.5);
        cairo_restore(pen);
        target(r,ToggleRoad,i);
    }
    y=bottom(site)+(compact ? 60 : 66);
    label("Tap an edge above to toggle a road.",x,y,12.5,muted,false,0,w);
    y+=compact ? 23 : 32;
    line(x,y,x+w,y,edge);
    y+=21;
    label("EDIT A SIDE",x,y,11.5,muted,true);
    y+=15;
    double col=(w+4)*.25;
    const Side sides[]={FrontSide,BackSide,LeftSide,RightSide};
    for (int i=0;i<4;++i) {
        Side side=sides[i];
        button({x+i*col,y,col-4,34},SelectBoundary,side,NoIcon,sideNames[side],app.siteSide==side,false,true);
    }
    y+=compact ? 42 : 48;
    Surrounding setting=p.sides[app.siteSide];
    const Icon symbols[]={MarginIcon,RoadIcon,LandIcon,HomeIcon};
    for (int i=0;i<surroundingsCount;++i) {
        double half=(w+6)*.5;
        button({x+(i%2)*half,y+(i/2)*40,half-6,36},SetSurrounding,i,symbols[i],settings[i],setting==i,false,true);
    }
    y+=86;
    bool primary=p.mainRoad==app.siteSide && setting==Road;
    if (primary) {
        icon(CheckIcon,x+14,y+18,pine,17);
        label("Main road",x+30,y+18,13,pine,true);
    } else button({x,y,w,36},setting==Road || !roads ? SetMainRoad : ShiftRoad,app.siteSide,
                  RoadIcon,setting==Road || !roads ? "Use as main road" : "Move main road here",false,false,true);
    y+=53;
    Opening door={};
    bool entry=plan.spaces.count && frontEntry(plan,door);
    bool parking=true;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!s.floor && s.kind==Parking && !hasDriveway(plan,s)) parking=false;
    }
    if (!plan.spaces.count) snprintf(text,sizeof(text),"You can also drag a road on the plan.");
    else if (!parking) snprintf(text,sizeof(text),"No clear drive to a road.");
    else if (!entry) snprintf(text,sizeof(text),"No direct path to an entrance.");
    else snprintf(text,sizeof(text),"Entrance   /   %s",sideNames[door.side]);
    bool align=plan.spaces.count && (!entry || !parking || door.side!=p.mainRoad);
    label(text,x,y,13,align ? warning : muted,false,0,w);
    bool canFit=align && roads && plan.mode==FitToLand;
    if (canFit) button({x,bottom(panel)-52,w-81,38},FaceStreet,0,RotateIcon,"Refit to road",false,false,true,
                       "Rearrange rooms to face the main road. Undo returns to this layout.");
    button({canFit ? x+w-75 : x,bottom(panel)-52,canFit ? 75 : w,38},EditRoads,0,CheckIcon,"Done",false,true);
}
