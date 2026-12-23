#include "planner.h"
#include "fittings.h"

static Rect plotFrame(const Plan &plan) {
    return {0,0,plan.plot.width,depth(plan.plot)};
}

static Rect measuredBounds(const Plan &plan) {
    const RulerView &v=app.ruler;
    if (v.room<0 || v.room>=plan.spaces.count) return plotFrame(plan);
    const Space &s=plan.spaces[v.room];
    if (v.item<0) return s.bounds;
    Fittings set=roomFittings(plan,s);
    if (v.item>=set.count) return s.bounds;
    return turnBounds(s.bounds,set.pieces[v.item].bounds,roomTurn(s));
}

static Point doorEnd(Opening door,double k) {
    Point point=door.center;
    if (door.vertical) point.y+=k*door.width*.5;
    else point.x+=k*door.width*.5;
    return point;
}

static void selectSize(Point p) {
    const Plan &plan=walkPlan();
    RulerView &v=app.ruler;
    Point pos=world(p,app.view);
    int previous=v.room,oldItem=v.item;
    v.room=v.item=-1;
    v.door={};
    v.window={};
    double tolerance=(app.touch ? 10 : 6)/app.view.scale;
    auto nearDoor=[&](Opening door) {
        if (door.width<=0) return false;
        double a=fabs(pos.x-door.center.x),b=fabs(pos.y-door.center.y);
        return (door.vertical ? a : b)<tolerance && (door.vertical ? b : a)<door.width*.5;
    };
    Opening entry={};
    if (!v.level && frontEntry(plan,entry) && nearDoor(entry)) {v.door=entry;return;}
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=v.level || !contains(inset(s.bounds,-tolerance),pos)) continue;
        if (!contains(inset(s.bounds,tolerance),pos)) {
            for (int j=0;j<plan.links.count;++j) {
                Link link=plan.links[j];
                if (link.a!=s.id && link.b!=s.id) continue;
                const Space &other=plan.spaces[findSpace(plan,link.a==s.id ? link.b : link.a)];
                if (other.floor!=s.floor) continue;
                Opening door=opening(plan,s,other,link.door);
                if (nearDoor(door)) {v.door=door;return;}
            }
            if (enclosed(s)) {
                RoomWall walls[4];
                roomWindows(plan,s,walls);
                for (int side=0;side<4;++side) {
                    const WindowOpening &window=walls[side].window;
                    if (!window.width) continue;
                    Rect point=turnBounds(s.bounds,{window.start+window.width*.5,0,0,0},side);
                    Opening opening={{point.x,point.y},window.width,bool(side%2),(Side)side};
                    if (nearDoor(opening)) {v.door=opening;v.window=window;return;}
                }
            }
        }
        if (!contains(s.bounds,pos)) continue;
        v.room=i;
        if (!app.furniture || s.kind==Stairs) return;
        Fittings set=roomFittings(plan,s);
        Point local=localPoint(s.bounds,pos,roomTurn(s));
        for (int j=set.count-1;j>=0;--j) {
            const Fitting &f=set.pieces[j];
            if (!contains(f.bounds,local)) continue;
            v.item=j;
            if (f.article!=WovenRug) break;
        }
        if (previous==v.room && oldItem==v.item) v.item=-1;
        return;
    }
}

static Point endPoint(Point pixel,int opposite) {
    Point p=world(pixel,app.view);
    const RulerView &v=app.ruler;
    if (!v.snap) return p;
    const Plan &plan=walkPlan();
    double limitDistance=(app.touch ? 13 : 8)/app.view.scale;
    double dx=limitDistance,dy=limitDistance;
    Point snapped=p;
    auto horizontal=[&](double x) {
        double d=fabs(x-p.x);
        if (d<dx) {snapped.x=x;dx=d;}
    };
    auto vertical=[&](double y) {
        double d=fabs(y-p.y);
        if (d<dy) {snapped.y=y;dy=d;}
    };
    auto rectangle=[&](Rect r) {
        if (!contains(inset(r,-limitDistance),p)) return;
        horizontal(r.x);horizontal(right(r));
        vertical(r.y);vertical(bottom(r));
    };
    Point corners[6];
    for (int inner=0;inner<2;++inner) {
        int n=outline(plan.plot,inner,corners);
        for (int i=0;i<n;++i) {
            Point a=corners[i],b=corners[(i+1)%n];
            double w=b.x-a.x,d=b.y-a.y;
            double t=limit(((p.x-a.x)*w+(p.y-a.y)*d)/fmax(epsilon,w*w+d*d),0,1);
            Point q={a.x+t*w,a.y+t*d};
            if (hypot(q.x-p.x,q.y-p.y)>limitDistance) continue;
            if (fabs(w)<epsilon || t==0 || t==1) horizontal(q.x);
            if (fabs(d)<epsilon || t==0 || t==1) vertical(q.y);
            if (fabs(w)>epsilon && fabs(d)>epsilon) horizontal(q.x);
        }
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=v.level || !contains(inset(s.bounds,-limitDistance),p)) continue;
        rectangle(s.bounds);
        if (!app.furniture || s.kind==Stairs) continue;
        Fittings set=roomFittings(plan,s);
        int turn=roomTurn(s);
        for (int j=0;j<set.count;++j) rectangle(turnBounds(s.bounds,set.pieces[j].bounds,turn));
    }
    if (opposite>=0) {
        Point other=v.points[opposite];
        if (fabs(p.x-other.x)<limitDistance*.64) snapped.x=other.x;
        if (fabs(p.y-other.y)<limitDistance*.64) snapped.y=other.y;
    }
    return snapped;
}

static void fitMeasure(Rect bounds) {
    RulerView &v=app.ruler;
    v.focus=bounds;
    v.zoom=1;
    v.offset={};
}

void measureAction(Action action) {
    RulerView &v=app.ruler;
    app.dirty=true;
    if (action==Measure) {
        if (app.drag!=NoDrag || app.confirmation || !finishField()) return;
        const Plan &plan=walkPlan();
        v={};
        v.active=true;
        v.level=app.menu==HouseIdeas ? app.ideaLevel : app.level;
        v.room=findSpace(plan,app.room.id ? app.room.id : app.menu==HouseIdeas ? app.ideaSelected : app.selected);
        if (v.room>=0 && plan.spaces[v.room].floor!=v.level) v.room=-1;
        if (app.room.id && app.room.item) v.item=app.room.item-1;
        if (v.room>=0 && app.room.id) fitMeasure(plan.spaces[v.room].bounds);
        else fitMeasure(plotFrame(plan));
        app.floorSample=app.homeSample={};app.messageUntil=0;
    } else if (action==CloseMeasure || action==Cancel) {
        v={};
        app.drag=NoDrag;
    } else if (action==HandTool) v.pan=!v.pan;
    else if (action==SnapMeasure) v.snap=!v.snap;
    else if (action==MeasureDistance || action==InspectSize) {
        v.pan=false;
        v.tape=action==MeasureDistance;
        v.ends=0;
    } else if (action==FocusMeasure) {
        if (v.door.width>0) {
            Point p=v.door.center;
            fitMeasure({p.x-4,p.y-4,8,8});
        } else fitMeasure(measuredBounds(walkPlan()));
    } else if (action==Fit) fitMeasure(plotFrame(walkPlan()));
    else if (action==ZoomIn || action==ZoomOut)
        zoomAt({midX(app.view.canvas),midY(app.view.canvas)},action==ZoomIn ? 1.31 : 1/1.31);
}

void pressMeasure(Point p,int button) {
    Target control=hit(p);
    if (control.action) {execute(control.action,control.value);return;}
    if (!contains(app.view.canvas,p) || app.drag!=NoDrag) return;
    RulerView &v=app.ruler;
    app.start=p;app.moved=false;
    app.drag=MeasureLine;
    app.handle=-1;
    if (button!=1 || v.pan) {app.initialOffset=v.offset;app.handle=-2;return;}
    if (!v.tape) return;
    for (int i=0;i<v.ends;++i) {
        Point q=screen(v.points[i]);
        if (hypot(q.x-p.x,q.y-p.y)<(app.touch ? 18 : 9)) {app.handle=i;return;}
    }
    if (v.ends==2) v.ends=0;
    app.handle=v.ends;
    v.points[v.ends]=endPoint(p,v.ends ? 0 : -1);
    ++v.ends;
}

void moveMeasure(Point p) {
    if (app.drag!=MeasureLine) return;
    double dx=p.x-app.start.x,dy=p.y-app.start.y;
    if (!app.moved && hypot(dx,dy)<(app.touch ? 6 : 3)) return;
    app.moved=app.dirty=true;
    RulerView &v=app.ruler;
    if (app.handle==-2) {v.offset={app.initialOffset.x+dx,app.initialOffset.y+dy};return;}
    if (!v.tape || v.ends<2) {
        if (!v.tape) v.points[0]=endPoint(app.start,-1);
        v.tape=true;v.ends=2;app.handle=1;
    }
    v.points[app.handle]=endPoint(p,1-app.handle);
}

void releaseMeasure(Point p) {
    if (app.drag!=MeasureLine) return;
    moveMeasure(p);
    if (!app.moved && app.handle==-1) selectSize(p);
    app.drag=NoDrag;
    app.dirty=true;
}

static void distanceLine(Point from,Point to,const char *text,bool handles) {
    double len=hypot(to.x-from.x,to.y-from.y);
    if (len<.01) return;
    cairo_save(pen);
    cairo_translate(pen,from.x,from.y);
    cairo_rotate(pen,atan2(to.y-from.y,to.x-from.x));
    if (to.x<from.x || (to.x==from.x && to.y>from.y)) {
        cairo_translate(pen,len,0);cairo_rotate(pen,pi);
    }
    line(0,0,len,0,paper,4.3);
    line(0,0,len,0,pine,2);
    for (int i=0;i<2;++i) {
        double x=i*len;
        if (handles) {
            circle(x,0,app.touch ? 9 : 7,paper);
            ring(x,0,app.touch ? 8 : 6,pine,2);
            circle(x,0,3,pine);
        } else {
            line(x,-6,x,6,pine,1.35);
            line(x-3,3,x+3,-3,pine,1.6);
        }
    }
    double width=textWidth(text,13,true)+17;
    double y=len>width+25 ? 0 : -21;
    fill({len*.5-width*.5,y-12,width,24},pine,3);
    label(text,len*.5,y,13,paper,true,.5);
    cairo_restore(pen);
}

static void boxSize(Rect area,bool metric) {
    Rect r=screenRect(area);
    fill(r,pine,0,.075);
    border(r,paper,4);
    border(r,pine,2.2);
    char value[48];
    double y=r.y>app.view.canvas.y+31 ? r.y-17 : r.y+23;
    double x=r.x>app.view.canvas.x+31 ? r.x-17 : r.x+24;
    shortDistance(value,sizeof(value),area.w,metric);
    distanceLine({r.x,y},{right(r),y},value,false);
    shortDistance(value,sizeof(value),area.h,metric);
    distanceLine({x,bottom(r)},{x,r.y},value,false);
}

static void drawMeasureTools(double width,double h) {
    const RulerView &v=app.ruler;
    bool compact=width<812;
    if (compact || h>46) fill({0,0,width,h},graphite);
    if (!compact) commandBar(width,"Measure");
    double x=compact ? 4 : 290;
    double w=compact ? fmin(84,(width-208)*.5) : 98;
    commandButton({x,3,w,h-6},InspectSize,compact ? NoIcon : PlotIcon,"Size",!v.tape && !v.pan);
    commandButton({x+w+3,3,w,h-6},MeasureDistance,compact ? NoIcon : RulerIcon,v.tape && v.ends && !v.pan ? "Clear" : "Ruler",v.tape && !v.pan);
    commandButton({x+2*w+6,3,44,h-6},HandTool,HandIcon,nullptr,v.pan,false,"Pan");
    if (width>=680) {
        commandButton({width-233,3,39,h-6},ZoomOut,MinusIcon,nullptr);
        commandButton({width-192,3,39,h-6},ZoomIn,AddIcon,nullptr);
    }
    commandButton({width-147,3,45,h-6},Fit,FitIcon,nullptr,false,false,"Fit site");
    commandButton({width-96,6,89,h-12},CloseMeasure,CheckIcon,"Done",false,true);
}

static void drawLength(Point a,Point b,bool metric,char *value,int size) {
    double distance=hypot(b.x-a.x,b.y-a.y);
    char primary[44],secondary[44];
    shortDistance(primary,sizeof(primary),distance,metric);
    shortDistance(secondary,sizeof(secondary),distance,!metric);
    snprintf(value,size,"%s    /    %s",primary,secondary);
    distanceLine(screen(a),screen(b),primary,true);
}

static void rectangleText(char *out,int size,Rect r,bool metric) {
    char w[44],h[44];
    shortDistance(w,sizeof(w),r.w,metric);
    shortDistance(h,sizeof(h),r.h,metric);
    snprintf(out,size,"%s × %s",w,h);
}

void drawRuler(double width,double height) {
    const RulerView &v=app.ruler;
    const Plan &plan=walkPlan();
    bool compact=width<545;
    double header=app.touch ? 51 : 46;
    double footer=compact ? 101 : height<412 ? 64 : 77;
    Rect frame={0,header,width,height-header-footer};
    double padding=app.touch ? (height<412 ? 58 : 80) : 135;
    double scale=fmin(fmax(1,frame.w-padding)/v.focus.w,fmax(1,frame.h-padding)/v.focus.h)*v.zoom;
    app.view={frame,scale,{midX(frame)+v.offset.x-midX(v.focus)*scale,midY(frame)+v.offset.y-midY(v.focus)*scale}};
    fill(frame,canvas);
    drawMeasurePlan(plan,v.level);
    app.targetCount=0;
    char title[118],value[156]={},notes[200]={};
    bool metric=plan.metric;
    const char *verb=app.touch ? "Tap" : "Click";
    cairo_save(pen);clip(frame);
    if (v.tape) {
        snprintf(title,sizeof(title),"Distance");
        if (v.ends<2) {
            snprintf(value,sizeof(value),v.ends ? "%s the end point" : "%s two points or drag",verb);
            snprintf(notes,sizeof(notes),"Measures without changing the plan");
            if (v.ends==1) {
                Point a=screen(v.points[0]);
                circle(a.x,a.y,10,paper);circle(a.x,a.y,6,pine);
            }
        } else {
            Point a=v.points[0],b=v.points[1];
            drawLength(a,b,metric,value,sizeof(value));
            char w[44],h[44];
            shortDistance(w,sizeof(w),fabs(a.x-b.x),metric);
            shortDistance(h,sizeof(h),fabs(a.y-b.y),metric);
            snprintf(notes,sizeof(notes),"Across  %s     /     Along  %s",w,h);
        }
    } else if (v.door.width>0) {
        snprintf(title,sizeof(title),"%s",v.window.width ? "Window" : "Doorway");
        drawLength(doorEnd(v.door,-1),doorEnd(v.door,1),metric,value,sizeof(value));
        if (v.window.width) {
            char sill[32],height[32];
            shortDistance(sill,sizeof(sill),v.window.sill,metric);
            shortDistance(height,sizeof(height),v.window.head-v.window.sill,metric);
            snprintf(notes,sizeof(notes),"Height  %s    /    Sill  %s",height,sill);
        } else {
            char clear[36];
            shortDistance(clear,sizeof(clear),clearDoorWidth(v.door),metric);
            snprintf(notes,sizeof(notes),"Clear width    %s",clear);
        }
    } else {
        Rect r=measuredBounds(plan);
        char primary[96],secondary[96];
        rectangleText(primary,sizeof(primary),r,metric);
        rectangleText(secondary,sizeof(secondary),r,!metric);
        if (v.room>=0 && v.room<plan.spaces.count) {
            const Space &s=plan.spaces[v.room];
            boxSize(r,metric);
            if (v.item>=0) {
                Fittings set=roomFittings(plan,s);
                snprintf(title,sizeof(title),"%s",v.item<set.count ? articleName(set.pieces[v.item].article) : spaceName(s));
                snprintf(value,sizeof(value),"%s",primary);
                snprintf(notes,sizeof(notes),"%s    /    %s again for room size",secondary,verb);
            } else {
                char amount[36];
                squareText(amount,sizeof(amount),area(r),metric);
                snprintf(title,sizeof(title),"%s    /    %s",spaceName(s),amount);
                snprintf(value,sizeof(value),"%s",primary);
                if (enclosed(s) || deck(s.kind)) {
                    char clear[96];rectangleText(clear,sizeof(clear),clearInside(plan,s),metric);
                    snprintf(notes,sizeof(notes),"Clear inside    %s",clear);
                } else snprintf(notes,sizeof(notes),"%s",secondary);
            }
        } else {
            char amount[40];number(amount,sizeof(amount),plan.plot.area*squareUnit(plan),2);
            snprintf(title,sizeof(title),"Land    /    %s %s",amount,areaUnit());
            snprintf(value,sizeof(value),"%s%s",plan.plot.shape==Rectangle ? "" : "Overall   ",primary);
            snprintf(notes,sizeof(notes),"%s a room, item, window or door",verb);
        }
    }
    cairo_restore(pen);
    double y=bottom(frame);
    fill({0,y,width,footer},paper);
    line(0,y+.5,width,y+.5,edge);
    double textX=compact ? 14 : width*.298;
    double rightWidth=compact ? width-120 : width-textX-160;
    label(title,compact ? 14 : 22,y+(compact ? 19 : 37),compact ? 13 : 16,pine,true,0,compact ? width-117 : textX-40);
    label(value,textX,y+(compact ? 46 : 24),compact ? 16 : 18,ink,true,0,rightWidth);
    label(notes,textX,y+(compact ? 76 : 52),13,muted,false,0,compact ? width-37 : rightWidth);
    double w=compact ? 83 : 130;
    Rect option={width-w-13,y+(compact ? 13 : (footer-43)*.5),w,43};
    if (v.tape) button(option,SnapMeasure,0,NoIcon,v.snap ? "Snap on" : "Snap off",v.snap,false,true);
    else if (v.room>=0 || v.door.width>0)
        button(option,FocusMeasure,0,FitIcon,compact ? "View" : "Zoom to fit",false,false,true);
    else button(option,MeasureDistance,0,RulerIcon,"Ruler",false,false,true);
    drawMeasureTools(width,header);
}
