#include "planner.h"
#include "fittings.h"

static const char *settings[]={"Land","Road","Trees","House"};

void drawCompass(Rect view,const Plot &p) {
    if (app.ruler.active || app.room.id || app.walk.active || (!app.exporting && app.menu && app.menu!=HouseIdeas)) return;
    bool study=app.sitePanel && app.siteTab>=SunTab && !app.exporting;
    if (app.exporting && !p.sun.northSet) return;
    bool small=app.touch && !app.exporting;
    bool turning=app.drag==TurnNorth && !app.exporting;
    bool open=app.northOpen && !app.exporting;
    double degrees=turning ? app.northAngle : p.sun.north;
    double radius=open ? 43 : small ? 13 : 20;
    Point center={right(view)-(small ? 25 : 36),view.y+(app.exporting ? 171 : small ? 26 : 89)};
    double angle=degrees*pi/180;
    Color tint=study || open || turning ? pine : muted;
    if (open) {
        Rect panel={right(view)-163,view.y+(small ? 4. : 50.),154,202};
        card(panel,8);
        target(panel,NorthDial,-1);
        label("North",panel.x+12,panel.y+18,14,ink,true);
        button({right(panel)-35,panel.y+1,34,34},NorthDial,-1,CloseIcon,nullptr);
        center={midX(panel),panel.y+91};
        ring(center.x,center.y,51,edge,1);
        for (int i=0;i<24;++i) {
            double u=sin(i*pi/12),v=-cos(i*pi/12),start=i%6 ? 47 : 41;
            line(center.x+start*u,center.y+start*v,center.x+51*u,center.y+51*v,muted,i%6 ? 1 : 2);
        }
        line(center.x,center.y,center.x+32*sin(angle),center.y-32*cos(angle),pine,2);
        Rect field={panel.x+8,panel.y+154,76,39};
        if (app.field==TrueNorth) itemLengthField(field,TrueNorth,degrees);
        else {
            char value[32],numberText[22];
            number(numberText,sizeof(numberText),degrees,3);
            snprintf(value,sizeof(value),"%s°",numberText);
            button(field,EditField,TrueNorth,NoIcon,value,false,false,true,"Enter degrees clockwise from the top");
        }
        button({right(panel)-62,field.y,54,39},NorthDial,-1,CheckIcon,nullptr,false,true,false,"Done");
    } else if (!app.exporting) {
        circle(center.x,center.y,radius+7,paper,.96);
        ring(center.x,center.y,radius+7,edge,1);
        if (turning) {
            char angleText[16];
            snprintf(angleText,sizeof(angleText),"%.0f°",degrees);
            label(angleText,center.x,center.y+radius+17,13,pine,true,.5);
        }
    }
    label(p.sun.northSet || turning || open ? "N" : "N?",center.x+sin(angle)*radius,center.y-cos(angle)*radius,small && !open ? 9 : 11,tint,true,.5);
    cairo_save(pen);
    cairo_translate(pen,center.x,center.y);
    cairo_rotate(pen,angle);
    icon(NorthIcon,0,0,tint,open ? 45 : small ? 14 : 24);
    cairo_restore(pen);
    if (!app.exporting && !app.confirmation && app.drag==NoDrag) {
        double hitSize=open ? 55 : small ? 22 : 28;
        target({center.x-hitSize,center.y-hitSize,2*hitSize,2*hitSize},NorthDial,0,"Drag north or click to set the angle");
    }
    if (!study) return;
    SunStudy orientation=p.sun;
    orientation.north=degrees;
    SunPosition sun=sunPosition(orientation);
    if (sun.elevation>0) {
        double x=center.x+sun.towards.x*(radius+7),y=center.y+sun.towards.y*(radius+7);
        circle(x,y,4.6,0xfdb537);
        ring(x,y,4.6,0x9c5e0e,1);
    }
    if (small && view.h<180) return;
    double width=small ? 142 : 197;
    Rect key={view.x+9,view.y+(small ? 6 : 51),width,small ? 22. : 27.};
    fill(key,paper,4,.96);
    border(key,edge,1,4);
    if (sun.elevation>0) {
        circle(key.x+12,midY(key),4.5,0xffb637);
        label(small ? "Direct sun" : "Sunlit floor area",key.x+21,midY(key),small ? 10.5 : 12,ink,true);
        circle(right(key)-(small ? 46 : 56),midY(key),4.5,0x536c80);
        label("Shade",right(key)-8,midY(key),small ? 10.5 : 12,ink,true,1);
    } else label("Sun below horizon",midX(key),midY(key),small ? 10.5 : 12,ink,true,.5);
}

Side nearestSide(const Plot &p, Point point) {
    double x=point.x/p.width-.5,y=point.y/depth(p)-.5;
    return fabs(x)>fabs(y) ? (x>0 ? RightSide : LeftSide) : (y>0 ? FrontSide : BackSide);
}

static Rect strip(Rect b, Side side, double offset, double size) {
    if (side==FrontSide) return {b.x,bottom(b)+offset-size*.5,b.w,size};
    if (side==BackSide) return {b.x,b.y-offset-size*.5,b.w,size};
    if (side==LeftSide) return {b.x-offset-size*.5,b.y,size,b.h};
    return {right(b)+offset-size*.5,b.y,size,b.h};
}

void siteLength(char *out,int size,double feet) {
    if (!app.plan.metric) {lengthText(out,size,feet,false);return;}
    double value=feet*metresPerFoot;
    int decimals=round(value*1000)==10*round(value*100) ? 2 : 3;
    snprintf(out,size,"%.*f m",decimals,value);
}

void setbackLabel(char *text,int size,const Plot &plot,int side) {
    const Boundary &boundary=plot.surroundings[side];
    double gap=setback(plot,side);
    bool estimate=boundary.estimatedMinimum && fabs(boundary.plotMinimum-gap)<epsilon;
    char value[36];
    siteLength(value,sizeof(value),gap);
    snprintf(text,size,"%s%s",estimate ? "≈ " : "",gap<epsilon ? (app.plan.metric ? "0 m" : "0 ft") : value);
}

void drawSetbackDistances(Rect plot,bool land) {
    const Plot &p=app.plan.plot;
    bool small=app.touch && !app.exporting;
    Rect inside=screenRect(envelope(p));
    bool edit=!app.exporting && !app.hand && !app.menu && !app.confirmation && !app.ruler.active && app.drag==NoDrag;
    double font=small ? 11 : app.exporting ? 15 : 13;
    for (int side=0;side<4;++side) {
        const Boundary &b=p.surroundings[side];
        double gap=setback(p,side);
        bool flush=gap<epsilon;
        if (flush && !closedBoundary(p,side) && !b.estimatedMinimum) continue;
        bool vertical=side%2;
        double span=vertical ? inside.h : inside.w;
        double space=gap*app.view.scale;
        if (span<65 || (!flush && space<font+7)) continue;
        char text[48];
        setbackLabel(text,sizeof(text),p,side);
        double w=textWidth(text,font,true)+12,h=font+8;
        if (w>span-5) continue;
        double offset=flush ? -h*.68 : space*.5;
        double x=midX(inside),y=midY(inside);
        if (side==BackSide) y=plot.y+offset;
        if (side==RightSide) x=right(plot)-offset;
        if (side==FrontSide) y=bottom(plot)-offset;
        if (side==LeftSide) x=plot.x+offset;
        if (flush && !land) {
            double length=vertical ? plot.h : plot.w;
            if (length<2*w+15) continue;
            if (vertical) y=plot.y+w*.5+6;
            else x=plot.x+w*.5+6;
        } else if (land && offset<h*.5+18) {
            if (span<w+42) continue;
            if (vertical) y=inside.y+w*.5+5;
            else x=inside.x+w*.5+5;
        }
        double hitHeight=small ? 36 : h+5;
        Rect box=vertical ? Rect{x-hitHeight*.5,y-w*.5,hitHeight,w} : Rect{x-w*.5,y-hitHeight*.5,w,hitHeight};
        bool hot=edit && contains(box,app.mouse);
        Color tint=shortSetback(p,side) ? warning : flush ? 0x276294 : pine;
        cairo_save(pen);
        cairo_translate(pen,x,y);
        if (vertical) cairo_rotate(pen,-pi*.5);
        Rect tag={-w*.5,-h*.5,w,h};
        fill(tag,hot ? tint : paper,3,.97);
        if (edit) border(tag,tint,1,3);
        label(text,0,0,font,hot ? paper : tint,true,.5);
        cairo_restore(pen);
        if (edit) target(box,SelectSetback,side,"Check or change this setback");
    }
}

static void siteDimension(double x,double y,double span,bool vertical,double feet,bool estimate=false,Field field=NoField) {
    if (span<34) return;
    cairo_save(pen);
    cairo_translate(pen,x,y);
    if (vertical) {cairo_translate(pen,0,span);cairo_rotate(pen,-pi*.5);}
    line(0,0,span,0,muted,1.1);
    for (int i=0;i<2;++i) {
        double end=i*span;
        line(end,-7,end,7,muted,1);
        line(end-3,3,end+3,-3,ink,1.8);
    }
    char value[44]="≈ ";
    int start=estimate ? sizeof("≈ ")-1 : 0;
    siteLength(value+start,sizeof(value)-start,feet);
    double font=app.touch && !app.exporting ? 11.5 : 15;
    double w=fmin(span-6,textWidth(value,font,true)+10);
    bool hover=false;
    if (field) {
        double h=app.touch ? 38 : 27;
        Rect box=vertical ? Rect{x-h*.5,y+(span-w)*.5,h,w} : Rect{x+(span-w)*.5,y-h*.5,w,h};
        hover=contains(box,app.mouse);
        target(box,EditField,field,"Enter the road width");
    }
    fill({(span-w)*.5,-font*.7,w,font*1.4},hover ? pine : paper,3);
    label(value,span*.5,0,font,hover ? paper : field ? pine : ink,true,.5,w-6);
    cairo_restore(pen);
}

static void drawApproach(const Plot &plot,int side,RoadApproach approach,Color background,bool interactive) {
    SiteEdge edge=siteEdge(plot,side);
    bool forward=approach.side==(side+1)%4;
    Point a=screen(edge.at(forward ? edge.length : 0,0));
    double scale=app.view.scale;
    double length=approach.length*scale;
    double width=plot.surroundings[side].roadWidth*scale;
    Point z=screen(edge.at(forward ? edge.length+approach.length : -approach.length,-plot.surroundings[side].roadWidth));
    Rect extent={fmin(a.x,z.x),fmin(a.y,z.y),fabs(a.x-z.x),fabs(a.y-z.y)};
    if (interactive) target(extent,SelectBoundary,side,"Edit the approach width or move the road");
    cairo_save(pen);
    cairo_translate(pen,a.x,a.y);
    cairo_rotate(pen,side*pi*.5);
    if (!forward) cairo_scale(pen,-1,1);
    double change=approach.transition*scale;
    double begin=-approach.offset*scale,bend=approach.bendLength()*scale;
    double adjacent=adjacentDepth(plot,approach.side)*scale;
    if (adjacent) fill({0,-change*.5,adjacent,change*.5+.5},app.exporting ? 0xf1f4f6 : 0xe2e9ec);
    if (begin<0) fill({begin,-change*.5,-begin,change*.5},0xe7ebdd);
    cairo_move_to(pen,begin,0);
    cairo_curve_to(pen,begin+bend/3,0,begin+bend*2/3,-change*.5,begin+bend,-change*.5);
    cairo_line_to(pen,length,-change*.5);
    cairo_line_to(pen,length,-width+change*.5);
    cairo_line_to(pen,begin+bend,-width+change*.5);
    cairo_curve_to(pen,begin+bend*2/3,-width+change*.5,begin+bend/3,-width,begin,-width);
    color(background);
    cairo_fill_preserve(pen);
    color(muted);
    cairo_set_line_width(pen,1);
    cairo_stroke(pen);
    dash(18,11);line(0,-width*.5,length,-width*.5,paper,2.5);dash();
    cairo_restore(pen);
    bool vertical=side%2;
    double x=vertical ? extent.x+(width-approach.width*scale)*.5 : z.x;
    double y=vertical ? z.y : extent.y+(width-approach.width*scale)*.5;
    bool edit=interactive && side==app.siteSide && (!app.touch || app.siteTab==DimensionsTab);
    siteDimension(x,y,approach.width*scale,!vertical,approach.width,plot.surroundings[side].estimatedApproach,
                  edit ? ApproachWidth : NoField);
}

bool drawSiteDiagram(Rect area) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    double roads[4]={};
    for (int i=0;i<4;++i) if (p.sides[i]==Road) roads[i]=p.surroundings[i].roadWidth;
    RoadApproach approaches[4];
    double reach[4]={};
    for (int i=0;i<4;++i) if (roads[i]) {
        reach[i]=roads[i];
        approaches[i]=roadApproach(p,i);
        if (!app.exporting && app.drag==MoveBend && app.siteSide==i) approaches[i].offset=app.bendPosition;
        int side=approaches[i].side;
        if (side>=0) reach[side]=fmax(reach[side],approaches[i].length);
    }
    double width=p.width+reach[LeftSide]+reach[RightSide];
    double height=depth(p)+reach[BackSide]+reach[FrontSide];
    bool print=app.exporting;
    bool small=app.touch && !print;
    double scale=fmin(area.w/width,area.h/height);
    if (print) {
        double ratio=drawingUnitsPerFoot/scale;
        double step=ratio<=50 ? 5 : ratio<=100 ? 10 : ratio<=250 ? 25 : 50;
        scale=drawingUnitsPerFoot/(ceil(ratio/step)*step);
    } else {
        if (fmin(p.width,depth(p))*scale<40) return false;
        scale*=app.zoom;
        area.x+=app.offset.x;
        area.y+=app.offset.y;
    }
    app.view.scale=scale;
    app.view.origin={midX(area)+(reach[LeftSide]-width*.5)*scale,midY(area)+(reach[BackSide]-height*.5)*scale};
    Rect plot=screenRect({0,0,p.width,depth(p)});
    bool compact=small && (app.view.canvas.h<245 || fmin(plot.w,plot.h)<94);
    bool dragging=!print && app.drag==MoveRoad && app.moved;
    int selected=print ? -1 : dragging ? nearestSide(p,world(app.mouse,app.view)) : app.siteSide;
    bool interactive=!print && !app.hand && !app.menu && !app.confirmation;
    double font=compact ? 11 : small ? 12 : print ? 17 : 14;
    double gap=small ? 20 : 30;
    for (int i=0;i<4;++i) {
        int next=(i+1)%4;
        if (!roads[i] || !roads[next]) continue;
        double w=roads[i%2 ? i : next]*scale,h=roads[i%2 ? next : i]*scale;
        fill({i<2 ? right(plot) : plot.x-w,i==0 || i==3 ? plot.y-h : bottom(plot),w,h},0xd9e2e7);
    }
    fill(plot,0xe7f1e2);
    bool gaps=hasSetbacks(p);
    if (gaps) {
        Rect inside=screenRect(envelope(p));
        fill(inside,0xfafcf7);
        dash(7,4);border(inside,pine,1.6);dash();
    }
    double visibleDepth[4]={};
    for (int i=0;i<4;++i) {
        const Boundary &b=p.surroundings[i];
        bool vertical=i%2;
        double span=vertical ? plot.h : plot.w;
        double d=roads[i]*scale;
        double adjacent=adjacentDepth(p,i);
        double breadth=d ? d : compact ? 26 : small ? 38 : print ? 54 : 45;
        if (adjacent && reach[i]) breadth=adjacent*scale;
        if (d || adjacent) visibleDepth[i]=breadth/scale;
        Rect strip=i==FrontSide ? Rect{plot.x,bottom(plot),plot.w,breadth} :
                   i==BackSide ? Rect{plot.x,plot.y-breadth,plot.w,breadth} :
                   i==LeftSide ? Rect{plot.x-breadth,plot.y,breadth,plot.h} :
                                 Rect{right(plot),plot.y,breadth,plot.h};
        bool end=layoutBoundary(p,i);
        char title[64];
        if (d && span<85) snprintf(title,sizeof(title),"Road");
        else if (d) snprintf(title,sizeof(title),"%s road",sideNames[i]);
        else if (end) snprintf(title,sizeof(title),"%s",span<105 ? "Boundary" : "Layout boundary");
        else if (b.plotNumber) snprintf(title,sizeof(title),"Plot %d%s",b.plotNumber,
                                       p.sides[i]==Neighbour ? " · House" : p.sides[i]==Trees ? " · Trees" : "");
        else snprintf(title,sizeof(title),"%s",p.sides[i]==Neighbour ? "House" : p.sides[i]==Trees ? "Trees" : print ? "" : sideNames[i]);
        if (d || title[0]) {
            Color background=d ? 0xd9e2e7 : end ? 0xfff6f3 : print ? 0xf1f4f6 : 0xe2e9ec;
            bool highlight=i==selected || (interactive && !dragging && contains(strip,app.mouse));
            Color textColor=end ? 0xa33f35 : muted;
            if (highlight) {background=d ? 0xc4dfe3 : mint;textColor=pine;}
            RoadApproach approach=approaches[i];
            double bend=approach.offset*scale;
            bool fromStart=approach.side==LeftSide || approach.side==BackSide;
            if (approach.side>=0) drawApproach(p,i,approach,background,interactive && !dragging);
            Rect straight=strip;
            if (bend) {
                if (vertical) {straight.h-=bend;if (fromStart) straight.y+=bend;}
                else {straight.w-=bend;if (fromStart) straight.x+=bend;}
            }
            fill(straight,background);
            if (interactive && !dragging) target(strip,SelectBoundary,i,d ? "Drag to move the road" : "Edit this side");
            cairo_save(pen);
            cairo_translate(pen,midX(strip),midY(strip));
            bool horizontalTitle=vertical && !d && breadth>75 && adjacent;
            if (vertical && !horizontalTitle) cairo_rotate(pen,-pi*.5);
            if (d) {
                dash(18,11);line(-span*.5,0,span*.5,0,paper,2.5);dash();
                double start=-span*.5+(fromStart!=vertical ? bend : 0);
                double end=span*.5-(fromStart==vertical ? bend : 0);
                line(start,-d*.5,end,-d*.5,muted,1);
                line(start,d*.5,end,d*.5,muted,1);
            }
            if (span>34 && breadth>21) {
                double w=fmin(horizontalTitle ? breadth : span,textWidth(title,font,true)+16);
                fill({-w*.5,-10,w,20},background);
                label(title,0,0,font,textColor,true,.5,w-4);
            }
            cairo_restore(pen);
            if (adjacent && reach[i] && breadth>69 && span>87) {
                if (vertical) siteDimension(strip.x,bottom(strip)-gap*.8,breadth,false,adjacent);
                else siteDimension(strip.x+gap*.8,strip.y,breadth,true,adjacent);
            }
            if (highlight && approaches[i].side<0) border(inset(strip,1),pine,2,2);
        }
        int approach=approaches[i].side;
        bool edit=interactive && !dragging && selected==i && (!small || app.siteTab==DimensionsTab);
        if (d && vertical) siteDimension(strip.x,(approach<0 ? i==LeftSide : approach==BackSide) ? bottom(plot)+gap : plot.y-gap,d,false,roads[i],false,edit ? RoadWidth : NoField);
        if (d && !vertical) siteDimension((approach<0 ? i==FrontSide : approach==LeftSide) ? right(plot)+gap : plot.x-gap,strip.y,d,true,roads[i],false,edit ? RoadWidth : NoField);
        if (edit && approaches[i].transition && d>84 && span>78) {
            SiteEdge edge=siteEdge(p,i);
            double x=approaches[i].offset;
            if (approach==(i+1)%4) x=edge.length-x;
            Point corner=screen(edge.at(x,0));
            Point handle=screen(edge.at(x,-fmin(31,d*.25)/scale));
            Rect box={handle.x-20,handle.y-20,40,40};
            line(corner.x,corner.y,handle.x,handle.y,pine,1.4);
            circle(corner.x,corner.y,3,pine);
            drawEdgeHandle(handle,vertical ? Front : Left,contains(box,app.mouse) || app.drag==MoveBend);
            target(box,EditField,BendOffset,"Drag along the frontage or click to enter a distance from the corner");
        }
    }
    if (plan.spaces.count) {
        cairo_save(pen);
        clip(plot);
        drawFloorContents(plan,app.level,true);
        cairo_restore(pen);
    }
    border(plot,pine,2);
    for (int i=0;i<4;++i) {
        if (layoutBoundary(p,i)) {
            SiteEdge edge=siteEdge(p,i);
            Point a=screen(edge.at(-visibleDepth[(i+3)%4],0));
            Point z=screen(edge.at(edge.length+visibleDepth[(i+1)%4],0));
            line(a.x,a.y,z.x,z.y,0xc5453a,print ? 3.6 : 2.8);
        }
    }
    if (gaps && !compact && !dragging) drawSetbackDistances(plot,false);
    if (!plan.spaces.count && gaps && !compact) {
        Rect inner=screenRect(envelope(p));
        if (inner.w>82 && inner.h>68) {
            char text[86],w[32],d[32];
            double available=inner.w-13;
            double size=limit(fmin(inner.h*.14,inner.w*.14),13,26);
            double x=midX(inner),y=midY(inner);
            bool dimensions=inner.h>size*4.3 && inner.w>112;
            if (dimensions) y-=size*.50;
            label(plan.name,x,y-size*1.03,size*.76,ink,true,.5,available);
            squareText(text,sizeof(text),buildableArea(p),plan.metric);
            label(text,x,y,size,pine,true,.5,available);
            if (dimensions) {
                siteLength(w,sizeof(w),envelope(p).w);
                siteLength(d,sizeof(d),envelope(p).h);
                snprintf(text,sizeof(text),"%s × %s",w,d);
                label(text,x,y+size*.94,fmax(11,size*.60),ink,true,.5,available);
            }
            label(estimatedSetbacks(p) ? "Estimated outline" : "Inside setbacks",x,y+size*(dimensions ? 1.86 : 1.15),
                  fmax(10,size*.56),muted,false,.5,available);
        }
    }
    if (plan.spaces.count || (gaps && !compact)) {
        bool handle=interactive && selected==FrontSide && (!small || app.siteTab==DimensionsTab) &&
                    approaches[FrontSide].transition && roads[FrontSide]*scale>84 && plot.w>78;
        double offset=handle ? fmin(31,roads[FrontSide]*scale*.25)+28 : gap*.8;
        if (plot.h>53 && roads[FrontSide]*scale>2*offset)
            siteDimension(plot.x,bottom(plot)+offset,plot.w,false,p.width);
        double sideWidth=visibleDepth[LeftSide]*scale;
        if (plot.w>53 && sideWidth>2*gap) {
            double offset=sideWidth>4*gap && !closedBoundary(p,LeftSide) && !p.surroundings[LeftSide].estimatedMinimum ?
                          gap*.8 : sideWidth+gap*.7;
            siteDimension(plot.x-offset,plot.y,plot.h,true,depth(p));
        }
        return true;
    }
    if (compact) {
        if (plot.w>45 && plot.h>36) label(plan.name,midX(plot),midY(plot)-8,12,ink,true,.5,plot.w-7);
        if (plot.h>48) siteDimension(plot.x,bottom(plot)-11,plot.w,false,p.width);
        siteDimension(layoutBoundary(p,RightSide) ? right(plot)+41 : plot.x-41,plot.y,plot.h,true,depth(p));
        return true;
    }
    if (plot.w>90 && plot.h>90) {
        char total[48],amount[36];
        number(amount,sizeof(amount),p.area*squareUnit(plan),3);
        snprintf(total,sizeof(total),"%s %s",amount,areaUnit());
        double available=plot.w-(small ? 38 : 60);
        label(plan.name,midX(plot)+10,midY(plot)-(small ? 15 : 9),small ? 14 : 26,ink,true,.5,available);
        label(total,midX(plot)+10,midY(plot)+(small ? 6 : 24),small ? 13 : 19,pine,true,.5,available);
    }
    if (plot.h>53) siteDimension(plot.x,bottom(plot)-gap*.8,plot.w,false,p.width);
    if (plot.w>53) siteDimension(plot.x+gap*.8,plot.y,plot.h,true,depth(p));
    return true;
}

static void drawFlatSides(Rect bounds,const Plot &p) {
    bool shaping=app.step==Land && !app.exporting;
    for (int i=0;i<4;++i) {
        Side side=(Side)i;
        Surrounding kind=p.sides[i];
        if (kind==OpenLand && !shaping) continue;
        Rect bar=strip(bounds,side,shaping ? 34 : 22,24);
        if (!overlaps(bar,app.view.canvas)) continue;
        bool active=shaping && kind!=Road && !app.hand && !app.confirmation && !app.menu;
        bool over=active && app.drag==NoDrag && contains(bar,app.mouse);
        bool vertical=i%2;
        cairo_save(pen);
        cairo_translate(pen,midX(bar),midY(bar));
        if (vertical) cairo_rotate(pen,-pi*.5);
        double w=vertical ? bar.h : bar.w,h=vertical ? bar.w : bar.h;
        Rect r={-w*.5,-h*.5,w,h};
        fill(r,over ? pine : kind==Road ? 0xd3e0e4 : kind==Neighbour ? 0xdcd6cc : paper,3);
        if (kind==OpenLand) {dash(5,4);border(r,over ? pine : 0x9ab7a4,1.2,3);dash();}
        const char *name=kind==Road ? w>150 ? "Main door side" : "Main door" : kind==Neighbour ? "Shared wall" : "Open side";
        char text[64];
        siteLength(text,sizeof(text),vertical ? depth(p) : p.width);
        char content[90];
        if ((i==BackSide || i==LeftSide) && w>170) snprintf(content,sizeof(content),"%s  ·  %s",name,text);
        else snprintf(content,sizeof(content),"%s",name);
        label(content,0,0,12,over ? paper : kind==OpenLand ? 0x3f7a55 : 0x4d5a60,true,.5,w-8);
        cairo_restore(pen);
        if (active) target(bar,FlatWall,i,kind==Neighbour ? "Make this an open side with windows" : "Share this wall with the next flat");
    }
}

void drawSurroundings(Rect bounds, Plot p, bool land) {
    if (flat(p)) {drawFlatSides(bounds,p);return;}
    bool interactive=!app.exporting && !app.hand && !app.confirmation && (!app.menu || app.menu==HouseIdeas);
    bool drag=app.drag==MoveRoad && app.moved;
    Side to=drag ? nearestSide(p,world(app.mouse,app.view)) : p.mainRoad;
    if (drag) moveRoad(p,(Side)app.handle,to);
    for (int i=0;i<4;++i) {
        Side side=(Side)i;
        Surrounding kind=p.sides[i];
        bool shortfall=shortSetback(p,side);
        bool marked=markedLand(p,i);
        if (kind==OpenLand && !marked && !shortfall && !drag && !(interactive && app.sitePanel && app.siteTab<SunTab)) continue;
        bool vertical=i%2;
        bool compact=land && app.touch && !app.exporting && app.view.canvas.h<240;
        Rect bar=app.touch && app.menu==ComparePlan ? strip(bounds,side,19,22) : compact ? strip(bounds,side,34,24) :
            strip(bounds,side,land ? (vertical ? (app.touch ? 39 : 62) : 44) : (vertical ? 32 : 28),land ? 30 : 27);
        if (!overlaps(bar,app.view.canvas)) continue;
        bool over=interactive && !drag && contains(bar,app.mouse);
        bool selected=(drag && side==to) || (app.sitePanel && app.siteTab<SunTab && side==app.siteSide);
        bool primary=kind==Road && side==p.mainRoad;
        Color base=kind==Trees ? 0xd6e6d1 : kind==Neighbour ? 0xe7e1d9 : primary ? 0xd3e0e4 : 0xdfe5e9;
        Color textColor=primary ? 0x345865 : 0x586d78;
        if (over || selected) {base=pine;textColor=paper;}
        if (shortfall) {
            base=over || selected ? warning : 0xffe2cd;
            textColor=over || selected ? paper : 0x913711;
        }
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
        if (kind==Road || kind==Neighbour) {
            const Boundary &b=p.surroundings[side];
            char amount[25];
            lengthText(amount,sizeof(amount),kind==Road ? b.roadWidth : b.houseHeight,app.plan.metric);
            snprintf(dimension,sizeof(dimension),"  ·  %s %s",amount,kind==Road ? "wide" : "high");
        } else if (marked || side==LeftSide || side==BackSide) {
            char amount[25];
            lengthText(amount,sizeof(amount),siteEdge(p,side).length,app.plan.metric);
            snprintf(dimension,sizeof(dimension),marked && !layoutBoundary(p,i) ? "   ·   Shared edge %s" : "   /   %s",amount);
        }
        const char *name=kind==Road && primary ? "Main road" :
                         kind==Neighbour && neighbourDistance(p,side)<epsilon ? "At plot line" : settings[kind];
        char parcel[28];
        if (marked) {
            if (layoutBoundary(p,side)) name="Layout boundary";
            else {
                snprintf(parcel,sizeof(parcel),"Plot %d%s",p.surroundings[side].plotNumber,
                         kind==Neighbour ? " · House" : kind==Trees ? " · Trees" : "");
                name=parcel;
            }
        }
        if (shortfall) {
            char amount[32];
            lengthText(amount,sizeof(amount),requiredSetback(p,side),app.plan.metric,3);
            bool guide=estimatedLimit(p,side);
            if (width>306) snprintf(content,sizeof(content),"%s   ·   %s   /   %s %s",sideNames[i],name,guide ? "Guide ≈" : "Setback min",amount);
            else if (width>132) snprintf(content,sizeof(content),"%s   /   %s %s",sideNames[i],guide ? "Guide ≈" : "Min",amount);
            else snprintf(content,sizeof(content),"Check gap");
        }
        else if (width<135) snprintf(content,sizeof(content),"%s",layoutBoundary(p,i) ? "Boundary" : kind==Road ? "Road" : name);
        else if (marked) snprintf(content,sizeof(content),"%s%s",name,dimension);
        else if (width>207) snprintf(content,sizeof(content),"%s   ·   %s%s",sideNames[i],name,dimension);
        else if (width>142) snprintf(content,sizeof(content),"%s%s",settings[kind],dimension);
        else snprintf(content,sizeof(content),"%s",name);
        double title=fmin(width,textWidth(content,12,true)+24);
        fill({-title*.5,-height*.5,title,height},base,2);
        label(content,0,0,12,textColor,true,.5,fmax(1,title-10));
        cairo_restore(pen);
        if (layoutBoundary(p,i) && p.shape==Rectangle) {
            SiteEdge boundary=siteEdge(p,i);
            double gap=land ? 1.3 : 4.5;
            Point a=screen(boundary.origin),b=screen(boundary.at(boundary.length,0));
            double dx=boundary.along.y*gap,dy=-boundary.along.x*gap;
            line(a.x+dx,a.y+dy,b.x+dx,b.y+dy,0xc5453a,land ? 2.6 : 2.);
        }
        if (interactive && !drag) target(bar,SelectBoundary,i,shortfall ? "Check the setback on this side" :
                                       kind==Road ? "Click to edit, or drag the road to a different side" : "Change what is beside the plot");
    }
}

const char *siteFieldName(Field field) {
    switch (field) {
        case SiteSetback: return "My setback";
        case PlotNumber: return "Plot number";
        case RoadWidth: return "Road width";
        case ApproachWidth: return "Approach width";
        case BendOffset: return "Bend from corner";
        case AdjacentDepth: return "Depth beyond";
        case NeighbourHeight: return "House height";
        case NeighbourGap: return "Their setback";
        case PlotMinimum: return "From plot line";
        case RoadMinimum: return "From road centre";
        case HouseMinimum: return "Wall to wall";
        case TrueNorth: return "North on plan";
        case Latitude: return "Latitude";
        case StudyDay: return "Day of month";
        case SolarTime: return "Solar time";
        default: return "";
    }
}

static Rect slot(Rect row,int index,int count) {
    double w=(row.w+5)/count;
    return {row.x+index*w,row.y,w-5,row.h};
}

void setbackReport(char *text,int size,const Plot &p,Side side) {
    char current[28],required[28];
    lengthText(current,sizeof(current),setback(p,side),walkPlan().metric,3);
    lengthText(required,sizeof(required),requiredSetback(p,side),walkPlan().metric,3);
    snprintf(text,size,estimatedLimit(p,side) ? "Set %s   /   Guide ≈ %s" : "Set %s   /   Need %s",current,required);
}

void drawSetbackLimit(const Plot &p,Side side) {
    if (!shortSetback(p,side)) return;
    Point points[6];
    int count=outline(p,false,points);
    cairo_save(pen);
    for (int i=0;i<count;++i) {
        Point v=screen(points[i]);
        if (i) cairo_line_to(pen,v.x,v.y);
        else cairo_move_to(pen,v.x,v.y);
    }
    cairo_close_path(pen);
    cairo_clip(pen);
    SiteEdge edge=siteEdge(p,side);
    double start=setback(p,side),end=requiredSetback(p,side);
    const Field fields[]={Back,Right,Front,Left};
    for (int i=0;i<count;++i) {
        if (plotSide(p,i)!=fields[side]) continue;
        SiteEdge segment={points[i],edge.along,edge.length};
        double span=segment.local(points[(i+1)%count]).x;
        double from=fmin(0,span),to=fmax(0,span);
        if (p.shape==Taper) {from-=p.width;to+=p.width;}
        Point region[]={screen(segment.at(from,start)),screen(segment.at(to,start)),
                        screen(segment.at(to,end)),screen(segment.at(from,end))};
        poly(region,4,0xef6b28,0,.19);
        line(region[2].x,region[2].y,region[3].x,region[3].y,paper,3.5);
        dash(7,4);
        line(region[2].x,region[2].y,region[3].x,region[3].y,warning,2.1);
        dash();
    }
    cairo_restore(pen);
}

static void quantity(Rect row,Field field,double value,const char *title=nullptr) {
    char text[56],numberText[32];
    if (field==AdjacentDepth && !value) snprintf(text,sizeof(text),"Unknown");
    else if (field==ApproachWidth && !value) snprintf(text,sizeof(text),"Same width");
    else if ((field==PlotMinimum && walkPlan().plot.surroundings[app.siteSide].estimatedMinimum) ||
             (field==ApproachWidth && walkPlan().plot.surroundings[app.siteSide].estimatedApproach) ||
             (field==BendOffset && app.drag!=MoveBend && walkPlan().plot.surroundings[app.siteSide].estimatedBend)) {
        lengthText(numberText,sizeof(numberText),value,walkPlan().metric,3);
        snprintf(text,sizeof(text),"≈ %s",numberText);
    } else if (lengthField(field)) lengthText(text,sizeof(text),value,walkPlan().metric,3);
    else if (field==PlotNumber) {
        if (value) snprintf(text,sizeof(text),"%d",(int)value);
        else snprintf(text,sizeof(text),"None");
    }
    else if (field==StudyDay) studyDate(text,sizeof(text),(int)value);
    else if (field==SolarTime) snprintf(text,sizeof(text),"%02d:%02d",(int)value/60,(int)value%60);
    else {
        number(numberText,sizeof(numberText),fabs(value),3);
        snprintf(text,sizeof(text),"%s°%s",numberText,field==Latitude ? signbit(value) ? " S" : " N" : "");
    }
    double size=app.touch ? 39 : 30;
    double w=fmin(row.w*.64,app.touch ? 186 : 156);
    double x=right(row)-w;
    const char *name=title ? title : siteFieldName(field);
    label(name,row.x,midY(row),13,ink,false,0,x-row.x-5);
    button({x,row.y,size,row.h},AdjustSite,-field,MinusIcon,nullptr,false,false,true);
    Rect input={x+size+3,row.y,w-size*2-6,row.h};
    if (app.field==field) itemLengthField(input,field,0);
    else button(input,EditField,field,NoIcon,text,true,false,true,"Click to enter a value");
    button({right(row)-size,row.y,size,row.h},AdjustSite,field,AddIcon,nullptr,false,false,true);
}

static constexpr Side order[]={FrontSide,BackSide,LeftSide,RightSide};

void drawPlotSummary(Rect area) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    bool estimate=estimatedSetbacks(p);
    double x=area.x,y=area.y,w=area.w;
    char value[80],width[32],length[32];
    number(width,sizeof(width),p.area*squareUnit(plan),3);
    snprintf(value,sizeof(value),"%s %s",width,areaUnit());
    label("Land area",x,y,14,muted);
    label(value,x+w,y,16,ink,true,1,w-89);
    y+=25;
    if (p.shape==Rectangle) {
        siteLength(width,sizeof(width),p.width);
        siteLength(length,sizeof(length),depth(p));
        snprintf(value,sizeof(value),"%s × %s",width,length);
        label(value,x+w,y,13,muted,false,1,w);
    }
    y+=23;
    line(x,y,x+w,y,edge);
    label("SETBACKS",x,y+25,12,muted,true);
    label("Click a side to edit",x+w,y+25,12,muted,false,1);
    y+=42;
    double step=area.h<540 ? 45 : 51;
    for (Side side:order) {
        const Boundary &edgeInfo=p.surroundings[side];
        Rect row={x,y,w,step-5};
        bool over=contains(row,app.mouse);
        bool flush=closedBoundary(p,side) && setback(p,side)<epsilon;
        if (layoutBoundary(p,side)) snprintf(value,sizeof(value),"Layout boundary");
        else if (p.sides[side]==Road) {
            siteLength(width,sizeof(width),edgeInfo.roadWidth);
            snprintf(value,sizeof(value),"%s road",width);
        } else if (edgeInfo.plotNumber) snprintf(value,sizeof(value),"Plot %d%s",edgeInfo.plotNumber,flush ? " · No openings" : "");
        else snprintf(value,sizeof(value),"%s",flush ? "No openings" : settings[p.sides[side]]);
        fill(row,over ? mint : paper,4);
        border(inset(row,.5),over ? pine : edge,1,4);
        label(sideNames[side],x+10,midY(row)-8,14,ink,true);
        label(value,x+10,midY(row)+8,12,muted,false,0,w-119);
        setbackLabel(value,sizeof(value),p,side);
        Color tint=shortSetback(p,side) ? warning : flush ? 0x276294 : pine;
        label(value,x+w-29,midY(row),14,tint,true,1,92);
        icon(ChevronIcon,x+w-14,midY(row),muted,12);
        target(row,SelectSetback,side,"Change this setback and check the spacing");
        y+=step;
    }
    y+=17;
    if (hasSetbacks(p)) {
        char inside[36];
        squareText(inside,sizeof(inside),buildableArea(p),plan.metric);
        snprintf(value,sizeof(value),"%s%s",estimate ? "≈ " : "",inside);
        label("Inside setbacks",x,y,14,muted);
        label(value,x+w,y,16,pine,true,1,w-112);
        if (p.shape==Rectangle) {
            Rect inside=envelope(p);
            siteLength(width,sizeof(width),inside.w);
            siteLength(length,sizeof(length),inside.h);
            snprintf(value,sizeof(value),"%s × %s",width,length);
            label(value,x+w,y+24,13,muted,false,1,w);
        }
    } else label("No setbacks entered",x,y,14,muted);
    if (estimate) {
        label("≈  Estimated from the layout.",x,y+55,13,warning,true,0,w);
        label("Confirm with the planning authority.",x,y+74,13,muted,false,0,w);
    }
    button({x,bottom(area)-42,w,42},EditRoads,0,RoadIcon,"Roads & sun",false,false,true);
}

static void sideSelector(Rect row,const Plot &plot) {
    for (int i=0;i<4;++i) {
        Side side=order[i];
        Rect cell=slot(row,i,4);
        button(cell,SelectBoundary,side,NoIcon,sideNames[side],side==app.siteSide,false,true);
        if (shortSetback(plot,side)) circle(right(cell)-6,cell.y+6,3.5,warning);
    }
}

static void sideTypes(Rect row,const Plot &plot) {
    for (int i=0;i<4;++i) {
        Side side=order[i];
        Rect cell=slot(row,i,4);
        bool active=side==app.siteSide;
        button(cell,SelectBoundary,side,NoIcon,nullptr,active,false,true);
        label(sideNames[side],midX(cell),midY(cell)-8,13,active ? pine : ink,true,.5,cell.w-6);
        label(settings[plot.sides[side]],midX(cell),midY(cell)+9,12,plot.sides[side]==Road ? pine : muted,plot.sides[side]==Road,.5,cell.w-6);
        if (shortSetback(plot,side)) circle(right(cell)-6,cell.y+6,3.5,warning);
    }
}

static void roadSwitches(Rect row,const Plot &plot) {
    for (int i=0;i<4;++i) {
        Side side=order[i];
        Rect cell=slot(row,i,4);
        bool active=plot.sides[side]==Road;
        fill(cell,active ? pine : canvas,3);
        if (!active) border(inset(cell,.5),edge,1,3);
        icon(active ? RoadIcon : AddIcon,midX(cell),midY(cell)-9,active ? paper : muted,17);
        label(sideNames[side],midX(cell),midY(cell)+10,12.5,active ? paper : ink,true,.5,cell.w-5);
        target(cell,ToggleRoad,side,active ? "Remove this road" : "Add a road on this side");
    }
}

static void typeSelector(Rect row,const Plot &p) {
    for (int i=0;i<surroundingsCount;++i) {
        bool active=p.sides[app.siteSide]==i;
        button(slot(row,i,4),SetSurrounding,i,NoIcon,settings[i],active,active,true);
    }
}

static bool roadAccess(const Plan &plan,char *summary,int size) {
    const Plot &p=plan.plot;
    Opening entry={};
    bool access=plan.spaces.count && frontEntry(plan,entry) && p.sides[entry.side]==Road;
    bool parking=true;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!s.floor && s.kind==Parking && !hasDriveway(plan,s)) {parking=false;break;}
    }
    if (p.sides[p.mainRoad]!=Road) snprintf(summary,size,"Add a road for access.");
    else if (!plan.spaces.count) snprintf(summary,size,"Main road at %s",sideNames[p.mainRoad]);
    else if (!parking) snprintf(summary,size,"No clear driveway to a road.");
    else if (!access) snprintf(summary,size,"No clear path to an entrance.");
    else snprintf(summary,size,"Entrance at %s    ·    Main road at %s",sideNames[entry.side],sideNames[p.mainRoad]);
    return plan.spaces.count && (!access || !parking || entry.side!=p.mainRoad);
}

static void entranceControls(Rect row,const Plan &plan,bool align) {
    const Plot &p=plan.plot;
    Side side=app.siteSide;
    bool road=p.sides[side]==Road;
    bool move=!road && p.sides[p.mainRoad]==Road;
    bool main=road && p.mainRoad==side;
    bool fit=align && p.sides[p.mainRoad]==Road && plan.mode==FitToLand;
    double width=fit ? row.w-112 : row.w;
    button({row.x,row.y,width,row.h},move ? ShiftRoad : SetMainRoad,side,width<160 ? NoIcon : main ? CheckIcon : RoadIcon,
           main ? "Main road" : move ? "Move main road here" : "Use as main road",main,false,true);
    if (fit) button({right(row)-106,row.y,106,row.h},FaceStreet,0,NoIcon,"Refit to road",false,true,false,
                    "Refit rooms to face the main road. Undo restores your layout.");
}

static void floorsRow(Rect row,double height) {
    constexpr int levels[]={1,2,3,5};
    for (int i=0;i<4;++i) {
        char text[24];
        snprintf(text,sizeof(text),"%d %s",levels[i],i ? "floors" : "floor");
        button(slot(row,i,4),SetHouseFloors,levels[i],NoIcon,text,
               fabs(height-levels[i]*storeyHeight)<epsilon,false,true,"Use 10 ft per floor");
    }
}

static void sizes(Rect area,const Plan &plan,double step) {
    const Plot &p=plan.plot;
    Side side=app.siteSide;
    const Boundary &b=p.surroundings[side];
    bool street=p.sides[side]==Road;
    bool house=nearbyHouse(p,side);
    int approach=street ? approachSide(p,side) : -1;
    bool bend=approach>=0 && b.approachWidth;
    if (!app.touch && house && approach>=0) step=fmin(step,(area.h+5)/(bend ? 7 : 6));
    Rect row={area.x,area.y,area.w,step-5};
    if (p.sides[side]==OpenLand) {
        quantity(row,PlotNumber,b.plotNumber);
        row.y+=step;
        if (b.plotNumber) {
            quantity(row,AdjacentDepth,b.plotDepth,side%2 ? "Plot width" : "Plot depth");
            row.y+=step;
        }
        button(row,ToggleLayoutEdge,0,b.layoutEdge ? CheckIcon : NoIcon,"Layout boundary",b.layoutEdge,false,true);
        row.y+=step;
    }
    if (street) {
        bool end=approach>=0;
        quantity(row,RoadWidth,b.roadWidth,end ? "At plot" : "Road width");
        row.y+=step;
        if (end) {
            quantity(row,ApproachWidth,b.approachWidth,"Approach");
            row.y+=step;
            if (bend) {
                char title[32];
                snprintf(title,sizeof(title),"Bend from %s",sideNames[approach]);
                quantity(row,BendOffset,app.drag==MoveBend ? app.bendPosition : roadApproach(p,side).offset,title);
                row.y+=step;
            }
        }
        button(row,ToggleOpposite,0,b.oppositeHouse ? CheckIcon : AddIcon,"House across the road",b.oppositeHouse,false,true);
        row.y+=step;
    }
    if (house) {
        if (!street) {
            bool joined=b.houseGap<epsilon && setback(p,side)<epsilon;
            button(slot(row,0,2),JoinNeighbour,0,NoIcon,"Separate",!joined,false,true);
            button(slot(row,1,2),JoinNeighbour,1,LinkIcon,"Shared wall",joined,false,true,
                   "Set both setbacks to zero. Remove windows where the walls meet.");
            row.y+=step;
        }
        quantity(row,NeighbourGap,b.houseGap);
        row.y+=step;
        quantity(row,NeighbourHeight,b.houseHeight);
        row.y+=step;
        if (!app.touch || !street) {floorsRow(row,b.houseHeight);row.y+=step;}
    }
    if ((!app.touch || !house) && row.y+row.h<=bottom(area)+epsilon) {
        quantity(row,SiteSetback,setback(p,side));
        row.y+=step;
    }
    if (row.y+19>bottom(area)) return;
    char text[124],gap[48];
    if (house) {
        double distance=setback(p,side)+neighbourDistance(p,side);
        int count=0;
        if (distance<epsilon) {
            for (int i=0;i<plan.spaces.count;++i) {
                const Space &s=plan.spaces[i];
                if (enclosed(s) && adjoiningWall(p,s,side)) ++count;
            }
        }
        if (count) snprintf(text,sizeof(text),"%d shared %s   ·   No windows",count,count==1 ? "wall" : "walls");
        else if (distance<epsilon) snprintf(text,sizeof(text),"Walls can meet at the plot line.");
        else {
            lengthText(gap,sizeof(gap),distance,walkPlan().metric,3);
            snprintf(text,sizeof(text),"At least %s between walls",gap);
        }
    } else snprintf(text,sizeof(text),street ? bend && b.estimatedApproach && b.estimatedBend ?
                    "Approach and bend are estimates." : bend && b.estimatedApproach ? "Approach width is an estimate." :
                    bend && b.estimatedBend ? "Bend position is an estimate." : "Measure between the two plot lines." :
                    b.layoutEdge ? "The layout ends at this side." : b.plotNumber ? "No building height specified." :
                    "No building specified on this side.");
    label(text,row.x,row.y+11,12.6,muted,false,0,row.w);
}

static void spacingSummary(Rect row,const Plot &p) {
    Side side=app.siteSide;
    double required=requiredSetback(p,side);
    double gap=setback(p,side);
    bool shortfall=shortSetback(p,side);
    char text[100],value[42];
    lengthText(value,sizeof(value),required,walkPlan().metric,3);
    bool estimate=estimatedLimit(p,side);
    if (p.setbackMode==IgnoreSetbacks) snprintf(text,sizeof(text),"Setback checks off");
    else if (estimate && !shortfall && app.touch && markedLand(p,side) && p.surroundings[side].plotNumber)
        snprintf(text,sizeof(text),"Plot %d   ·   Drawing guide  ≈ %s",p.surroundings[side].plotNumber,value);
    else if (estimate) snprintf(text,sizeof(text),shortfall ? "Below guide  ≈ %s" : "Drawing guide  ≈ %s",value);
    else if (shortfall) snprintf(text,sizeof(text),"Need %s setback",value);
    else if (required>epsilon) snprintf(text,sizeof(text),"Minimum %s",value);
    else if (p.surroundings[side].plotMinimum || (p.sides[side]==Road && p.surroundings[side].roadMinimum) ||
             (nearbyHouse(p,side) && p.surroundings[side].houseMinimum)) snprintf(text,sizeof(text),"Your distances are met");
    else snprintf(text,sizeof(text),"No minimum entered");
    fill(row,shortfall ? 0xffeadc : mint,4);
    bool apply=shortfall || (p.setbackMode!=IgnoreSetbacks && estimate && gap>required+epsilon);
    label(text,row.x+8,midY(row),13,shortfall ? warning : pine,true,0,row.w-(apply ? 89 : 16));
    if (apply) button({right(row)-76,row.y,76,row.h},ApplyMinimum,0,NoIcon,"Apply",false,true,false,
                      estimate ? "Set the gap to the drawing estimate." : "Increase the setback to the specified minimum.");
}

static void spacingRows(Rect area,const Plan &plan,double step) {
    const Plot &p=plan.plot;
    Side side=app.siteSide;
    const Boundary &b=p.surroundings[side];
    Rect row={area.x,area.y,area.w,step-5};
    quantity(row,SiteSetback,setback(p,side));
    row.y+=step;
    if (!app.touch) {
        label(b.estimatedMinimum ? "ESTIMATE FROM THE LAYOUT" : "YOUR MINIMUM DISTANCES",row.x,row.y+15,11.5,muted,true);
        row.y+=33;
    }
    quantity(row,PlotMinimum,b.plotMinimum);
    row.y+=step;
    if (p.sides[side]==Road) {
        quantity(row,RoadMinimum,b.roadMinimum);
        row.y+=step;
    }
    if (nearbyHouse(p,side)) {
        quantity(row,HouseMinimum,b.houseMinimum);
        row.y+=step;
    }
    if (p.sides[side]!=Road) {
        button(row,ToggleClosedEdge,0,b.closedEdge ? CheckIcon : NoIcon,"No openings at plot line",b.closedEdge,false,true,
               "Keep walls on this boundary free of doors and windows, even if the next plot is vacant.");
        row.y+=step;
    }
    if (!app.touch || row.y+row.h<=bottom(area)+epsilon) {
        spacingSummary(row,p);
        row.y+=step;
    }
    if (row.y+21<bottom(area)) label(b.estimatedMinimum ? "Confirm the gap with the planning office." :
        "Use limits from your local authority.",row.x,row.y+12,12.5,muted,false,0,row.w);
}

static void siteViews(Rect row) {
    const char *names[]={"Plan","Floor 3D","Outside"};
    int values[]={-1,FloorCutaway,HouseExterior};
    int view=app.model ? exteriorView(app.modelView) ? 2 : 1 : 0;
    for (int i=0;i<3;++i)
        button(slot(row,i,3),ChooseSunView,values[i],NoIcon,names[i],i==view,false,true);
}

static void siteTabs(Rect row) {
    const char *titles[]={"Sides","Sizes","Spacing","Yard","Sun"};
    int n=app.touch ? 5 : 4;
    for (int i=0;i<n;++i) {
        int tab=!app.touch && i ? i+1 : i;
        bool selected=tab==app.siteTab || (tab==SunTab && app.siteTab==DirectionTab);
        Rect area=slot(row,i,n);
        button(area,SelectSiteTab,tab,tab==SunTab && !app.touch ? SunIcon : NoIcon,titles[tab],selected,false,false);
        line(area.x,bottom(area),right(area),bottom(area),selected ? pine : edge,selected ? 2 : 1);
    }
}

static void sunDiagram(Rect area,const SunStudy &study) {
    fill(area,0xf4f7f7,4);
    double radius=fmin(60,(area.h-32)*.5);
    double x=area.x+radius+17,y=midY(area);
    double angle=study.north*pi/180;
    for (int i=1;i<=3;++i) ring(x,y,radius*i/3,0xbdccce,1);
    for (int i=0;i<4;++i) {
        double dx=sin(angle+i*pi*.5),dy=-cos(angle+i*pi*.5);
        line(x,y,x+dx*radius,y+dy*radius,0xb9cacb,1);
        const char *name[]={"N","E","S","W"};
        label(name[i],x+dx*(radius+9),y+dy*(radius+9),11.5,i ? muted : pine,true,.5);
    }
    auto mark=[&](SunPosition sun) {
        double d=radius*(1-sun.elevation*2/pi);
        return Point{x+sun.towards.x*d,y+sun.towards.y*d};
    };
    SunStudy sample=study;
    Point prior={};
    for (int i=0;i<=96;++i) {
        sample.minutes=i*15;
        SunPosition sun=sunPosition(sample);
        if (sun.elevation<0) {prior={};continue;}
        Point here=mark(sun);
        if (prior.x) line(prior.x,prior.y,here.x,here.y,0xd09235,1.8);
        if (i%12==0) {
            circle(here.x,here.y,2.65,0xa16d1e);
            target({here.x-7,here.y-7,14,14},SetSolarTime,i*15%1440,"Choose this solar time");
        }
        prior=here;
    }
    SunPosition sun=sunPosition(study);
    if (sun.elevation>0) {
        Point now=mark(sun);
        line(x,y,now.x,now.y,0xab7921,1.5);
        circle(now.x,now.y,6.8,paper);
        circle(now.x,now.y,5.2,0xf1b234);
        ring(now.x,now.y,5.2,0xb07024,1.2);
    }
    double u=x+radius+23,w=right(area)-u-5;
    char text[72];
    snprintf(text,sizeof(text),"%02d:%02d",study.minutes/60,study.minutes%60);
    label(text,u,y-25,21,ink,true,0,w);
    if (sun.elevation>0) {
        snprintf(text,sizeof(text),"Bearing  %.0f°",sun.azimuth*180/pi);
        label(text,u,y+2,12.5,ink,false,0,w);
        snprintf(text,sizeof(text),"Altitude  %.1f°",sun.elevation*180/pi);
        label(text,u,y+23,12.5,muted,false,0,w);
    } else label("Below horizon",u,y+6,12.5,muted,true,0,w);
}

static void sunRows(Rect area,const Plot &p,double step) {
    const SunStudy &s=p.sun;
    Rect row={area.x,area.y,area.w,step-5};
    if (app.siteTab!=DirectionTab) {
        quantity(row,SolarTime,s.minutes);
        row.y+=step;
        const char *times[]={"8 am","Noon","3 pm","5 pm"};
        const int minutes[]={480,720,900,1020};
        for (int i=0;i<4;++i) button(slot(row,i,4),SetSolarTime,minutes[i],NoIcon,times[i],s.minutes==minutes[i],false,true);
        row.y+=step;
        quantity(row,StudyDay,s.day,"Date");
        row.y+=step;
        const int days[]={80,172,266,355};
        const char *season[]={"Mar","Jun","Sep","Dec"};
        for (int i=0;i<4;++i) button(slot(row,i,4),SetStudyDay,days[i],NoIcon,season[i],s.day==days[i],false,true);
        row.y+=step;
        if (app.touch) {
            char title[90];
            if (s.northSet) snprintf(title,sizeof(title),"North %.0f°   ·   Latitude %.2f° %s",s.north,fabs(s.latitude),signbit(s.latitude) ? "S" : "N");
            else snprintf(title,sizeof(title),"Set north and latitude");
            button(row,SelectSiteTab,DirectionTab,NorthIcon,title,false,false,true);
            return;
        }
        row.y+=7;
        line(row.x,row.y,right(row),row.y,edge);
        row.y+=9;
    }
    quantity(row,TrueNorth,s.north,s.northSet ? "North on plan" : "Set north");
    row.y+=step;
    const char *sides[]={"Back","Right","Front","Left"};
    for (int i=0;i<4;++i)
        button(slot(row,i,4),SetNorth,i*90,NoIcon,sides[i],s.northSet && s.north==i*90,false,true,"Point north towards this side");
    row.y+=step;
    quantity(row,Latitude,s.latitude);
    row.y+=step;
    bool south=signbit(s.latitude);
    button(slot(row,0,2),SetHemisphere,0,NoIcon,"North latitude",!south,false,true);
    button(slot(row,1,2),SetHemisphere,1,NoIcon,"South latitude",south,false,true);
    row.y+=step;
    if (app.touch) button(row,SelectSiteTab,SunTab,SunIcon,"Time and date",false,false,true);
    else if (row.y+30<bottom(area)) {
        label(s.northSet ? "North turns clockwise from the top." : "Preview assumes north is at the top.",row.x,row.y+8,12.3,muted,false,0,row.w);
        label("12:00 is solar noon. Clock time can differ.",row.x,row.y+27,12.3,muted,false,0,row.w);
    }
}

static void spacingDrawing(Rect r,const Plan &plan) {
    const Plot &p=plan.plot;
    Side side=app.siteSide;
    const Boundary &b=p.surroundings[side];
    bool street=p.sides[side]==Road;
    bool house=nearbyHouse(p,side);
    double road=street ? b.roadWidth : 0;
    double outside=house ? neighbourDistance(p,side) : road;
    double gap=setback(p,side);
    double home=storeyHeight*plan.floors;
    double height=fmax(home,house ? b.houseHeight : 0);
    double scale=fmin((r.w-24)/(gap+outside+18),(r.h-57)/height);
    double y=bottom(r)-26,x=midX(r)+(gap-outside)*scale*.5;
    double left=x-gap*scale,end=x+outside*scale;
    double width=fmin(54,(r.w-(gap+outside)*scale)*.5-10);
    fill(r,0xf3f7f7,4);
    fill({r.x+9,y,r.w-18,4},0x8aa98f);
    if (street) {
        fill({x,y,road*scale,5},0x667d84);
        dash(3,3);line(x+road*scale*.5,r.y+26,x+road*scale*.5,y+5,muted,1);dash();
    }
    auto building=[&](double start,double feet,Color material,Color trim) {
        double top=y-feet*scale;
        fill({start,top,width,y-top},material);
        line(start,top,start+width,top,trim,2);
        double step=storeyHeight*scale;
        if (step>=6) for (double split=y-step;split>top+2;split-=step)
            line(start,split,start+width,split,trim,1,.65);
    };
    building(left-width,home,0x8fc5c5,0x2b767a);
    if (house) building(end,b.houseHeight,0xd3c8ba,0x988778);
    line(x,r.y+27,x,y+7,pine,1.6);
    char measure[42],text[84];
    lengthText(measure,sizeof(measure),gap+outside,walkPlan().metric,3);
    snprintf(text,sizeof(text),"%s   ·   %s",house ? "Gap at setback" : street ? "To far road edge" : "To plot line",measure);
    label(text,midX(r),r.y+13,12.5,ink,true,.5,r.w-8);
    if (end-left>3) {
        line(left,y-7,end,y-7,ink,1.3);
        line(left,y-12,left,y-2,ink,1.3);
        line(end,y-12,end,y-2,ink,1.3);
    }
    if (shortSetback(p,side)) {
        double need=fmax(r.x+7,x-requiredSetback(p,side)*scale);
        fill({need,y-5,left-need,10},0xd56633);
        dash(4,3);line(need,r.y+27,need,y+6,warning,1.7);dash();
    }
    label("Plot line",limit(x,r.x+31,right(r)-31),y+17,11,pine,true,.5);
}

static void yardRows(Rect area,const Plan &plan,double step) {
    const Boundary &b=plan.plot.surroundings[app.siteSide];
    Rect row={area.x,area.y,area.w,step-5};
    const char *surfaces[]={"Original","Concrete","Garden"};
    const char *edges[]={"Open","Wall","Wall + gate"};
    const char *positions[]={"No tank","Start","Centre","End"};
    bool full=area.h>=step*4+120;
    if (full) {
        label("Ground finish",row.x,row.y+9,13,ink,true);
        row.y+=24;
    }
    for (int i=0;i<3;++i)
        button(slot(row,i,3),SetYardSurface,i,NoIcon,surfaces[i],b.surface==i,false,true);
    row.y+=step;
    if (full) {
        label("Boundary",row.x,row.y+10,13,ink,true);
        row.y+=24;
    }
    for (int i=0;i<3;++i)
        button(slot(row,i,3),SetFence,i,NoIcon,edges[i],b.fence==i,false,true);
    row.y+=step;
    if (full) {
        label("Underground tank   ·   1.8 × 1.2 m",row.x,row.y+10,13,ink,true,0,row.w);
        row.y+=24;
    }
    for (int i=0;i<4;++i)
        button(slot(row,i,4),SetTank,i,NoIcon,positions[i],b.tankPosition==i,false,true);
    row.y+=step;
    char text[110];
    snprintf(text,sizeof(text),"Overhang   %d mm",b.overhangMM);
    label(text,row.x,midY(row),13,ink,true,0,row.w-98);
    button({right(row)-92,row.y,43,row.h},AdjustOverhang,-150,MinusIcon,nullptr);
    button({right(row)-44,row.y,44,row.h},AdjustOverhang,150,AddIcon,nullptr);
    if (!full) return;
    row.y+=step;
    YardLayout yard;
    yardLayout(plan,app.siteSide,yard);
    const char *help=b.tankPosition && !yard.tank.w ? "The tank needs more space." :
        b.overhangMM && !yard.shades.count ? "No ground wall on this setback line." :
        b.fence && setback(plan.plot,app.siteSide)<mm(150) ? "Built where no room stands on the line." :
        "Keep entry and driveway openings clear.";
    label(help,row.x,row.y+11,12.5,pine,false,0,row.w);
    label("Check local permission before building.",row.x,row.y+32,12.5,warning,true,0,row.w);
}

void drawSiteTools(Rect panel,const Plan &plan) {
    const Plot &p=plan.plot;
    Side side=app.siteSide;
    int rows=6;
    if (nearbyHouse(p,side)) {
        if (app.siteTab==SetbacksTab) ++rows;
        if (app.siteTab==DimensionsTab && approachSide(p,side)>=0) rows+=p.surroundings[side].approachWidth ? 2 : 1;
    }
    double step=fmin(48,(panel.h+5)/rows);
    Rect row={panel.x,panel.y,panel.w,step-5};
    siteTabs(row);
    row.y+=step;
    if (app.siteTab>=SunTab) {
        sunRows({row.x,row.y,row.w,bottom(panel)-row.y},p,step);
        return;
    }
    if (app.siteTab==SidesTab) {
        sideTypes(row,p);
        row.y+=step;
        typeSelector(row,p);
        row.y+=step;
        char info[112];
        bool align=roadAccess(plan,info,sizeof(info));
        entranceControls(row,plan,align);
        row.y+=step;
        char action[80];
        snprintf(action,sizeof(action),"%s   ·   %s   /   Edit sizes",sideNames[side],settings[p.sides[side]]);
        button(row,SelectSiteTab,DimensionsTab,RulerIcon,action,false,false,true);
        row.y+=step;
        label(info,midX(row),row.y+14,13,align || p.sides[p.mainRoad]!=Road ? warning : muted,false,.5,row.w);
        return;
    }
    sideSelector(row,p);
    row.y+=step;
    Rect area={row.x,row.y,row.w,bottom(panel)-row.y};
    if (app.siteTab==YardTab) yardRows(area,plan,step);
    else if (app.siteTab==DimensionsTab) sizes(area,plan,step);
    else spacingRows(area,plan,step);
}

void drawSitePanel(Rect panel,const Plan &plan) {
    fill(panel,paper);
    line(right(panel)-.5,panel.y,right(panel)-.5,bottom(panel),edge);
    double x=panel.x+15,w=panel.w-30,y=panel.y+11;
    bool compact=panel.h<685;
    double step=compact ? 37 : 42;
    label("Roads & sunlight",x,y+15,17,ink,true,0,w-38);
    button({x+w-30,y,30,30},EditRoads,0,CloseIcon,nullptr);
    y+=36;
    siteTabs({x,y,w,33});
    y+=46;
    const Plot &p=plan.plot;
    double last=bottom(panel)-56;
    if (app.siteTab==SunTab) {
        sunDiagram({x,y,w,compact ? 102. : 144.},p.sun);
        y+=compact ? 113 : 158;
        sunRows({x,y,w,last-y},p,step);
    } else if (app.siteTab==YardTab) {
        sideSelector({x,y,w,37},p);y+=50;
        yardRows({x,y,w,last-y},plan,step);
    } else if (app.siteTab==SetbacksTab) {
        sideSelector({x,y,w,34},p);y+=45;
        double size=compact ? 113 : 164;
        spacingDrawing({x,y,w,size},plan);
        y+=size+12;
        spacingRows({x,y,w,last-y},plan,step);
    } else {
        label("ROADS",x,y+6,11.5,muted,true);
        label("Tap to add or remove",x+w,y+6,12,muted,false,1);
        y+=22;
        roadSwitches({x,y,w,compact ? 44. : 50.},p);
        y+=compact ? 58 : 71;
        label("EDIT A SIDE",x,y+6,11.5,muted,true);
        if (shortSetback(p,app.siteSide))
            label("Check spacing",x+w,y+6,12,warning,true,1);
        y+=19;
        sideSelector({x,y,w,step-5},p);y+=step;
        typeSelector({x,y,w,step-5},p);y+=step;
        char info[112];
        bool align=roadAccess(plan,info,sizeof(info));
        entranceControls({x,y,w,step-5},plan,align);y+=step;
        label(info,x,y+10,12.3,align || p.sides[p.mainRoad]!=Road ? warning : muted,false,0,w);
        y+=compact ? 28 : 39;
        line(x,y,x+w,y,edge);
        y+=compact ? 9 : 15;
        sizes({x,y,w,last-y-5},plan,step);
    }
    siteViews({x,last+4,w,38});
}

void drawTanks(const Plan &plan) {
    for (int side=0;side<4;++side) {
        if (!plan.plot.surroundings[side].tankPosition) continue;
        YardLayout yard;
        yardLayout(plan,side,yard);
        if (!yard.tank.w) continue;
        SiteEdge edge=siteEdge(plan.plot,side);
        const Rect r=yard.tank;
        Point corners[]={screen(edge.at(r.x,r.y)),screen(edge.at(right(r),r.y)),screen(edge.at(right(r),bottom(r))),screen(edge.at(r.x,bottom(r)))};
        poly(corners,4,0xd6edf1);
        dash(4,3);poly(corners,4,0x35718a,1.4);dash();
        Point c=screen(edge.at(midX(r),midY(r)));
        label("TANK",c.x,c.y,11,0x22596c,true,.5,app.view.scale*r.h-2);
    }
}

void drawYard(const Plan &plan,int level) {
    for (int side=0;side<4;++side) {
        const Boundary &b=plan.plot.surroundings[side];
        if (!b.surface && !b.fence && !b.tankPosition && !b.overhangMM) continue;
        YardLayout yard;
        yardLayout(plan,side,yard);
        SiteEdge edge=siteEdge(plan.plot,side);
        auto point=[&](double x,double y) {return screen(edge.at(x,y));};
        auto mark=[&](Rect r,Color colour,double stroke=0,double alpha=1) {
            Point p[]={point(r.x,r.y),point(right(r),r.y),point(right(r),bottom(r)),point(r.x,bottom(r))};
            poly(p,4,colour,stroke,alpha);
        };
        if (!level) {
            if (yard.strip.w) {
                bool planted=b.surface==PlantedGarden;
                mark(yard.strip,planted ? 0xa8c58c : 0xd6d5cb);
                int count=(int)limit(yard.strip.w/2.5,1,30);
                for (int i=0;i<count;++i) {
                    double x=yard.strip.x+yard.strip.w*(i+.5)/count;
                    if (planted) {
                        if (yard.tank.w && x>=yard.tank.x && x<=right(yard.tank)) continue;
                        Point c=point(x,midY(yard.strip));
                        drawSiteTree(c.x,c.y,fmin(yard.strip.h*.28,1.03)*app.view.scale,i%3);
                    } else if (i) {
                        x-=yard.strip.w*.5/count;
                        Point a=point(x,0),z=point(x,yard.strip.h);
                        line(a.x,a.y,z.x,z.y,0xbabcb8,.8);
                    }
                }
            }
            for (int i=0;i<yard.walls.count;++i) mark(yard.walls[i],0x374a4c);
            if (b.fence==EntryGate) for (int i=0;i<yard.gates.count;++i) {
                Rect r=yard.gates[i];
                Point a=point(r.x,midY(r)),z=point(right(r),midY(r));
                dash(4,3);line(a.x,a.y,z.x,z.y,0x965f32,2);dash();
            }
        }
        for (int i=0;i<yard.shades.count && level<=1;++i) {
            mark(yard.shades[i],0xad8050,0,.24);
            dash(5,2);mark(yard.shades[i],0x946237,1);dash();
        }
    }
}
