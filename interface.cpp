#include "planner.h"

static void button(Rect r, Action action, int value, Icon glyph, const char *title,
                   bool active=false, bool solid=false, bool framed=false, const char *tip=nullptr) {
    bool hover=contains(r,app.mouse);
    bool disabled=action==None;
    Color c=disabled ? 0xbcc7c1 : solid ? paper : active ? pine : ink;
    if (solid || active || hover || framed) {
        fill(r,solid ? (hover ? 0x0b5749 : pine) : active ? mint : hover && !disabled ? 0xf0f4f1 : paper,8);
        if (framed && !solid && !active) border(r,edge,1,8);
    }
    bool hasText=title && title[0];
    double offset=hasText && glyph!=NoIcon ? fmin(textWidth(title,13,true),r.w-39)/2+13 : 0;
    icon(glyph,midX(r)-offset,midY(r),c,18);
    if (hasText) label(title,midX(r)+(glyph!=NoIcon ? 11 : 0),midY(r),13,c,true,.5,r.w-(glyph!=NoIcon ? 34 : 10));
    target(r,action,value,tip);
}

static void field(Rect r, Field id, const char *title, double value, const char *suffix, const char *words=nullptr) {
    bool active=app.field==id;
    if (title) label(title,r.x,r.y-15,12.5,muted,true);
    fill(r,active ? 0xfbfffc : 0xfafbf9,8);
    border(r,active || contains(r,app.mouse) ? pine : 0xd9e1dc,active ? 1.7 : 1,8);
    char buffer[48];
    number(buffer,sizeof(buffer),value,2);
    const char *string=active ? app.input : words ? words : buffer;
    double suffixWidth=suffix ? textWidth(suffix,13)+10 : 0;
    double max=r.w-suffixWidth-23;
    double size=id==Area ? 18 : 15;
    if (active) {
        double length=fmin(max,textWidth(string,size,true));
        if (app.replace) fill({r.x+10,midY(r)-11,length+4,22},0xc7e8db,3);
        else line(r.x+13+length,midY(r)-10,r.x+13+length,midY(r)+10,pine,1.4);
    }
    label(string,r.x+12,midY(r),size,ink,true,0,max);
    if (suffix) label(suffix,right(r)-12,midY(r),13,muted,false,1);
    target(r,EditField,id);
}

static void shapeChoice(Rect r, int value, const char *name) {
    bool active=app.plan.plot.shape==value;
    Color c=active ? pine : muted;
    fill(r,active ? mint : contains(r,app.mouse) ? 0xf3f6f4 : paper,8);
    border(r,active ? pine : edge,active ? 1.5 : 1,8);
    double x=midX(r),y=r.y+18;
    Point shape[6]={{x-13,y-8},{x+13,y-8},{x+13,y+8},{x-13,y+8}};
    if (value==Taper) {shape[0].x+=5;shape[1].x-=5;}
    if (value==Corner) {
        shape[1]={x+1,y-8}; shape[2]={x+1,y-1}; shape[3]={x+13,y-1};
        shape[4]={x+13,y+8};shape[5]={x-13,y+8};
    }
    poly(shape,value==Corner ? 6 : 4,c,0,.09);
    poly(shape,value==Corner ? 6 : 4,c,1.6);
    label(name,x,bottom(r)-14,11.5,c,true,.5);
    target(r,ShapeChoice,value);
}

static double plotPanel(double x, double y, double w) {
    Plot p=app.plan.plot;
    double u=unit(app.plan);
    double half=(w-12)/2;
    label("Plot area",x,y+11,17,ink,true);
    Rect toggle={x+w-91,y-4,92,30};
    fill(toggle,0xeff3f0,8);
    for (int i=0;i<2;++i) {
        Rect tab={toggle.x+3+i*43,toggle.y+3,43,24};
        if (app.plan.metric==i) {fill(tab,paper,6);border(tab,edge,1,6);}
        label(i ? "m²" : "ft²",midX(tab),midY(tab),13,app.plan.metric==i ? pine : muted,true,.5);
        target(tab,i ? SetMetres : SetFeet);
    }
    field({x,y+38,w,43},Area,nullptr,p.area*u*u,areaUnit());
    icon(LockIcon,x+7,y+100,pine,15);
    label("Area stays fixed as you reshape.",x+21,y+100,12,pine,false,0,w-22);
    y+=137;
    label("Plot shape",x,y,14,ink,true);
    const char *names[]={"Rectangle","Taper","L-shape"};
    for (int i=0;i<3;++i) shapeChoice({x+i*(w+8)/3,y+18,(w-16)/3,55},i,names[i]);
    y+=111;
    field({x,y,half,38},Width,"Width",p.width*u,lengthUnit());
    field({x+half+12,y,half,38},Depth,"Depth",depth(p)*u,lengthUnit());
    if (p.shape!=Rectangle) {
        y+=74;
        field({x,y,p.shape==Corner ? half : w,38},CutWidth,p.shape==Corner ? "Cut width" : "Narrow back by",p.cutWidth*100,"%");
        if (p.shape==Corner) field({x+half+12,y,half,38},CutDepth,"Cut depth",p.cutDepth*100,"%");
    }
    if (p.shape==Corner) {
        y+=47;
        label("Cut corner",x,y+20,12.5,muted,true);
        for (int i=0;i<4;++i) {
            Rect r={x+w-37*(i+1),y+4,33,32};
            bool active=p.corner==i;
            fill(r,active ? mint : paper,6);
            border(r,active ? pine : edge,1,6);
            Plot sample={256,16,0,0,0,0,Corner,.47,.5,i};
            Point points[6]; outline(sample,false,points);
            for (Point &point:points) {point.x+=r.x+8.5;point.y+=r.y+8;}
            poly(points,6,active ? pine : muted,1.55);
            target(r,PickCorner,i);
        }
    }
    line(x,y+62,x+w,y+62,edge);
    y+=89;
    label("Setbacks",x,y,17,ink,true);
    label("Leave this much space at each edge.",x,y+23,12.5,muted,false,0,w);
    y+=71;
    field({x,y,half,37},Front,"Front",p.front*u,lengthUnit());
    field({x+half+12,y,half,37},Back,"Back",p.back*u,lengthUnit());
    y+=72;
    field({x,y,half,37},Left,"Left",p.left*u,lengthUnit());
    field({x+half+12,y,half,37},Right,"Right",p.right*u,lengthUnit());
    y+=62;
    double usable=buildableArea(p);
    char buffer[60],surface[32];
    number(surface,sizeof(surface),usable*u*u,1);
    snprintf(buffer,sizeof(buffer),"%s %s",surface,areaUnit());
    fill({x,y,w,70},0xeef5ef,10);
    label("Buildable area",x+14,y+22,13,pine,true);
    label(buffer,x+w-14,y+22,15,pine,true,1,w-130);
    fill({x+14,y+43,w-28,7},0xd5e4d8,4);
    fill({x+14,y+43,(w-28)*usable/p.area,7},0x459574,4);
    y+=85;
    button({x,y,w,35},StartOver,0,FileIcon,"Start with an empty plot",false,false,true);
    return y+50;
}

static double spacesPanel(double x, double y, double w) {
    int index=findSpace(app.plan,app.selected);
    double half=(w-12)/2;
    double u=unit(app.plan);
    if (index>=0) {
        const Space &s=app.plan.spaces[index];
        label("Edit space",x,y+12,18,ink,true);
        button({x+w-30,y-3,30,30},SpacesTab,0,CloseIcon,nullptr);
        y+=61;
        field({x,y,w,39},Name,"Name",0,nullptr,spaceName(s));
        y+=75;
        field({x,y,half,38},SpaceWidth,"Width",s.bounds.w*u,lengthUnit());
        field({x+half+12,y,half,38},SpaceDepth,"Depth",s.bounds.h*u,lengthUnit());
        y+=75;
        field({x,y,w,38},Size,"Area",area(s.bounds)*u*u,areaUnit());
        y+=47;
        Rect check={x,y,w,32};
        fill({x,y+7,18,18},app.sharedWalls ? pine : paper,5);
        border({x,y+7,18,18},app.sharedWalls ? pine : edge,1,5);
        if (app.sharedWalls) icon(CheckIcon,x+9,y+16,paper,15);
        label("Resize adjoining spaces",x+28,y+16,13,ink);
        target(check,ShareWalls);
        y+=45;
        button({x,y,half,38},Rotate,0,RotateIcon,"Rotate",false,false,true);
        button({x+half+12,y,half,38},Remove,0,TrashIcon,"Remove",false,false,true);
        y+=60;
        line(x,y,x+w,y,edge); y+=28;
        label("Connections",x,y,15,ink,true);
        y+=22;
        for (int i=0;i<app.plan.linkCount;++i) {
            Link link=app.plan.links[i];
            if (link.a!=s.id && link.b!=s.id) continue;
            int other=link.a==s.id ? link.b : link.a;
            const Space &connected=app.plan.spaces[findSpace(app.plan,other)];
            circle(x+7,y+16,5,types[connected.kind].ink);
            label(spaceName(connected),x+21,y+16,13,ink,true,0,w-111);
            label(levelName(connected.floor),x+w-36,y+16,12,muted,false,1);
            button({x+w-28,y+2,28,28},RemoveLink,other,CloseIcon,nullptr,false,false,false,"Remove connection");
            y+=33;
        }
        y+=9;
        button({x,y,w,38},StartLink,0,LinkIcon,app.linkSource ? "Cancel connection" : "Connect to a space",app.linkSource,false,true);
        y+=51;
        button({x,y,w,38},SpacesTab,0,AddIcon,"Add another space",false,true);
        return y+60;
    }
    label("Add a space",x,y+10,18,ink,true);
    label("Select a type, then click or drag on the plan.",x,y+38,12,muted,false,0,w);
    y+=61;
    for (int i=0;i<kindCount;++i) {
        Rect r={x+(i%2)*(half+12),y+(i/2)*60,half,51};
        bool active=app.placing==i;
        fill(r,active ? mint : contains(r,app.mouse) ? 0xf5f7f4 : paper,9);
        border(r,active ? pine : edge,active ? 1.6 : 1,9);
        Rect thumb={r.x+7,r.y+9,33,33};
        fill(thumb,types[i].fill,6);
        cairo_save(pen); clip(thumb,6);
        drawContents((Kind)i,thumb,2.45,0);
        cairo_restore(pen);
        label(types[i].name,r.x+47,midY(r),12.5,active ? pine : ink,true,0,half-54);
        target(r,AddSpace,i);
    }
    y+=((kindCount+1)/2)*60+13;
    double occupied=0;
    for (int i=0;i<app.plan.count;++i) if (app.plan.spaces[i].floor==app.level) occupied+=area(app.plan.spaces[i].bounds);
    char value[60];
    snprintf(value,sizeof(value),"%.1f %s",(buildableArea(app.plan.plot)-occupied)*u*u,areaUnit());
    label("Free on this floor",x,y,13,muted,true);
    label(value,x+w,y,14,pine,true,1);
    y+=25;
    button({x,y,half,36},CopyFloor,0,CopyIcon,"Copy floor",false,false,true);
    button({x+half+12,y,half,36},ClearFloor,0,TrashIcon,"Clear floor",false,false,true);
    y+=45;
    if (app.plan.floors>1) {
        button({x,y,w,36},DeleteFloor,0,MinusIcon,"Remove this floor",false,false,true);
        y+=45;
    }
    return y+12;
}

void drawPanel(double x, double y, double width, double height) {
    fill({x,y,width,height},paper);
    line(x+width,y,x+width,y+height,edge);
    Rect tabs={x+17,y+17,width-34,42};
    fill(tabs,0xf0f3f0,10);
    for (int i=0;i<2;++i) {
        Rect tab={tabs.x+3+i*(tabs.w-6)/2,tabs.y+3,(tabs.w-6)/2,36};
        if (app.spaces==i) {fill(tab,paper,8);border(tab,edge,1,8);}
        icon(i ? SpacesIcon : PlotIcon,midX(tab)-(i ? 30 : 23),midY(tab),app.spaces==i ? pine : muted);
        label(i ? "Spaces" : "Plot",midX(tab)+12,midY(tab),14,app.spaces==i ? pine : muted,true,.5);
        target(tab,i ? SpacesTab : PlotTab);
    }
    y+=72;
    height-=72;
    cairo_save(pen);
    clip({x,y,width,height});
    int start=app.targetCount;
    double top=y+13-app.scroll;
    double end=app.spaces ? spacesPanel(x+22,top,width-44) : plotPanel(x+22,top,width-44);
    app.panelHeight=(int)ceil(end-top+13);
    for (int i=start;i<app.targetCount;++i) {
        Rect &r=app.targets[i].r;
        if (r.y<y) { r.h-=y-r.y; r.y=y; }
    }
    if (app.panelHeight>height) {
        double length=height*height/app.panelHeight;
        fill({x+width-6,y+app.scroll*height/app.panelHeight,3.5,length},0xb1beb9,2);
    }
    cairo_restore(pen);
}

static void toolbar(double width, double height, double left) {
    fill({0,0,width,65},paper);
    line(0,64.5,width,64.5,edge);
    drawMark(22,16,33);
    label("House Planner",65,32,19,ink,true);
    line(222,17,222,47,edge);
    if (app.field==ProjectName) field({238,12,178,40},ProjectName,nullptr,0,nullptr,app.plan.name);
    else {
        double nameWidth=fmin(144,textWidth(app.plan.name,15,true));
        label(app.plan.name,245,32,15,ink,true,0,144);
        icon(PencilIcon,260+nameWidth,32,muted,15);
        target({235,11,nameWidth+45,41},EditField,ProjectName);
        if (width>1070) {
            icon(CheckIcon,296+nameWidth,32,app.saved ? pine : muted,15);
            label(app.saved ? "Saved" : "Local plan",309+nameWidth,32,12.5,muted);
        }
    }
    button({width-226,14,36,36},undoCount ? Undo : None,0,UndoIcon,nullptr,false,false,false,"Undo");
    button({width-186,14,36,36},redoCount ? Redo : None,0,RedoIcon,nullptr,false,false,false,"Redo");
    line(width-138,19,width-138,45,edge);
    button({width-118,13,99,38},Export,0,ExportIcon,"Export",false,true);

    double floorWidth=fmin(93.,(width-left-243)/app.plan.floors);
    Rect levels={left+23,86,app.plan.floors*floorWidth+50,44};
    card(levels,12);
    for (int i=0;i<app.plan.floors;++i) {
        Rect r={levels.x+5+i*floorWidth,levels.y+5,floorWidth,34};
        button(r,ChangeFloor,i,NoIcon,levelName(i),app.level==i);
    }
    button({right(levels)-41,levels.y+5,35,34},NewFloor,0,AddIcon,nullptr,false,false,false,"Add a floor");

    Rect layer={width-111,86,88,44};
    if (app.level>0) { layer.x-=42; layer.w+=42; }
    card(layer,12);
    button({layer.x+4,layer.y+4,38,36},ToggleGrid,0,GridIcon,nullptr,app.grid,false,false,"Show grid");
    button({layer.x+46,layer.y+4,38,36},ToggleFurniture,0,EyeIcon,nullptr,app.furniture,false,false,"Show furniture");
    if (app.level>0) button({layer.x+88,layer.y+4,38,36},ToggleBelow,0,FloorIcon,nullptr,app.below,false,false,"Show the floor below");

    Rect tools={left+23,height-69,228,47};
    card(tools,12);
    button({tools.x+5,tools.y+5,37,37},SelectTool,0,ArrowIcon,nullptr,!app.hand && app.placing==kindCount,false,false,"Select");
    button({tools.x+45,tools.y+5,37,37},HandTool,0,HandIcon,nullptr,app.hand,false,false,"Move view");
    line(tools.x+91,tools.y+10,tools.x+91,tools.y+37,edge);
    button({tools.x+100,tools.y+5,122,37},SpacesTab,0,AddIcon,"Add space",false,true);
    Rect zoom={width-205,height-69,182,47};
    card(zoom,12);
    button({zoom.x+5,zoom.y+5,35,37},ZoomOut,0,MinusIcon,nullptr);
    char value[20];
    snprintf(value,sizeof(value),"%.0f%%",app.zoom*100);
    label(value,zoom.x+66,midY(zoom),13,ink,true,.5);
    button({zoom.x+93,zoom.y+5,35,37},ZoomIn,0,AddIcon,nullptr);
    line(zoom.x+133,zoom.y+10,zoom.x+133,zoom.y+37,edge);
    button({zoom.x+140,zoom.y+5,37,37},Fit,0,FitIcon,nullptr,false,false,false,"Fit plot");
}

void render(int width, int height) {
    app.targetCount=0;
    double left=width>=1300 ? 304 : 278;
    app.view.canvas={left,65,width-left,height-65.};
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_ROUND);
    drawPlan();
    drawPanel(0,65,left,height-65);
    toolbar(width,height,left);
    if (app.drag==NoDrag && !app.confirmation && app.hoverSince && now()-app.hoverSince>=450) {
        Target t=hit(app.mouse);
        if (t.tip) {
            double w=textWidth(t.tip,12,true)+18;
            Rect tip={limit(midX(t.r)-w/2,7,width-w-7),bottom(t.r)+8,w,27};
            if (bottom(tip)>height-6) tip.y=t.r.y-36;
            fill(tip,ink,7);
            label(t.tip,midX(tip),midY(tip),12,paper,true,.5);
        }
    }
    const char *message=app.messageUntil>now() ? app.message : nullptr;
    char instruction[128];
    if (!message && app.linkSource) message="Select another space on this floor or a different floor. Esc cancels.";
    if (!message && app.placing!=kindCount) {
        snprintf(instruction,sizeof(instruction),"%s  ·  Click to place or drag to set the size. Esc cancels.",types[app.placing].name);
        message=instruction;
    }
    if (message) {
        double w=fmin(width-left-46,textWidth(message,13,true)+38);
        Rect toast={midX(app.view.canvas)-w/2,height-124.,w,38};
        fill(toast,app.messageUntil>now() && app.error ? warning : ink,10);
        label(message,midX(toast),midY(toast),13,paper,true,.5,w-20);
    }
    if (app.confirmation) {
        app.targetCount=0;
        fill({0,0,(double)width,(double)height},ink,0,.25);
        Rect r={width*.5-199,height*.5-90,398,180};
        card(r,16);
        bool all=app.confirmation==StartOver;
        bool drop=app.confirmation==DeleteFloor;
        label(all ? "Start with an empty plot?" : drop ? "Remove this floor?" : "Clear this floor?",r.x+23,r.y+32,19,ink,true);
        label(all ? "Remove all floors and spaces. Keep the plot." : drop ? "The floors above it will move down one level." : "Remove the spaces on this floor and their links.",r.x+23,r.y+69,14);
        label("You can undo this.",r.x+23,r.y+92,13,muted);
        button({r.x+178,r.y+122,92,38},Cancel,0,NoIcon,"Cancel",false,false,true);
        button({r.x+280,r.y+122,95,38},Confirm,0,NoIcon,drop ? "Remove" : "Clear",false,true);
    }
}
