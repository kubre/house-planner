#include "planner.h"
#include "fittings.h"

static void dimension(double x, double y, double length, bool vertical, double value) {
    cairo_save(pen);
    cairo_translate(pen,x,y);
    if (vertical) { cairo_translate(pen,0,length); cairo_rotate(pen,-pi/2); }
    Color c=0x697c74;
    line(0,0,length,0,c,1);
    for (int i=0;i<2;++i) {
        double a=i*length;
        line(a,-6,a,18,c,1);
        line(a-3,3,a+3,-3,c,1.4);
    }
    char text[40];
    lengthText(text,sizeof(text),value,app.plan.metric);
    double w=textWidth(text,13,true)+18;
    fill({length/2-w/2,-12,w,24},canvas,6);
    label(text,length/2,0,13,ink,true,.5);
    cairo_restore(pen);
    if (!app.exporting && (!app.menu || app.menu==HouseIdeas) && !app.hand && !app.anchored && app.placing==kindCount)
        target(vertical ? Rect{x-13,y+length/2-w/2,26,w} : Rect{x+length/2-w/2,y-13,w,26},
               SelectEdge,vertical ? Depth : Width);
}

static void setback(double x, double y, double value, Field field, double scale) {
    if (value*scale<16) return;
    bool vertical=field==Left || field==Right;
    if (app.menu==HouseIdeas && app.trialLand) {
        Point handle=screen(gapPosition(proposedHome.plot,field));
        if (fabs(vertical ? handle.x-x : handle.y-y)<33) {
            if (vertical && proposedHome.plot.shape==Taper) return;
            if (vertical) y+=56;
            else x+=56;
            if (!onPlot(proposedHome.plot,world({x,y},app.view),false)) return;
        }
    }
    char text[38];
    lengthText(text,sizeof(text),value,app.plan.metric);
    cairo_save(pen);
    cairo_translate(pen,x,y);
    if (vertical) cairo_rotate(pen,-pi/2);
    double width=textWidth(text,11.5,true)+12;
    bool balcony=app.balconyRoom && app.balconyRoom==app.selected && !app.menu && !app.exporting;
    int side=field==Front ? FrontSide : field==Back ? BackSide : field==Left ? LeftSide : RightSide;
    bool active=balcony && side==app.balconySide;
    fill({-width*.5,-9,width,18},active ? pine : 0xf7f7ef,4,.9);
    label(text,0,0,11.5,active ? paper : balcony ? pine : muted,true,.5);
    cairo_restore(pen);
    if (balcony) {
        target(vertical ? Rect{x-17,y-width/2,34,width} : Rect{x-width/2,y-17,width,34},BalconySide,side);
        return;
    }
    if (!app.exporting && app.menu==HouseIdeas && app.trialLand && !app.hand && !app.anchored && app.placing==kindCount)
        target(vertical ? Rect{x-10,y-width/2,20,width} : Rect{x-width/2,y-10,width,20},
               SelectEdge,field);
}

static void hatch(Rect area,double spacing,double weight,Color c,double opacity) {
    if (app.exporting) {
        for (double x=area.x-area.h;x<right(area);x+=spacing) line(x,bottom(area),x+area.h,area.y,c,weight,opacity);
        return;
    }
    static cairo_surface_t *tile;
    static double drawnWeight;
    static Color drawnColor;
    double scale=1,unused=0;
    cairo_user_to_device_distance(pen,&scale,&unused);
    int size=(int)fmax(4,round(spacing*scale));
    if (!tile || cairo_image_surface_get_width(tile)!=size || drawnWeight!=weight*scale || drawnColor!=c) {
        if (tile) cairo_surface_destroy(tile);
        tile=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,size,size);
        drawnWeight=weight*scale;
        drawnColor=c;
        cairo_t *previous=pen;
        pen=cairo_create(tile);
        for (int i=-1;i<=2;++i) line((i-1)*size,size,i*size,0,c,drawnWeight,opacity);
        cairo_destroy(pen);
        pen=previous;
    }
    double x=area.x-area.h,y=bottom(area);
    cairo_user_to_device(pen,&x,&y);
    cairo_save(pen);
    cairo_identity_matrix(pen);
    cairo_set_source_surface(pen,tile,round(x),round(y));
    cairo_pattern_set_extend(cairo_get_source(pen),CAIRO_EXTEND_REPEAT);
    cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_NEAREST);
    cairo_paint(pen);
    cairo_restore(pen);
}

static bool drawPlot(Rect bounds, const Plan &plan, int level, const Plan *contents=nullptr) {
    const Plot &p=plan.plot;
    double scale=app.view.scale;
    Point plot[6],inner[6];
    int count=outline(p,false,plot);
    outline(p,true,inner);
    for (int i=0;i<count;++i) {plot[i]=screen(plot[i]);inner[i]=screen(inner[i]);}
    cairo_save(pen);
    cairo_translate(pen,1,4);poly(plot,count,ink,0,.08);
    cairo_restore(pen);
    bool garden=app.furniture && level==0 && plan.spaces.count;
    bool pictured=false;
    if (contents && !level) pictured=drawFloorPicture(*contents,level);
    if (!pictured) {
    poly(plot,count,garden ? 0xd5e6c6 : 0xe8edde);
    cairo_save(pen);
    cairo_move_to(pen,plot[0].x,plot[0].y);
    for (int i=1;i<count;++i) cairo_line_to(pen,plot[i].x,plot[i].y);
    cairo_close_path(pen); cairo_clip(pen);
    double spacing=garden ? limit(scale*1.9,16,45) : 8;
    hatch(bounds,spacing,garden ? spacing*.35 : .73,garden ? 0xf1f5d5 : 0x94ac8e,garden ? .24 : .34);
    if (garden && !p.surroundings[BackSide].surface && !p.surroundings[BackSide].tankPosition && p.shape==Rectangle && p.back>=3 && p.width>=8 && p.sides[BackSide]!=Road) {
        double radius=fmin(2.9,p.back*.42);
        drawSiteTree(bounds.x+(radius+1)*scale,bounds.y+(radius+.35)*scale,radius*scale,1);
        if (p.width>=15)
            drawSiteTree(right(bounds)-(radius+.8)*scale,bounds.y+(radius+.43)*scale,radius*scale*.82,0);
    }
    cairo_restore(pen);
    poly(inner,count,0xfffdf7);
    drawYard(plan,level);
    if (contents && level) pictured=drawFloorPicture(*contents,level);
    }
    if (app.grid && !app.exporting && !pictured) {
        cairo_save(pen);
        cairo_move_to(pen,inner[0].x,inner[0].y);
        for (int i=1;i<count;++i) cairo_line_to(pen,inner[i].x,inner[i].y);
        cairo_close_path(pen); cairo_clip(pen);
        double step=(app.plan.metric ? .5/metresPerFoot : 2)*scale;
        while (step<10) step*=2;
        for (double x=inner[0].x;x<right(bounds);x+=step) line(x,bounds.y,x,bottom(bounds),0xe4e7df,.8);
        for (double y=inner[0].y;y<bottom(bounds);y+=step) line(bounds.x,y,right(bounds),y,0xe4e7df,.8);
        cairo_restore(pen);
    }
    poly(plot,count,0x476656,1.6);
    if (flat(p)) poly(plot,count,graphite,3);
    else {dash(6,5);poly(inner,count,0x52926f,1.6);dash();}
    if (!app.exporting && (!app.menu || app.menu==HouseIdeas) && (app.drag==NoDrag || app.drag==SetGap)) {
        Field selected=app.drag==SetGap ? (Field)app.handle : app.activeEdge;
        if (!selected) {
            Target over=hit(app.mouse);
            if (over.action==SelectEdge) selected=(Field)over.value;
        }
        if (selected>=Front && selected<=Right) {
            for (int i=0;i<count;++i) {
                if (plotSide(p,i)!=selected) continue;
                int j=(i+1)%count;
                Point strip[]={plot[i],plot[j],inner[j],inner[i]};
                poly(strip,4,pine,0,.16);
                line(plot[i].x,plot[i].y,plot[j].x,plot[j].y,pine,3);
            }
        }
    }
    if (!(flat(p) && app.step==Land) && (!app.sitePanel || app.exporting || app.hand) && (!app.ruler.active || (app.ruler.room<0 && !app.ruler.tape && !app.ruler.door.width))) {
        if (p.sides[BackSide]==OpenLand && !markedLand(p,BackSide) && !shortSetback(p,BackSide)) dimension(bounds.x,bounds.y-27,bounds.w,false,p.width);
        if (p.sides[LeftSide]==OpenLand && !markedLand(p,LeftSide) && !shortSetback(p,LeftSide)) dimension(bounds.x-29,bounds.y,bounds.h,true,depth(p));
    }
    drawSurroundings(bounds,p,false);
    return pictured;
}

static bool clearLabel(const Plan &plan,int level,int side,double at,double &offset) {
    const Plot &p=plan.plot;
    double scale=app.view.scale,half=35/scale,middle=setback(p,side)*.5,length=side%2 ? depth(p) : p.width;
    Span tank={};
    if (!level && p.surroundings[side].tankPosition) {
        YardLayout yard;
        yardLayout(plan,side,yard);
        if (yard.tank.w) {
            SiteEdge edge=siteEdge(p,side);
            Point a=edge.at(yard.tank.x,yard.tank.y),b=edge.at(right(yard.tank),yard.tank.y);
            tank={side%2 ? fmin(a.y,b.y) : fmin(a.x,b.x),side%2 ? fmax(a.y,b.y) : fmax(a.x,b.x)};
        }
    }
    auto taken=[&](double position,double &from,double &to) {
        from=tank.start;to=tank.end;
        if (to>from && position+half>from && position-half<to) return true;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=level) continue;
            Rect r=s.bounds;
            double near=side==BackSide ? r.y : side==RightSide ? p.width-right(r) : side==FrontSide ? depth(p)-bottom(r) : r.x;
            from=side%2 ? r.y : r.x;to=side%2 ? bottom(r) : right(r);
            if (near<middle+10/scale && position+half>from && position-half<to) return true;
        }
        return false;
    };
    double from,to,best=length;
    bool found=!taken(at,from,to);
    offset=0;
    if (found) return true;
    for (int direction=-1;direction<=1;direction+=2) {
        double position=at;
        for (int i=0;i<=plan.spaces.count && taken(position,from,to);++i)
            position=direction>0 ? to+half+6/scale : from-half-6/scale;
        if (position-half<-14/scale || position+half>length+14/scale || taken(position,from,to) || fabs(position-at)>=best) continue;
        best=fabs(position-at);
        offset=position-at;
        found=true;
    }
    return found;
}

static void setbackLabels(Rect bounds, const Plan &plan, int level) {
    const Plot &p=plan.plot;
    double scale=app.view.scale;
    bool cut=p.shape==Corner;
    double cutX=cut ? bounds.w*p.cutWidth*(p.corner&1 ? .5 : -.5) : 0;
    double cutY=cut ? bounds.h*p.cutDepth*(p.corner&2 ? -.5 : .5) : 0;
    double shift;
    auto clear=[&](int side,double offset) {
        double middle=(side%2 ? depth(p) : p.width)*.5+offset/scale;
        bool found=clearLabel(plan,level,side,middle,shift);
        shift=offset+shift*scale;
        return found;
    };
    if (clear(BackSide,p.corner&2 ? 0 : cutX)) setback(midX(bounds)+shift,bounds.y+p.back*scale*.5,p.back,Back,scale);
    if (clear(FrontSide,p.corner&2 ? cutX : 0)) setback(midX(bounds)+shift,bottom(bounds)-p.front*scale*.5,p.front,Front,scale);
    double offset=p.shape==Taper ? bounds.w*p.cutWidth*.25 : 0;
    if (clear(LeftSide,p.corner&1 ? cutY : 0)) setback(bounds.x+offset+p.left*scale*.5,midY(bounds)+shift,p.left,Left,scale);
    if (clear(RightSide,p.corner&1 ? 0 : cutY)) setback(right(bounds)-offset-p.right*scale*.5,midY(bounds)+shift,p.right,Right,scale);
}

static void connection(const Plan &plan,const Space &a,const Space &b,DoorChoice choice) {
    if (!enclosed(a) && !enclosed(b)) return;
    Opening door=opening(plan,a,b,choice);
    if (door.width>0 && door.type==NoPartition) return;
    if (door.width>0) {
        Point c=screen(door.center);
        double width=door.width*app.view.scale;
        double weight=fmax(2,mm(plan.appearance.partitionMM)*app.view.scale)+1;
        cairo_save(pen);
        cairo_translate(pen,c.x,c.y);
        if (door.vertical) cairo_rotate(pen,pi/2);
        cairo_set_line_cap(pen,CAIRO_LINE_CAP_BUTT);
        line(-width/2,0,width/2,0,0xfffaf1,weight+1);
        for (int side=-1;side<=1;side+=2) {
            double x=side*width/2;
            line(x,-weight*.7,x,weight*.7,0x455d53,1.7);
        }
        bool enclosed=a.kind==Bedroom || b.kind==Bedroom || a.kind==Bath || b.kind==Bath || a.kind==Office || b.kind==Office;
        if (door.type==Archway) {
            double rise=fmin(width*.22,12.);
            cairo_move_to(pen,-width*.5,0);
            cairo_curve_to(pen,-width*.44,-rise,width*.44,-rise,width*.5,0);
            color(0x796c56);cairo_set_line_width(pen,1.45);cairo_stroke(pen);
        } else if (door.type==PocketDoor) {
            for (int j=-1;j<=1;j+=2) {
                line(j*width*.5,0,j*width*.78,0,0xd0a675,2.9);
                line(j*width*.5,-weight*.6,j*width*.5,weight*.6,0x7d5034,2.3);
            }
        } else if (door.type==WoodFrame && enclosed) {
            line(-width*.49,-weight*.16,width*.06,-weight*.16,0xa27854,1.4);
            line(-width*.06,weight*.16,width*.49,weight*.16,0xa27854,1.4);
        }
        cairo_restore(pen);
    } else if (!app.exporting && app.menu!=ComparePlan && (app.selected==a.id || app.selected==b.id)) {
        Rect first=screenRect(a.bounds),second=screenRect(b.bounds);
        dash(5,5);
        line(midX(first),midY(first),midX(second),midY(second),pine,2);
        dash();
    }
}

static void spaceLabel(const Plan &plan,const Space &s,bool selected=false) {
    Rect r=screenRect(s.bounds);
    if (r.w<28 || r.h<20) return;
    double y=midY(r);
    if (app.furniture) {
        double fraction=.5;
        if (s.kind==Hall) fraction=.79;
        else if (s.kind==Parking) fraction=.87;
        else if (s.kind==Bedroom || s.kind==Dining || s.kind==Office) fraction=.72;
        else if (s.kind==Kitchen || s.kind==Bath || s.kind==Utility) fraction=.64;
        int turns=roomTurn(s);
        if (turns==2) fraction=1-fraction;
        if (turns%2) fraction=s.kind==Parking ? .87 : .5;
        y=r.y+fraction*r.h;
    }
    double size=limit(app.view.scale*1.05,11.5,14);
    char areaText[64],value[26];
    bool twoLines=r.h>51 && r.w>58;
    bool details=app.menu==PlanDetails && app.detailsSection==RoomDetails;
    bool study=twoLines && !app.exporting && app.menu!=PlanDetails && app.sitePanel && app.siteTab>=SunTab;
    double direct=study ? sunlitFloor(s) : -1;
    const char *problem=direct<0 ? furnitureWarning(plan,s) : nullptr;
    if (direct>=0) {
        double amount=direct*squareUnit(app.plan);
        if (direct<.01) snprintf(areaText,sizeof(areaText),"Shade");
        else {
            if (amount<.05) snprintf(value,sizeof(value),"<0.1");
            else number(value,sizeof(value),amount,1);
            snprintf(areaText,sizeof(areaText),"%s %s sun",value,areaUnit());
        }
    }
    else if (problem) snprintf(areaText,sizeof(areaText),"%s",problem);
    else {
        Rect measured=details && app.detailsInside ? clearInside(plan,s) : selected ? roomMeasurement(s) : s.bounds;
        if (app.showSizes && !details) {
            sizeText(areaText,sizeof(areaText),measured.w,measured.h);
        } else {
            squareText(areaText,sizeof(areaText),area(measured),app.plan.metric);
        }
    }
    if (!selected && !details && !study && !app.exporting && !problem && !app.showSizes) twoLines=false;
    const char *name=spaceName(s);
    char reference[88];
    if (app.exporting==Document) {
        snprintf(reference,sizeof(reference),"%02d  %s",s.id,name);
        name=reference;
        if (textWidth(name,size,true)>1.42*r.w) {
            snprintf(reference,sizeof(reference),"%02d",s.id);
            twoLines=false;
        }
    }
    double nameWidth=textWidth(name,size,true);
    bool lit=direct>=.01;
    bool cramped=!app.exporting && (r.w-14)*size<8.5*nameWidth && (r.h-14)*size>=8.5*nameWidth;
    if (nameWidth+10>r.w && (nameWidth+18<r.h || cramped)) {
        double length=fmin(nameWidth,r.h-14);
        y=limit(y,r.y+length/2+(cramped ? 7 : 9),bottom(r)-length/2-(cramped ? 7 : 9));
        cairo_save(pen);
        cairo_translate(pen,midX(r),y);
        cairo_rotate(pen,-pi/2);
        fill({-length/2-7,-10,length+14,20},0xfffffc,1,.92);
        label(name,0,0,size,ink,true,.5,length);
        cairo_restore(pen);
        return;
    }
    double width=fmin(r.w-6, fmax(nameWidth,twoLines ? textWidth(areaText,12) : 0)+18);
    if (!app.exporting && (width-8)*size<8.5*nameWidth) return;
    double h=twoLines ? 35 : 20;
    y=limit(y,r.y+h/2+3,bottom(r)-h/2-3);
    fill({midX(r)-width/2,y-h/2,width,h},lit ? 0xfff2cf : 0xfffffc,lit ? 4 : 1,.92);
    label(name,midX(r),y-(twoLines ? 7.5 : 0),size,ink,true,.5,width-8);
    if (twoLines) label(areaText,midX(r),y+8,12,problem ? warning : lit ? 0x83490c : 0x47535c,lit,.5,width-7);
}

static void openBelowLabel(const Plan &plan,int level) {
    Rect site=layout(plan.plot);
    double left=right(site),top=bottom(site),last=site.x,base=site.y;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        left=fmin(left,s.bounds.x);top=fmin(top,s.bounds.y);
        last=fmax(last,right(s.bounds));base=fmax(base,bottom(s.bounds));
    }
    if (last<=left) return;
    Rect sides[]={{site.x,site.y,site.w,top-site.y},{site.x,base,site.w,bottom(site)-base},
                  {site.x,top,left-site.x,base-top},{last,top,right(site)-last,base-top}};
    for (int i=0;i<4;++i) {
        Rect shown=screenRect(sides[i]);
        if (shown.w<96 || shown.h<26) continue;
        Point middle={midX(sides[i]),midY(sides[i])};
        bool roof=false;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &below=plan.spaces[j];
            if (below.floor==level-1 && enclosed(below) && contains(below.bounds,middle)) roof=true;
        }
        label(roof ? "Roof below" : "Open below",midX(shown),midY(shown),12.5,muted,false,.5,shown.w-10);
    }
}

void drawShower(const Space &room,const RoomWall *walls,double scale,bool edit) {
    if (scale<3) return;
    for (int side=0;side<4;++side) {
        if (!walls[side].shower) continue;
        double x=walls[side].shower;
        ShowerType type=room.decor.shower;
        Color hardware=hardwareColor(room.decor.metal,room.decor.palette);
        Rect start=turnBounds(room.bounds,{x,walls[side].depth,0,0},side);
        Point mount=screen({start.x,start.y});
        cairo_save(pen);
        cairo_translate(pen,mount.x,mount.y);
        cairo_rotate(pen,side*pi*.5);
        cairo_scale(pen,scale,scale);
        if (type!=HandShower) {
            line(0,0,0,1.22,hardware,.08);
            if (type==RoundShower) {
                circle(0,1.22,.41,paper);
                ring(0,1.22,.41,hardware,.061);
            } else {
                fill({-.55,.67,1.1,1.1},paper,.045);
                border({-.55,.67,1.1,1.1},hardware,.055,.045);
            }
            if (scale>7) for (int i=-1;i<=1;++i) for (int j=-1;j<=1;++j)
                circle(.19*i,1.22+.19*j,.032,hardware);
        }
        if (type==HandShower || type==DualShower) {
            double rail=type==DualShower ? -.58 : 0;
            line(rail,0,rail,.52,hardware,.079);
            circle(rail,.52,.22,paper);
            ring(rail,.52,.22,hardware,.061);
        }
        cairo_restore(pen);
        if (edit && walls[side].wetRoom) {
            Rect r=turnBounds(room.bounds,{x-.59,walls[side].depth,1.18,type==HandShower ? .85 : 1.77},side);
            Rect control=screenRect(r);
            if (contains(app.view.canvas,{midX(control),midY(control)}))
                target(control,RoomCategory,EquipmentTab,"Choose a shower head");
        }
        return;
    }
}

void openingHandles(Point first,Point last) {
    double span=hypot(last.x-first.x,last.y-first.y);
    if (span<12) return;
    double extension=fmax(0,((app.touch ? 36 : 22)-span)*.5);
    double hitSize=fmin(app.touch ? 16 : 9,(span+extension*2)*.29);
    double size=app.touch ? 6 : 5;
    for (int i=0;i<2;++i) {
        Point p=i ? last : first;
        if (!contains(app.view.canvas,p)) continue;
        int end=i ? 1 : -1;
        if (extension) {
            Point edge=p;
            p.x+=end*(last.x-first.x)*extension/span;
            p.y+=end*(last.y-first.y)*extension/span;
            line(edge.x,edge.y,p.x,p.y,pine,2);
        }
        bool dragging=app.drag==MoveOpening && app.opening.edge==end;
        bool hover=!app.touch && hypot(app.mouse.x-p.x,app.mouse.y-p.y)<hitSize;
        circle(p.x,p.y,size+1,graphite,.59);
        circle(p.x,p.y,size,dragging || hover ? highlight : paper);
        ring(p.x,p.y,size-.6,pine,1.9);
        target({p.x-hitSize,p.y-hitSize,2*hitSize,2*hitSize},OpeningHandle,end,"Drag this end to change the width");
    }
}

static void openingTarget(Rect area,int room,int side,bool door) {
    double extra=fmin(app.touch ? 12 : 7,app.view.scale*1.25);
    Rect rect=area.w>area.h ? Rect{area.x-1,area.y-extra,area.w+2,2*extra} : Rect{area.x-extra,area.y-1,2*extra,area.h+2};
    Rect canvas=app.view.canvas;
    double x=fmax(rect.x,canvas.x),y=fmax(rect.y,canvas.y);
    rect={x,y,fmin(right(rect),right(canvas))-x,fmin(bottom(rect),bottom(canvas))-y};
    if (rect.w<=0 || rect.h<=0) return;
    target(rect,door ? PickEntrance : PickWindow,room*4+side,door ? "Edit entrance door" : "Edit window");
    if (app.room.flat && !app.room.wallRoom && app.room.id==room && app.room.windowSide==side && app.room.entrance==door)
        openingHandles({area.x,area.y},{right(area),bottom(area)});
}

void entranceTarget(Opening door,double scale,int room) {
    Point p=screen(door.center);
    double w=door.width*scale;
    openingTarget(door.vertical ? Rect{p.x,p.y-w*.5,0,w} : Rect{p.x-w*.5,p.y,w,0},room,door.side,true);
}

void drawWindowMarks(Rect bounds,double scale,const RoomWall *walls,int selected,int room) {
    for (int i=0;i<4;++i) {
        const WindowOpening &window=walls[i].window;
        double thickness=fmax(1,walls[i].depth*scale);
        double length=(i%2 ? bounds.h : bounds.w)*scale;
        Rect origin=turnBounds(bounds,{},i);
        Point p=screen({origin.x,origin.y});
        double x=window.start*scale,w=window.width*scale;
        bool active=i==selected;
        cairo_save(pen);
        cairo_translate(pen,p.x,p.y);
        cairo_rotate(pen,i*pi*.5);
        cairo_set_line_cap(pen,CAIRO_LINE_CAP_BUTT);
        double from=0;
        for (int j=0;j<=walls[i].doors.count;++j) {
            double to=j<walls[i].doors.count ? walls[i].doors[j].start : length/scale;
            wallSections(walls[i],from,to,[&](double a,double b,double depth) {
                double d=fmax(1,depth*scale);
                double overlap=depth==walls[i].partitionDepth ? .5 : 0;
                line(a*scale,(d-overlap)*.5,b*scale,(d-overlap)*.5,active ? pine : 0x394a46,d+overlap);
            });
            if (j<walls[i].doors.count) from=fmax(from,walls[i].doors[j].end);
        }
        cairo_translate(pen,0,thickness*.5);
        if (walls[i].adjoining && !flat(app.plan.plot)) {
            double y=-thickness*.5-3.5;
            line(0,y,length,y,0xf6dfb7,7);
            for (double t=0;t<length-6;t+=6) line(t,y+3,t+6,y-3,0x976f41,1.3);
            line(0,y-3.5,length,y-3.5,0x926942,1.1);
        }
        if (w>1) {
            double offset=thickness*.37;
            bool picked=active && !app.room.entrance;
            Color stroke=picked ? pine : 0x456d78;
            line(x,0,x+w,0,picked ? highlight : 0xe5f4f8,thickness+.85);
            for (int j=-1;j<=1;j+=2) line(x,j*offset,x+w,j*offset,stroke,1);
            for (int j=0;j<=window.panes;++j) {
                double at=x+w*j/window.panes;
                line(at,-offset,at,offset,stroke,1.3);
            }
        }
        cairo_restore(pen);
        if (room && w>1) {
            openingTarget(screenRect(turnBounds(bounds,{window.start,walls[i].depth*.5,window.width,0},i)),room,i,false);
        } else if ((window.width || active) && app.room.id && !app.ruler.active && !app.exporting && app.room.flat) {
            double start=selected>=0 ? 0 : window.start;
            double span=selected>=0 ? length/scale : window.width;
            Rect segment=screenRect(turnBounds(bounds,{start,0,span,0},i));
            target(inset(segment,app.touch ? -10 : -6),WindowSide,i);
        }
    }
}

void drawFloorContents(const Plan &plan, int level, bool preview, bool pictured) {
    double scale=app.view.scale;
    Opening entry={};
    int entrance=level==0 ? frontEntry(plan,entry) : 0;
    bool hasEntry=entrance!=0;
    Rect path=hasEntry ? screenRect(entryPath(plan.plot,entry)) : Rect{};
    double footpath=entry.vertical ? path.w : path.h;
    if (level==0 && !pictured) {
        for (int i=0;i<plan.spaces.count;++i) {
            Side side;
            Rect drive=screenRect(driveway(plan,plan.spaces[i],&side));
            if (drive.h<1 || drive.w<1 || !overlaps(drive,app.view.canvas)) continue;
            fill(drive,0xdedfd7);
            double span=side%2 ? drive.h : drive.w;
            double step=limit(2*scale,7,fmax(7,span*.5));
            for (double x=step*.5;x<span;x+=step) {
                if (side%2) line(drive.x,drive.y+x,right(drive),drive.y+x,0xc5c9be,.95);
                else line(drive.x+x,drive.y,drive.x+x,bottom(drive),0xc5c9be,.95);
            }
            border(drive,0x9caa9b,1);
        }
    }
    if (footpath>0 && !pictured) {
        fill(path,0xd4d5c6);
        int stones=(int)limit(footpath/fmax(12,scale*1.5),1,22);
        double step=footpath/stones;
        for (int i=0;i<stones;++i) {
            Rect stone=entry.vertical ? Rect{path.x+i*step,path.y,step*.9,path.h} :
                                       Rect{path.x,path.y+i*step,path.w,step*.9};
            fill(stone,0xf3eee1,1);
        }
    }
    if (level==0 && !pictured) drawTanks(plan);
    if (!preview && !app.exporting && app.below && level>0) {
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=level-1) continue;
            Rect r=screenRect(s.bounds);
            fill(r,types[s.kind].ink,0,.11);
            dash(5,4);border(r,types[s.kind].ink,1.5,0,.6);dash();
            label(spaceName(s),midX(r),midY(r),12,muted,false,.5,r.w-5);
        }
    }
    if (!app.exporting && app.drag==Move && app.moved && !app.blocked) {
        int index=findSpace(app.before,preview ? app.ideaSelected : app.selected);
        if (index>=0) {
            Rect source=screenRect(app.before.spaces[index].bounds);
            fill(source,pine,0,.06);
            dash(6,5);border(source,pine,1.6);dash();
        }
    }
    Records<int> visible;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        Rect r=screenRect(s.bounds);
        if (!overlaps(r,app.view.canvas)) continue;
        visible.append()=i;
        if (pictured) {
            if (s.kind==Stairs) drawStairArrow(plan,s,r,scale);
            continue;
        }
        fill(r,types[s.kind].fill);
        if (s.kind==Cutout) {
            cairo_save(pen);
            clip(r);
            hatch(r,9,1.2,0x8d999f,.7);
            cairo_restore(pen);
            continue;
        }
        Rect walk[2];
        if (s.id==entrance && s.kind==Garden && gardenWalk(plan,s,entry,walk)) {
            for (int j=0;j<2;++j) {
                Rect path=screenRect(walk[j]);
                fill(path,0xf1ead8);
                double length=j ? path.h : path.w;
                int count=(int)limit(round(length/(1.46*scale)),1,64);
                for (int k=1;k<count;++k) {
                    double d=length*k/count;
                    if (j) line(path.x,path.y+d,right(path),path.y+d,0xc2bca9);
                    else line(path.x+d,path.y,path.x+d,bottom(path),0xc2bca9);
                }
            }
        }
        if (app.furniture || s.kind==Stairs) drawContents(plan,s,r,scale);
    }
    for (int i=0;i<visible.count;++i) {
        const Space &s=plan.spaces[visible[i]];
        Rect r=screenRect(s.bounds);
        if (enclosed(s)) continue;
        if (s.wallFree) dash(5,4);
        border(r,0x6c8173,1.6);
        if (s.wallFree) dash();
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level+1 || s.kind!=Balcony) continue;
        bool covered=false,captioned=true;
        Rect caption={s.bounds.x,bottom(s.bounds),s.bounds.w,22/scale};
        for (int j=0;j<visible.count;++j) {
            const Space &below=plan.spaces[visible[j]];
            if (enclosed(below) && overlaps(below.bounds,s.bounds)) covered=true;
            if (overlaps(below.bounds,caption)) captioned=false;
        }
        if (covered) continue;
        Rect r=screenRect(s.bounds);
        dash(9,5);
        border(r,0x40554b,1.4);
        dash();
        if (captioned && r.w>92) label("Balcony above",r.x+3,bottom(r)+13,11,0x40554b,false,0,r.w);
    }
    if (!preview) drawRoofSelection();
    if (!app.ruler.active && !app.exporting && (!preview || (app.menu==HouseIdeas && !app.homeSample.action))) {
        int id=preview ? app.ideaSelected : app.selected;
        for (int i=0;i<visible.count;++i) {
            const Space &s=plan.spaces[visible[i]];
            if (s.id==id || s.id==app.linkSource) border(screenRect(s.bounds),pine,3.3);
        }
    }
    bool editOpenings=!app.exporting && !app.sitePanel && !app.ruler.active && !app.model && !app.hand &&
        !app.confirmation && !app.linkSource && !app.swapSource && !app.dividing && !app.drawing && app.placing==kindCount &&
        !app.floorSample.action && !app.anchored && !app.activeEdge && !app.trialLand &&
        (preview ? app.menu==HouseIdeas && app.ideaValid && !app.ideaSwap && !app.floorOptions && !app.homeSample.action :
                   !app.menu && app.step==Rooms);
    for (int i=0;i<visible.count;++i) {
        const Space &s=plan.spaces[visible[i]];
        if (!enclosed(s)) continue;
        RoomWall walls[4];
        bool shower=!pictured && app.furniture && s.kind==Bath && scale>=3;
        roomWalls(plan,s,s.id==entrance ? &entry : nullptr,walls,true);
        if (shower) drawShower(s,walls,scale,false);
        drawWindowMarks(s.bounds,scale,walls,-1,editOpenings ? s.id : 0);
        if (editOpenings && s.id==entrance) entranceTarget(entry,scale,s.id);
    }
    for (int i=0;i<plan.links.count;++i) {
        Link l=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,l.a)], &b=plan.spaces[findSpace(plan,l.b)];
        if (a.floor==level && b.floor==level) connection(plan,a,b,l.door);
    }
    if (hasEntry) {
        Point p=screen(entry.center);
        cairo_save(pen);
        cairo_translate(pen,p.x,p.y);
        cairo_rotate(pen,(entry.side-FrontSide)*pi*.5);
        p={};
        double width=entry.width*scale;
        double weight=fmax(2,mm(plan.appearance.exteriorMM)*scale)+1;
        cairo_set_line_cap(pen,CAIRO_LINE_CAP_BUTT);
        line(p.x-width*.47,p.y,p.x+width*.47,p.y,0xfff7e5,weight);
        for (int side=-1;side<=1;side+=2)
            line(p.x+width*.5*side,p.y-weight*.67,p.x+width*.5*side,p.y+weight*.67,0x604f3d,1.8);
        if (width>17 && footpath>26) {
            line(p.x,p.y+19,p.x,p.y+7,pine,1.9);
            line(p.x,p.y+7,p.x-4,p.y+11,pine,1.9);
            line(p.x,p.y+7,p.x+4,p.y+11,pine,1.9);
        }
        cairo_restore(pen);
    }
    if (level+1<plan.floors) {
        ColumnLayout layout;
        supportColumns(plan,layout);
        for (int i=0;i<layout.columns.count;++i) {
            const SupportColumn &column=layout.columns[i];
            if (level>=column.top) continue;
            fill(screenRect(column.bounds),0x213e45);
        }
    }
    if (app.ruler.active) return;
    if (level>0 && !(app.below && !preview)) openBelowLabel(plan,level);
    drawSunOnPlan(plan,level);
    if (!app.exporting && app.sitePanel && app.siteTab==SetbacksTab)
        drawSetbackLimit(plan.plot,app.siteSide);
    else if (!app.exporting && app.menu==CheckPlan && app.concern>=0 && app.review.concerns[app.concern].problem==ShortSetback)
        drawSetbackLimit(plan.plot,app.review.concerns[app.concern].side);
    for (int i=0;i<visible.count;++i) {
        const Space &s=plan.spaces[visible[i]];
        Rect r=screenRect(s.bounds);
        if (app.exporting || (preview && (app.menu!=HouseIdeas || app.homeSample.action))) {
            if (!app.exporting && !app.menu && !app.hand && app.drag==NoDrag &&
                contains(r,app.mouse) && !landHandle(app.mouse)) border(inset(r,2),pine,2);
            spaceLabel(plan,s);
            continue;
        }
        if (s.id==(preview ? app.ideaSelected : app.selected) || s.id==app.linkSource) {
            if (!preview && !app.linkSource && !app.swapSource) {
                for (int j=0;j<9;++j) {
                    if (j==4 || (r.w<38 && j%3==1) || (r.h<38 && j/3==1)) continue;
                    Rect handle={r.x+(j%3)*r.w*.5-4,r.y+(j/3)*r.h*.5-4,8,8};
                    fill(handle,paper,2); border(handle,pine,1.8,2);
                }
            }
        } else if (!preview && s.id==app.lastAdded) border(inset(r,1),pine,2.7);
        else if (contains(r,app.mouse) && (preview || !app.hand) && app.drag==NoDrag && !app.confirmation && app.placing==kindCount) border(inset(r,2),pine,2);
        if (s.kind==Terrace && !preview && app.furniture && s.decor.count && roofShown() && s.id!=app.selected) continue;
        if (app.drag!=ScalePerson) spaceLabel(plan,s,s.id==(preview ? app.ideaSelected : app.selected));
    }
    if (app.exporting || (preview && app.menu!=HouseIdeas)) return;
    if (app.drag==Move && app.dropTarget) {
        int index=findSpace(plan,app.dropTarget);
        if (index<0) return;
        const Space &other=plan.spaces[index];
        Rect r=screenRect(other.bounds);
        fill(r,pine,0,.18);
        border(r,pine,3);
        char caption[96];
        snprintf(caption,sizeof(caption),"Swap with %s",spaceName(other));
        double width=fmin(192,textWidth(caption,13,true)+26);
        fill({midX(r)-width*.5,midY(r)-18,width,36},pine,8);
        label(caption,midX(r),midY(r),13,paper,true,.5,width-12);
        return;
    }
    if (app.drag==Resize && app.moved && !app.blocked) {
        int index=findSpace(plan,preview ? app.ideaSelected : app.selected);
        if (index<0) return;
        if (boundaryConflict(plan,plan.spaces[index]).type) return;
        Rect r=plan.spaces[index].bounds;
        char size[96];
        sizeText(size,sizeof(size),r.w,r.h);
        double x=limit(app.mouse.x,app.view.canvas.x+74,right(app.view.canvas)-74);
        double y=limit(app.mouse.y+34,app.view.canvas.y+100,bottom(app.view.canvas)-44);
        fill({x-70,y-17,140,34},pine,8);
        label(size,x,y,13,paper,true,.5,130);
    }
    if ((!preview && (app.hasPreview || (app.moved && app.drag==Place))) ||
        (app.moved && app.blocked && (app.drag==Move || app.drag==Resize))) {
        Rect g=screenRect(app.ghost);
        Color c=app.blocked && !app.refit ? warning : pine;
        Kind placing=app.drag==FromPalette ? (Kind)app.handle : app.placing;
        if (!app.blocked && placing!=kindCount) {
            fill(g,types[placing].fill);
            if (app.furniture) drawContents(placing,g,app.view.scale,0);
        }
        fill(g,c,0,.17);border(g,c,2.5);
        if (app.blocked) {drawConflict(plan,app.conflict);return;}
        char value[64];
        sizeText(value,sizeof(value),app.ghost.w,app.ghost.h);
        fill({midX(g)-67,midY(g)-13,134,26},c,5);
        label(value,midX(g),midY(g),12,paper,true,.5,126);
    }
}

void drawComparisonFloor(const Plan &plan, int level, Rect frame, double scale) {
    View original=app.view;
    app.view={frame,scale,{midX(frame)+9-plan.plot.width*scale*.5,midY(frame)-depth(plan.plot)*scale*.5}};
    Rect bounds=screenRect({0,0,plan.plot.width,depth(plan.plot)});
    cairo_save(pen);
    clip(frame,10);
    drawPlot(bounds,plan,level);
    drawFloorContents(plan,level,true);
    cairo_restore(pen);
    app.view=original;
}

bool showGroundChoices() {
    return app.step!=Rooms && !flat(app.plan.plot) && !app.plan.spaces.count && !app.exporting && !app.sitePanel && app.menu!=HouseIdeas;
}

double planCenterY(Rect canvas) {
    if (app.touch && !app.exporting) return midY(canvas);
    return midY(canvas)-(showGroundChoices() ? 29 : 1);
}

static void draftingGrid(Rect r, const Plan &plan) {
    double interval=plan.metric ? 1 : 5;
    double scale=app.view.scale/unit(plan);
    if (scale<=0 || !isfinite(scale)) return;
    while (interval*scale<44) interval*=2;
    while (interval*scale>132) interval*=.5;
    double step=interval*scale;
    for (int i=0;i<2;++i) {
        double d=i ? step : step*.2;
        for (double x=r.x+fmod(app.view.origin.x-r.x,d);x<right(r);x+=d) {
            cairo_move_to(pen,floor(x)+.5,r.y);cairo_line_to(pen,floor(x)+.5,bottom(r));
        }
        for (double y=r.y+fmod(app.view.origin.y-r.y,d);y<bottom(r);y+=d) {
            cairo_move_to(pen,r.x,floor(y)+.5);cairo_line_to(pen,right(r),floor(y)+.5);
        }
        color(i ? 0xd9e1e6 : 0xe9eef1);
        cairo_set_line_width(pen,1);
        cairo_stroke(pen);
    }
    if (r.w<720) return;
    double x=r.x+20,y=bottom(r)-(showGroundChoices() ? 110 : 64);
    if (screen({0,0}).x<x+step+47) return;
    char amount[32],value[48];
    number(amount,sizeof(amount),interval,3);
    snprintf(value,sizeof(value),"%s %s",amount,lengthUnit());
    label(value,x,y-14,11,muted,true);
    for (int i=0;i<5;++i) {
        Rect mark={x+i*step*.2,y-4,step*.2,4};
        fill(mark,i%2 ? paper : muted);border(mark,muted,.8);
    }
}

void drawMeasurePlan(const Plan &plan,int level) {
    Rect canvas=app.view.canvas;
    cairo_save(pen);
    clip(canvas);
    draftingGrid(canvas,plan);
    drawPlot(screenRect({0,0,plan.plot.width,depth(plan.plot)}),plan,level);
    drawFloorContents(plan,level,app.menu==HouseIdeas);
    cairo_restore(pen);
}

static void doorHandle(const Plan &plan) {
    int index=linkIndex(plan,app.wall.first,app.wall.second);
    if (index<0) return;
    const Link &link=plan.links[index];
    Opening door=opening(plan,plan.spaces[findSpace(plan,link.a)],plan.spaces[findSpace(plan,link.b)],link.door);
    if (!door.width) return;
    Point a=screen(app.wall.start),b=screen(app.wall.end),p=screen(door.center);
    line(a.x,a.y,b.x,b.y,pine,4,.8);
    if (door.type==NoPartition) return;
    double radius=app.touch ? 15 : 12;
    double extent=door.width*app.view.scale*.5;
    cairo_save(pen);
    cairo_translate(pen,p.x,p.y);
    if (door.vertical) cairo_rotate(pen,pi*.5);
    line(-extent,0,extent,0,paper,8);
    line(-extent,0,extent,0,highlight,4);
    circle(0,0,radius,pine);
    ring(0,0,radius,paper,1.75);
    for (int k=-1;k<=1;k+=2) {
        line(k*2,0,k*7,0,paper,1.7);
        for (int j=-1;j<=1;j+=2) line(k*4,3*j,k*7,0,paper,1.7);
    }
    cairo_restore(pen);
    double hitRadius=app.touch ? 22 : 15;
    target({p.x-hitRadius,p.y-hitRadius,2*hitRadius,2*hitRadius},DoorHandle,0,"Drag along this wall");
    if (app.drag==MoveDoor) {
        char offset[32];
        shortDistance(offset,sizeof(offset),hypot(p.x-a.x,p.y-a.y)/app.view.scale-door.width*.5,plan.metric);
        double w=textWidth(offset,13,true)+18;
        double x=limit(p.x,app.view.canvas.x+w*.5+4,right(app.view.canvas)-w*.5-4);
        double y=p.y-(app.touch ? 64 : 38);
        if (y<app.view.canvas.y+17) y=p.y+40;
        fill({x-w*.5,y-14,w,28},graphite,4);
        label(offset,x,y,13,paper,true,.5);
    }
}

void drawPlan() {
    Rect r=app.view.canvas;
    bool preview=app.menu==HouseIdeas;
    const Plan &plan=preview ? displayedHome() : app.plan;
    cairo_save(pen);
    clip(r);
    fill(r,app.exporting ? paper : canvas);
    if (!app.exporting && !preview && app.sitePanel && app.siteTab<=DimensionsTab &&
        plan.plot.shape==Rectangle && firstShortSetback(plan.plot)<0 &&
        (!plan.spaces.count || measuredSurroundings(plan.plot))) {
        Rect area=inset(r,app.touch ? 43 : 60);
        if (app.touch) {
            double label=r.h<245 ? 28 : 43;
            double top=plan.plot.sides[BackSide]==Road ? 6 : label;
            double base=plan.plot.sides[FrontSide]==Road ? 6 : label;
            area.y=r.y+top;
            area.h=r.h-top-base;
        } else {area.y+=41;area.h-=82;}
        if (area.h>0 && area.w>0 && drawSiteDiagram(area)) {
            drawCompass(r,plan.plot);
            cairo_restore(pen);
            return;
        }
    }
    Point offset=app.exporting ? Point{} : preview ? app.ideaOffset : app.offset;
    bool showRooms=app.step==Rooms || preview || flat(plan.plot);
    double reserveY=app.exporting ? 355 : app.menu==CheckPlan ? 206 : showRooms ? 190 : showGroundChoices() ? 272 : 216;
    double reserveX=flat(plan.plot) && app.step==Land && !preview ? 236 : showRooms ? 132 : 204;
    if (app.touch && !app.exporting) {
        reserveX=showRooms ? 92 : 112;
        reserveY=showRooms ? 88 : r.h<240 ? 99 : 130;
    }
    double scale=fmin(fmax(30,r.w-reserveX)/plan.plot.width,fmax(30,r.h-reserveY)/depth(plan.plot))*
                 (app.exporting ? 1 : preview ? app.ideaZoom : app.zoom);
    if (app.exporting==Document) {
        double ratio=drawingUnitsPerFoot/scale;
        double step=ratio<=50 ? 5 : ratio<=100 ? 10 : ratio<=250 ? 25 : ratio<=1000 ? 50 : 100;
        scale=drawingUnitsPerFoot/(ceil(ratio/step)*step);
    } else if (app.drag==PlotWidth || app.drag==PlotDepth || app.drag==ChangeNotch) scale=app.initialView.scale;
    app.view.scale=scale;
    app.view.origin={midX(r)+offset.x-plan.plot.width*scale*.5,planCenterY(r)+offset.y-depth(plan.plot)*scale*.5};
    if (app.grid && !app.exporting) draftingGrid(r,plan);
    Rect bounds=screenRect({0,0,plan.plot.width,depth(plan.plot)});
    if (!showRooms) {
        drawLand(bounds);
        drawCompass(r,plan.plot);
        cairo_restore(pen);
        return;
    }
    if (!app.exporting && !preview && app.drag!=FromPalette) previewPlacement();
    int level=preview ? displayedFloor() : app.level;
    bool sampled=app.floorSample.action && app.sampleFits && !app.exporting &&
        (preview || app.floorSample.action!=QuickAdd || !app.sampleMovesRooms);
    const Plan &sample=preview ? app.before : proposedHome;
    const Plan &contents=sampled ? sample : movingPlan(plan,level,preview);
    bool visible=app.exporting!=Document && (sampled || !preview || app.ideaValid);
    bool pictured=drawPlot(bounds,plan,level,visible ? &contents : nullptr);
    if (sampled) {
        drawFloorContents(sample,level,true,pictured);
        int index=findSpace(sample,app.sampleSpace);
        if (index>=0) {
            Rect room=screenRect(sample.spaces[index].bounds);
            if (fmin(room.w,room.h)>23) room=inset(room,6);
            border(room,paper,3.5);
            dash(7,4);border(room,pine,2.3);dash();
        }
    } else if (!preview || app.ideaValid) {
        drawFloorContents(contents,level,preview,pictured);
        if (!preview) drawProblems(plan,level);
        drawRoomUse(plan,level,preview);
    }
    setbackLabels(bounds,contents,level);
    if (app.balconyRoom && app.balconyRoom==app.selected && !app.exporting && !preview && !app.wall.first) {
        int index=findSpace(plan,app.selected);
        if (index>=0 && plan.spaces[index].floor==level) {
            const BalconyPlacement &placement=app.balconyPreview;
            if (placement.balcony.w>0) {
                Rect deck=screenRect(placement.balcony);
                Color color=placement.error || placement.warning ? warning : pine;
                fill(deck,color,0,.26);
                border(deck,color,2);
                if (placement.recess>epsilon) {
                    dash(5,3);
                    border(screenRect(placement.room),color,1.6);
                    dash();
                }
            }
        }
    }
    if (app.drag==ScalePerson && contains(r,app.mouse) && !app.exporting) {
        Point p=app.mouse,position=world(p,app.view);
        double radius=personRadius*scale;
        Color c=spaceAt(p) && clearStep(position,position) ? pine : warning;
        circle(p.x,p.y,radius,paper,.85);
        ring(p.x,p.y,radius,c,1.5);
        fill({p.x-radius,p.y-radius*.47,2*radius,radius*.94},c,radius*.45);
        circle(p.x,p.y-radius*.16,radius*.52,paper);
        circle(p.x,p.y-radius*.16,radius*.42,c);
    }
    if (app.wall.first && !app.exporting && (app.drag==NoDrag || app.drag==MoveDoor) && (!app.menu || preview)) doorHandle(plan);
    drawOpeningDrag();
    if (preview && app.trialLand && app.ideaValid && !app.exporting && !app.sitePanel) drawGapHandles(plan.plot);
    if (flat(plan.plot) && app.step==Land && !app.exporting) drawFlatHandles();
    if (!preview && !app.exporting) drawKeptRooms(contents);
    drawCompass(r,plan.plot);
    cairo_restore(pen);
}
