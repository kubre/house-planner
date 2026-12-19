#include "planner.h"
#include "fittings.h"

const char *furnishingTitle(Kind kind) {
    if (kind==Kitchen) return "Kitchen design";
    if (kind==Bath) return "Toilet & bath";
    if (kind==Garden) return "Garden design";
    if (kind==Parking) return "Parking layout";
    if (kind==Gym) return "Gym equipment";
    if (deck(kind)) return "Outdoor furniture";
    return "Furnish room";
}

static Rect optionCell(Rect row,int i,int count,double gap=6) {
    double step=(row.w+gap)/count;
    return {row.x+i*step,row.y,step-gap,row.h};
}

static bool optionFrame(Rect r,Action action,int value,bool selected) {
    bool hover=contains(r,app.mouse);
    fill(r,selected ? mint : hover ? 0xf1f6f7 : paper,4);
    border(inset(r,.5),hover || selected ? pine : edge,selected ? 1.65 : 1,4);
    target(r,action,value);
    return hover || selected;
}

static void designOption(Rect r,const Space &room,const Choice &choice) {
    bool fits=configurationFits(choice.configuration,room.bounds);
    bool active=optionFrame(r,ChooseConfiguration,choice.configuration,room.decor.layout==choice.configuration);
    bool automatic=choice.configuration==Automatic;
    double h=r.h-22;
    if (h>=16) {
        if (automatic) icon(FitIcon,midX(r),r.y+h*.5+1,active ? pine : muted,fmin(22,h));
        else {
            double w=fmax(choice.width,types[room.kind].width);
            double d=fmax(choice.depth,types[room.kind].depth);
            if (room.kind==Bath) {w=8;d=9;}
            if (room.kind==Kitchen) {w=13;d=11;}
            double scale=fmin(h/d,(r.w-9)/w);
            Rect frame={midX(r)-w*scale*.5,r.y+3,w*scale,d*scale};
            fill(frame,room.kind==Garden ? types[Garden].fill : 0xeeeae2,1);
            Decor style=room.decor;
            style.layout=choice.configuration;
            drawContents(room.kind,frame,scale,0,style);
            border(frame,0x6f8183,.85,1);
        }
    }
    if (!fits) {
        fill(inset(r,2),paper,2,.59);
        icon(LockIcon,right(r)-10,r.y+10,muted,11);
    }
    label(choice.name,midX(r),h>=16 ? bottom(r)-10 : midY(r),12,!fits ? muted : active ? pine : ink,true,.5,r.w-6);
}

static void heading(Rect r,const char *name,const char *value=nullptr) {
    label(name,r.x,midY(r),12.5,muted,true);
    if (value) label(value,right(r),midY(r),12.5,pine,true,1,r.w*.6);
}

static double arrangements(Rect panel,const Space &room,bool compact) {
    int n=0;
    const Choice *list=choices(room.kind,n);
    if (!n) return panel.y;
    double y=panel.y;
    int turn=roomTurn(room);
    double width=turn%2 ? room.bounds.h : room.bounds.w;
    double depth=turn%2 ? room.bounds.w : room.bounds.h;
    Fittings set=fittings(room.kind,room.decor,width,depth);
    bool bath=room.kind==Bath;
    if (!compact) {
        heading({panel.x,y,panel.w,25},bath ? "BATHING" : room.kind==Kitchen ? "COUNTERS" : "LAYOUT",configurationName(set.layout));
        y+=29;
    }
    int columns=compact && bath ? n : 3;
    int rows=(n+columns-1)/columns;
    double step=compact ? (bath ? 63 : 70) : bath ? 52 : 68;
    for (int i=0;i<n;++i)
        designOption(optionCell({panel.x,y+(i/columns)*step,panel.w,step-5},i%columns,columns,4),room,list[i]);
    y+=step*rows;
    if (bath) {
        const char *names[]={"Western","Wall hung","Indian squat","Smart"};
        heading({panel.x,y,panel.w,26},"TOILET",names[room.decor.toilet]);
        y+=28;
        for (int i=0;i<toiletCount;++i) {
            Rect r=optionCell({panel.x,y+(i/2)*(compact ? 43. : 40.),panel.w,compact ? 39. : 36.},i%2,2);
            bool active=optionFrame(r,ChooseToilet,i,room.decor.toilet==i);
            Color stroke=active ? pine : muted;
            double x=r.x+16,c=midY(r);
            if (i==SquatPan) {
                border({x-9,c-9,18,18},stroke,1.25,3);
                border({x-3,c-7,6,14},stroke,1.2,3);
                for (int j=0;j<4;++j) {
                    line(x-7,c-5+3*j,x-5,c-5+3*j,stroke);
                    line(x+5,c-5+3*j,x+7,c-5+3*j,stroke);
                }
            } else {
                border({x-6,c-6,12,15},stroke,1.3,5);
                border({x-3.5,c-3.5,7,10},stroke,1.1,4);
                if (i!=WallHung) {fill({x-7,c-10,14,5},paper,1);border({x-7,c-10,14,5},stroke,1.1,1);}
                if (i==Washlet) line(x+8,c-3,x+8,c+2,stroke,2);
            }
            label(names[i],r.x+32,c,12.4,active ? pine : ink,true,0,r.w-36);
        }
        y+=compact ? 86 : 80;
    }
    return y+6;
}

static double paletteOptions(Rect r,const Decor &style,bool compact) {
    double y=r.y;
    if (!compact) {
        heading({r.x,y,r.w,27},"COLOURS & MATERIALS",materials[style.palette].name);
        y+=29;
    }
    double step=compact ? 75 : 55;
    for (int i=0;i<paletteCount;++i) {
        const Materials &m=materials[i];
        Rect b=optionCell({r.x,y+i/3*step,r.w,step-5},i%3,3);
        bool active=optionFrame(b,ChoosePalette,i,style.palette==i);
        Rect swatch={b.x+5,b.y+5,b.w-10,b.h-26};
        fill(swatch,m.cabinet,2);
        fill({swatch.x+swatch.w*.52,swatch.y,swatch.w*.48,swatch.h},m.tiles);
        fill({swatch.x+swatch.w*.75,swatch.y,swatch.w*.25,swatch.h},m.accent);
        fill({swatch.x,swatch.y,swatch.w,swatch.h*.17},m.surface);
        if (style.palette==i) {
            circle(right(swatch)-9,midY(swatch),7,pine);
            icon(CheckIcon,right(swatch)-9,midY(swatch),paper,12);
        }
        label(m.name,midX(b),bottom(b)-11,12.3,active ? pine : ink,true,.5,b.w-6);
    }
    return y+2*step+2;
}

static void samples(Rect r,const Space &room,bool paint,bool compact) {
    const char *floors[]={"Default","Oak","Walnut","Stone","Marble","Terrazzo"};
    const char *paints[]={"Default","Chalk","Sand","Celadon","Mist","Rose"};
    int selected=paint ? (int)room.decor.paint : (int)room.decor.floor;
    int count=paint ? (int)paintCount : (int)flooringCount;
    heading({r.x,r.y,r.w,24},paint ? "WALL PAINT" : "FLOORING",paint ? paints[selected] : floors[selected]);
    for (int i=0;i<count;++i) {
        Rect b=optionCell({r.x,r.y+24,r.w,compact ? 51. : 37.},i,count,4);
        optionFrame(b,paint ? ChoosePaint : ChooseFlooring,i,i==selected);
        Rect c=inset(b,4);
        Color tone=paint ? paintColors[i] : floorColors[i];
        if (!i) {
            Space original=room;
            original.decor.paint=StandardPaint;
            original.decor.floor=StandardFloor;
            tone=paint ? wallPaint(original) : floorMaterial(original);
        }
        fill(c,tone,2);
        if (!paint) {
            if (i==DarkOak || i==LightOak) {
                for (int k=1;k<4;++k) line(c.x+k*c.w/4,c.y,c.x+k*c.w/4,bottom(c),0x583a1d,.87,.45);
                line(c.x,midY(c),c.x+c.w/4,midY(c),0x583a1d,.73,.5);
                line(midX(c),c.y+c.h*.73,c.x+c.w*.75,c.y+c.h*.73,0x583a1d,.73,.5);
            } else if (i==Terrazzo) {
                for (int j=0;j<20;++j) circle(midX(c)+sin(j*8)*c.w*.42,midY(c)+sin(j*5.6)*c.h*.43,1.1,j%2 ? 0x596b6d : 0xf5eae1);
            } else if (i==Marble) {
                line(c.x,c.y+c.h*.19,midX(c),midY(c),0xbdc3c2,1);
                line(midX(c),midY(c),right(c),bottom(c)-1,0xc4caca,1.6);
            }
        }
        if (i==selected) {circle(midX(c),midY(c),8,pine);icon(CheckIcon,midX(c),midY(c),paper,12);}
    }
}

static void roomPlan(const Plan &plan,const Space &room) {
    Rect r=app.view.canvas;
    double padding=app.touch ? 40 : 80;
    double scale=fmin((r.w-padding*2)/room.bounds.w,(r.h-padding*2)/room.bounds.h)*app.modelZoom;
    Rect floor={midX(r)-room.bounds.w*scale*.5+app.modelOffset.x,midY(r)-room.bounds.h*scale*.5+app.modelOffset.y,
                room.bounds.w*scale,room.bounds.h*scale};
    app.view.scale=scale;
    app.view.origin={floor.x-room.bounds.x*scale,floor.y-room.bounds.y*scale};
    cairo_save(pen);clip(r);
    fill(r,canvas);
    fill(floor,floorMaterial(room));
    drawContents(room.kind,floor,scale,room.turns,room.decor);
    double thickness=limit(.29*scale,2.4,11);
    border(floor,0x465354,thickness);
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        if (link.a!=room.id && link.b!=room.id) continue;
        const Space &other=plan.spaces[findSpace(plan,link.a==room.id ? link.b : link.a)];
        if (other.floor!=room.floor) continue;
        Opening door=opening(room,other);
        if (!door.width) continue;
        Point p=screen(door.center);
        double h=door.width*scale*.5;
        if (door.vertical) line(p.x,p.y-h,p.x,p.y+h,paper,thickness+2);
        else line(p.x-h,p.y,p.x+h,p.y,paper,thickness+2);
    }
    char text[64];
    snprintf(text,sizeof(text),"%.2f %s",room.bounds.w*unit(plan),lengthUnit());
    label(text,midX(floor),floor.y-19,13.5,ink,true,.5);
    cairo_translate(pen,floor.x-20,midY(floor));cairo_rotate(pen,-pi*.5);
    snprintf(text,sizeof(text),"%.2f %s",room.bounds.h*unit(plan),lengthUnit());
    label(text,0,0,13.5,ink,true,.5);
    cairo_restore(pen);
}

static void roomPanel(Rect panel,const Space &s,bool compact) {
    fill(panel,paper);
    Rect content=inset(panel,compact ? 10 : 17);
    double x=content.x,y=content.y,w=content.w;
    int available;
    bool options=choices(s.kind,available)!=nullptr;
    int category=app.room.category;
    if (!options && category==0) category=1;
    if (compact) {
        int n=options ? 3 : 2;
        const char *names[]={"Layout","Colours","Finishes"};
        for (int i=0;i<n;++i) {
            int index=options ? i : i+1;
            button(optionCell({x,y,w,40},i,n),RoomCategory,index,NoIcon,names[index],category==index,false,true);
        }
        y+=49;
    } else {
        label(furnishingTitle(s.kind),x,y+11,18,ink,true,0,w);
        y+=37;
    }
    if (options && (!compact || category==0)) y=arrangements({x,y,w,0},s,compact);
    if (!compact || category==1) y=paletteOptions({x,y,w,0},s.decor,compact);
    if (!compact || category==2) {
        samples({x,y,w,0},s,false,compact);
        y+=compact ? 84 : 66;
        samples({x,y,w,0},s,true,compact);
    }
}

void drawRoomEditor(double width,double height) {
    const Plan &plan=walkPlan();
    int index=findSpace(plan,app.room.id);
    if (index<0) return;
    const Space &s=plan.spaces[index];
    bool compact=app.touch || height<670;
    bool portrait=app.touch && width<615 && width<height;
    double side=portrait ? 0 : compact ? fmin(312,width*.43) : 306;
    double header=app.touch ? 49 : 46;
    double top=app.touch && !portrait ? 0 : header;
    Rect panel=portrait ? Rect{0,height-250,width,250} : Rect{0,top,side,height-top};
    double rightWidth=width-side;
    Rect strip={side,header,rightWidth,45};
    double base=portrait ? panel.y : height;
    Rect frame={side,bottom(strip),rightWidth,base-bottom(strip)};
    app.view.canvas=frame;
    if (app.room.flat) roomPlan(plan,s);
    else drawModel(plan,s.floor,FloorCutaway);
    if (app.touch) {
        fill({side,0,rightWidth,header},graphite);
        label(spaceName(s),side+13,header*.5,16,paper,true,0,rightWidth-200);
    } else {
        commandBar(width,"Interiors");
        label(spaceName(s),side+17,23,15,paper,true,0,rightWidth-413);
    }
    commandButton({width-177,3,42,header-6},canUndo() ? Undo : None,UndoIcon,nullptr);
    commandButton({width-134,3,42,header-6},canRedo() ? Redo : None,RedoIcon,nullptr);
    commandButton({width-86,6,78,header-12},LeaveRoom,CheckIcon,"Done",false,true);
    fill(strip,paper);
    line(side,bottom(strip)-.5,width,bottom(strip)-.5,edge);
    double split=width-(app.touch ? 200 : 264);
    if (app.touch) {
        button({side+4,header+3,split-side-9,39},Rotate,0,RotateIcon,"Turn",false,false,true);
    } else {
        char info[128];
        snprintf(info,sizeof(info),"%s    /    %.2f × %.2f %s    /    %.2f %s",levelName(s.floor),
                 s.bounds.w*unit(plan),s.bounds.h*unit(plan),lengthUnit(),area(s.bounds)*squareUnit(plan),areaUnit());
        label(info,side+17,midY(strip),13,muted,true,0,split-side-28);
    }
    double step=(width-split-8)/3;
    button({split,header+4,step-4,37},RoomPlan,0,app.touch ? NoIcon : PlotIcon,"Plan",app.room.flat,false,true);
    button({split+step,header+4,step-4,37},RoomModel,0,app.touch ? NoIcon : CubeIcon,"3D",!app.room.flat,false,true);
    button({split+2*step,header+4,step-4,37},EnterWalk,0,app.touch ? NoIcon : EyeIcon,"Walk",false,true);
    if (!app.touch) {
        double y=base-49;
        button({side+12,y,108,36},Rotate,0,RotateIcon,"Turn layout",false,false,true);
        button({width-133,y,36,36},ZoomOut,0,MinusIcon,nullptr,false,false,true);
        button({width-93,y,36,36},ZoomIn,0,AddIcon,nullptr,false,false,true);
        button({width-53,y,40,36},Fit,0,FitIcon,nullptr,false,false,true);
        if (rightWidth>645) label(app.room.flat ? "Scroll to zoom" : "Drag to orbit    /    Scroll to zoom",midX(frame),y+18,12,muted,false,.5);
    } else button({width-52,base-48,42,40},Fit,0,FitIcon,nullptr,false,false,true);
    bool hasNext=false;
    for (int i=0;i<plan.spaces.count;++i) {
        if (plan.spaces[i].floor==s.floor && i!=index && plan.spaces[i].kind!=Stairs) {hasNext=true;break;}
    }
    if (hasNext) {
        double size=app.touch ? 39 : 35;
        for (int k=0;k<2;++k) {
            Rect b={k ? width-size-8 : frame.x+8,midY(frame)-size*.5,size,size};
            button(b,NextRoom,k ? 1 : -1,NoIcon,nullptr,false,false,true,k ? "Next room" : "Previous room");
            cairo_save(pen);cairo_translate(pen,midX(b),midY(b));cairo_rotate(pen,k ? -pi*.5 : pi*.5);
            icon(ChevronIcon,0,0,pine,17);cairo_restore(pen);
        }
    }
    if (app.room.proposal!=Automatic) {
        double w=fmin(frame.w-12,446);
        bool stack=w<390;
        Rect bar={midX(frame)-w*.5,frame.y+6,w,stack ? 90. : 56.};
        fill(bar,graphite,4,.97);
        Rect offer={stack ? bar.x+8 : right(bar)-135,stack ? bar.y+41 : bar.y+7,stack ? w-16 : 128,42};
        button(offer,EnlargeRoom,0,NoIcon,"Make room",false,true);
        label(app.message,bar.x+14,bar.y+(stack ? 21 : 28),13,paper,true,0,w-(stack ? 24 : 156));
    } else if (app.messageUntil>now()) {
        double w=fmin(frame.w-16,textWidth(app.message,13,true)+28);
        fill({midX(frame)-w/2,frame.y+8,w,35},app.error ? warning : graphite,4,.96);
        label(app.message,midX(frame),frame.y+25,13,paper,true,.5,w-12);
    } else if (s.decor.layout!=Automatic && !configurationFits(s.decor.layout,s.bounds)) {
        char text[124];
        snprintf(text,sizeof(text),"%s no longer fits. Showing Auto.",configurationName(s.decor.layout));
        double w=fmin(frame.w-16,textWidth(text,13,true)+28);
        fill({midX(frame)-w/2,frame.y+8,w,35},warning,4,.96);
        label(text,midX(frame),frame.y+25,13,paper,true,.5,w-12);
    }
    roomPanel(panel,s,compact);
    if (portrait) line(0,panel.y,width,panel.y,edge);
    else line(side-.5,top,side-.5,height,edge);
}
