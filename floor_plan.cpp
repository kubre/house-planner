#include "planner.h"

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
    char amount[28],text[40];
    number(amount,sizeof(amount),value*unit(app.plan));
    snprintf(text,sizeof(text),"%s %s",amount,lengthUnit());
    double w=textWidth(text,13,true)+18;
    fill({length/2-w/2,-12,w,24},canvas,6);
    label(text,length/2,0,13,ink,true,.5);
    cairo_restore(pen);
    if (!app.hand && app.placing==kindCount) target(vertical ? Rect{x-13,y+length/2-w/2,26,w} : Rect{x+length/2-w/2,y-13,w,26},EditField,vertical ? Depth : Width);
}

static void setback(double x, double y, double value, Field field, double scale) {
    if (value*scale<16) return;
    bool vertical=field==Left || field==Right;
    char text[38],amount[26];
    number(amount,sizeof(amount),value*unit(app.plan));
    snprintf(text,sizeof(text),"%s %s",amount,lengthUnit());
    cairo_save(pen);
    cairo_translate(pen,x,y);
    if (vertical) cairo_rotate(pen,-pi/2);
    double width=textWidth(text,11.5,true)+12;
    fill({-width*.5,-9,width,18},0xf7f7ef,4,.9);
    label(text,0,0,11.5,muted,true,.5);
    cairo_restore(pen);
    if (!app.hand && app.placing==kindCount) target(vertical ? Rect{x-10,y-width/2,20,width} : Rect{x-width/2,y-10,width,20},EditField,field);
}

static void drawPlot(Rect bounds) {
    Plot p=app.plan.plot;
    double scale=app.view.scale;
    Point plot[6],inner[6];
    int count=outline(p,false,plot);
    outline(p,true,inner);
    for (int i=0;i<count;++i) {plot[i]=screen(plot[i]);inner[i]=screen(inner[i]);}
    cairo_save(pen);
    cairo_translate(pen,1,4);poly(plot,count,ink,0,.08);
    cairo_restore(pen);
    poly(plot,count,0xe8edde);
    cairo_save(pen);
    cairo_move_to(pen,plot[0].x,plot[0].y);
    for (int i=1;i<count;++i) cairo_line_to(pen,plot[i].x,plot[i].y);
    cairo_close_path(pen); cairo_clip(pen);
    for (double x=bounds.x-bounds.h;x<right(bounds);x+=8) line(x,bottom(bounds),x+bounds.h,bounds.y,0x94ac8e,.73,.34);
    cairo_restore(pen);
    poly(inner,count,0xfffdf7);
    if (app.grid) {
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
    dash(6,5);poly(inner,count,0x52926f,1.6);dash();
    dimension(bounds.x,bounds.y-27,bounds.w,false,p.width);
    dimension(bounds.x-29,bounds.y,bounds.h,true,depth(p));
    bool cut=p.shape==Corner;
    double cutX=cut ? bounds.w*p.cutWidth*(p.corner&1 ? .5 : -.5) : 0;
    double cutY=cut ? bounds.h*p.cutDepth*(p.corner&2 ? -.5 : .5) : 0;
    setback(midX(bounds)+(p.corner&2 ? 0 : cutX),bounds.y+p.back*scale*.5,p.back,Back,scale);
    setback(midX(bounds)+(p.corner&2 ? cutX : 0),bottom(bounds)-p.front*scale*.5,p.front,Front,scale);
    double offset=p.shape==Taper ? bounds.w*p.cutWidth*.25 : 0;
    setback(bounds.x+offset+p.left*scale*.5,midY(bounds)+(p.corner&1 ? cutY : 0),p.left,Left,scale);
    setback(right(bounds)-offset-p.right*scale*.5,midY(bounds)+(p.corner&1 ? 0 : cutY),p.right,Right,scale);

    double street=bottom(bounds)+14;
    fill({bounds.x-16,street,bounds.w+32,28},0xe1e5e4,6);
    dash(11,10); line(bounds.x-6,street+14,right(bounds)+6,street+14,paper,1.7); dash();
    fill({midX(bounds)-57,street,114,28},0xe1e5e4);
    label("FRONT  /  ROAD",midX(bounds),street+14,11,0x637370,true,.5);
    if (!app.spaces) {
        for (int i=0;i<count;++i) {
            circle(plot[i].x,plot[i].y,3.7,paper); ring(plot[i].x,plot[i].y,3.7,pine,1.45);
        }
        Point w=screen(widthHandle(p)),d=screen(depthHandle(p));
        Rect h={w.x-5,w.y-16,10,32};
        Rect v={d.x-16,d.y-5,32,10};
        fill(h,pine,5);border(h,paper,1.5,5);
        fill(v,pine,5);border(v,paper,1.5,5);
        if (p.shape!=Rectangle) {
            Point q=p.shape==Corner ? plot[2] : plot[1];
            circle(q.x,q.y,7,pine);ring(q.x,q.y,7,paper,1.6);
        }
    }
}

static void connection(const Space &a, const Space &b) {
    Rect first=screenRect(a.bounds),second=screenRect(b.bounds);
    double size=app.view.scale;
    double x1=fmax(first.x,second.x),x2=fmin(right(first),right(second));
    double y1=fmax(first.y,second.y),y2=fmin(bottom(first),bottom(second));
    if ((fabs(x2-x1)<.01 && y2-y1>=size*2) || (fabs(y2-y1)<.01 && x2-x1>=size*2)) {
        double width=fmin(3*size,fmax(x2-x1,y2-y1)*.65);
        cairo_save(pen);
        cairo_translate(pen,(x1+x2)/2,(y1+y2)/2);
        if (fabs(x2-x1)<.01) cairo_rotate(pen,pi/2);
        line(-width/2,0,width/2,0,0xfffaf1,limit(size*.43,3,7)+1);
        line(-width/2,0,-width/2,-width,0x6b756b,1.5);
        cairo_arc(pen,-width/2,0,width,-pi/2,0);
        color(0x758479,.87); cairo_set_line_width(pen,1.05); cairo_stroke(pen);
        cairo_restore(pen);
    } else if (app.selected==a.id || app.selected==b.id) {
        dash(5,5);
        line(midX(first),midY(first),midX(second),midY(second),pine,2);
        dash();
    }
}

static void spaceLabel(const Space &s) {
    Rect r=screenRect(s.bounds);
    if (r.w<28 || r.h<20) return;
    double y=midY(r);
    if (app.furniture) {
        double fraction=.5;
        if (s.kind==Hall) fraction=.79;
        else if (s.kind==Parking) fraction=.87;
        else if (s.kind==Bedroom || s.kind==Dining || s.kind==Office) fraction=.72;
        else if (s.kind==Kitchen || s.kind==Bath || s.kind==Utility) fraction=.64;
        if (s.turns==2) fraction=1-fraction;
        if (s.turns%2) fraction=.5;
        y=r.y+fraction*r.h;
    }
    double size=limit(app.view.scale*1.16,11.5,16);
    char areaText[48],value[26];
    number(value,sizeof(value),area(s.bounds)*squareUnit(app.plan),1);
    snprintf(areaText,sizeof(areaText),"%s %s",value,areaUnit());
    bool twoLines=r.h>51 && r.w>58;
    double width=fmin(r.w-6, fmax(textWidth(spaceName(s),size,true),twoLines ? textWidth(areaText,12) : 0)+18);
    double h=twoLines ? 39 : 21;
    y=limit(y,r.y+h/2+3,bottom(r)-h/2-3);
    fill({midX(r)-width/2,y-h/2,width,h},0xfffffc,6,.89);
    label(spaceName(s),midX(r),y-(twoLines ? 7.5 : 0),size,ink,true,.5,width-8);
    if (twoLines) label(areaText,midX(r),y+9,12,0x53645b,false,.5,width-7);
}

static void rooms() {
    Plan &plan=app.plan;
    double scale=app.view.scale;
    if (app.below && app.level>0) {
        for (int i=0;i<plan.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=app.level-1) continue;
            Rect r=screenRect(s.bounds);
            fill(r,types[s.kind].ink,0,.11);
            dash(5,4);border(r,types[s.kind].ink,1.5,0,.6);dash();
            label(spaceName(s),midX(r),midY(r),12,muted,false,.5,r.w-5);
        }
    }
    int visible[spaceLimit],count=0;
    for (int i=0;i<plan.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=app.level) continue;
        Rect r=screenRect(s.bounds);
        if (!overlaps(r,app.view.canvas)) continue;
        visible[count++]=i;
        fill(r,types[s.kind].fill);
        if (app.furniture) drawContents(s.kind,r,scale,s.turns);
    }
    for (int i=0;i<count;++i) {
        const Space &s=plan.spaces[visible[i]];
        Rect r=screenRect(s.bounds);
        bool open=s.kind==Garden || s.kind==Parking || s.kind==Balcony;
        border(r,open ? 0x6c8173 : 0x394a46,open ? 1.6 : limit(scale*.37,2.8,7));
        if (s.kind==Hall || s.kind==Bedroom || s.kind==Kitchen) {
            double y=r.y;
            if (fabs(s.bounds.y-plan.plot.back)<epsilon) {
                double width=fmin(6*scale,r.w*.52);
                line(midX(r)-width/2,y,midX(r)+width/2,y,0xf9fcff,limit(scale*.37,2.8,7)+.5);
                for (int j=-1;j<=1;j+=2) line(midX(r)-width/2,y+j*1.6,midX(r)+width/2,y+j*1.6,0x527780,1);
                line(midX(r),y-2,midX(r),y+2,0x527780,1);
            }
        }
    }
    for (int i=0;i<plan.linkCount;++i) {
        Link l=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,l.a)], &b=plan.spaces[findSpace(plan,l.b)];
        if (a.floor==app.level && b.floor==app.level) connection(a,b);
    }
    for (int i=0;i<count;++i) {
        const Space &s=plan.spaces[visible[i]];
        Rect r=screenRect(s.bounds);
        if (s.id==app.selected || s.id==app.linkSource) {
            border(r,pine,3.3);
            if (!app.linkSource) {
                for (int j=0;j<9;++j) {
                    if (j==4 || (r.w<38 && j%3==1) || (r.h<38 && j/3==1)) continue;
                    Rect handle={r.x+(j%3)*r.w*.5-4,r.y+(j/3)*r.h*.5-4,8,8};
                    fill(handle,paper,2); border(handle,pine,1.8,2);
                }
            }
        } else if (contains(r,app.mouse) && !app.hand && app.drag==NoDrag && !app.confirmation && app.placing==kindCount) border(inset(r,2),pine,2);
        spaceLabel(s);
    }
    if (app.hasPreview || (app.moved && ((app.blocked && (app.drag==Move || app.drag==Resize)) || app.drag==Place))) {
        Rect g=screenRect(app.ghost);
        Color c=app.blocked ? warning : pine;
        if (!app.blocked && app.placing!=kindCount) {
            fill(g,types[app.placing].fill);
            if (app.furniture) drawContents(app.placing,g,app.view.scale,0);
        }
        fill(g,c,0,.17);border(g,c,2.5);
        char value[64];
        if (app.blocked) snprintf(value,sizeof(value),"Does not fit");
        else snprintf(value,sizeof(value),"%.2f × %.2f %s",app.ghost.w*unit(plan),app.ghost.h*unit(plan),lengthUnit());
        fill({midX(g)-67,midY(g)-13,134,26},c,5);
        label(value,midX(g),midY(g),12,paper,true,.5,126);
    }
}

void drawPlan() {
    Rect r=app.view.canvas;
    Plan &plan=app.plan;
    cairo_save(pen);
    clip(r);
    fill(r,canvas);
    if (app.grid) {
        for (double x=r.x+fmod(app.offset.x,20);x<right(r);x+=20)
            for (double y=r.y+fmod(app.offset.y,20);y<bottom(r);y+=20)
                cairo_rectangle(pen,round(x),round(y),1.45,1.45);
        color(0xbfcac3,.7);cairo_fill(pen);
    }
    double scale=fmin((r.w-180)/plan.plot.width,(r.h-248)/depth(plan.plot))*app.zoom;
    if (app.drag==PlotWidth || app.drag==PlotDepth || app.drag==ChangeNotch) scale=app.initialView.scale;
    app.view.scale=scale;
    app.view.origin={midX(r)+app.offset.x-plan.plot.width*scale*.5,midY(r)+app.offset.y-depth(plan.plot)*scale*.5-2};
    Rect bounds=screenRect({0,0,plan.plot.width,depth(plan.plot)});
    previewPlacement();
    drawPlot(bounds);
    rooms();
    label("N",right(r)-57,r.y+109,11,muted,true,.5);
    icon(NorthIcon,right(r)-57,r.y+132,0x50665e,25);
    cairo_restore(pen);
}
