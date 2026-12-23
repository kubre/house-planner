#include "planner.h"
#include "model.h"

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
    Fittings set=roomFittings(walkPlan(),room);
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
    if (app.touch && enclosed(room)) {r.y+=44;r.h-=44;}
    double scale=fmin((r.w-padding*2)/room.bounds.w,(r.h-padding*2)/room.bounds.h)*app.modelZoom;
    Rect floor={midX(r)-room.bounds.w*scale*.5+app.modelOffset.x,midY(r)-room.bounds.h*scale*.5+app.modelOffset.y,
                room.bounds.w*scale,room.bounds.h*scale};
    app.view.scale=scale;
    app.view.origin={floor.x-room.bounds.x*scale,floor.y-room.bounds.y*scale};
    cairo_save(pen);clip(app.view.canvas);
    fill(app.view.canvas,canvas);
    fill(floor,floorMaterial(room));
    Rect handles={};
    drawContents(plan,room,floor,scale);
    if (app.room.item) {
        Fittings set=roomFittings(walkPlan(),room);
        int index=app.room.item-1;
        if (index<set.count) {
            Rect item=turnBounds(room.bounds,set.pieces[index].bounds,roomTurn(room));
            Rect selected=screenRect(item);
            Color tone=app.blocked ? warning : pine;
            border(inset(selected,-2),tone,2.5,2);
            if (sizeLimits(set.pieces[index].article).maximum.width) handles=inset(selected,-2);
            Clearance distances[4];
            clearances(room,set,index,distances);
            for (int i=0;i<4;++i) {
                bool horizontal=i%2;
                double length=distances[i].gap*scale;
                if (length<2) continue;
                double u=i==LeftSide ? selected.x-length : i==RightSide ? right(selected) :
                         i==BackSide ? selected.y-length : bottom(selected);
                double at=distances[i].axis*scale+(horizontal ? app.view.origin.y : app.view.origin.x);
                double center=u+length*.5;
                char distance[40];
                shortDistance(distance,sizeof(distance),distances[i].gap,plan.metric);
                cairo_save(pen);
                cairo_translate(pen,horizontal ? center : at,horizontal ? at : center);
                if (!horizontal) cairo_rotate(pen,-pi*.5);
                line(-length*.5,0,length*.5,0,tone,1.2);
                for (int k=-1;k<=1;k+=2) line(k*length*.5,-3,k*length*.5,3,tone,1.3);
                double span=textWidth(distance,12.2,true)+9;
                if (length>=span+5) {
                    fill({-span/2,-9,span,18},paper,3,.94);
                    label(distance,0,0,12.2,tone,true,.5);
                }
                cairo_restore(pen);
            }
        }
    }
    double thickness=fmax(2,mm(plan.appearance.partitionMM)*scale);
    if (room.wallFree) dash(6,4);
    if (!enclosed(room)) border(floor,0x465354,1.5);
    if (room.wallFree) dash();
    if (enclosed(room)) {
        RoomWall walls[4];
        Opening entry={};
        bool front=!room.floor && frontEntry(plan,entry)==room.id;
        roomWalls(plan,room,front ? &entry : nullptr,walls,true);
        if (room.kind==Bath) drawShower(room,walls,scale,true);
        int side=app.room.category==DecorTab ? app.room.decorSide : app.room.wallRoom ? -1 : app.room.windowSide;
        drawWindowMarks(room.bounds,scale,walls,side,app.ruler.active || app.exporting ? 0 : room.id);
    }
    auto gap=[&](Opening door) {
        Point p=screen(door.center);
        double h=door.width*scale*.5;
        bool blocked=app.room.obstruction>=0 && hypot(door.center.x-app.room.obstructedDoor.center.x,
                                                      door.center.y-app.room.obstructedDoor.center.y)<epsilon;
        Color c=blocked ? warning : paper;
        if (door.vertical) line(p.x,p.y-h,p.x,p.y+h,c,thickness+2);
        else line(p.x-h,p.y,p.x+h,p.y,c,thickness+2);
        if (blocked) {circle(p.x,p.y,11,warning);label("!",p.x,p.y,15,paper,true,.5);}
    };
    Opening entrance;
    if (!room.floor && frontEntry(plan,entrance)==room.id) {
        gap(entrance);
        if (app.room.entrance && app.room.windowSide==entrance.side) {
            Point p=screen(entrance.center);
            double half=entrance.width*scale*.5;
            double x=entrance.vertical ? 0 : half,y=entrance.vertical ? half : 0;
            line(p.x-x,p.y-y,p.x+x,p.y+y,highlight,thickness*.65);
        }
        if (!app.ruler.active && !app.exporting) entranceTarget(entrance,scale,room.id);
    }
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        if (link.a!=room.id && link.b!=room.id) continue;
        const Space &other=plan.spaces[findSpace(plan,link.a==room.id ? link.b : link.a)];
        if (other.floor!=room.floor || (!enclosed(room) && !enclosed(other))) continue;
        Opening door=opening(plan,room,other,link.door);
        if (!door.width) continue;
        gap(door);
        if (app.exporting || app.ruler.active) continue;
        Point p=screen(door.center);
        double half=door.width*scale*.5;
        double x=door.vertical ? 0 : half,y=door.vertical ? half : 0;
        bool selected=app.wall.first==room.id && app.wall.second==other.id;
        if (selected) line(p.x-x,p.y-y,p.x+x,p.y+y,highlight,thickness*.75);
        double radius=app.touch ? 15 : 8;
        target({p.x-fmax(radius,x),p.y-fmax(radius,y),2*fmax(radius,x),2*fmax(radius,y)},
               selected ? DoorHandle : PickDoorway,other.id,selected ? "Drag along this wall" : "Edit doorway");
    }
    if (handles.w>0) {
        double radius=app.touch ? 6 : 5;
        for (int i=0;i<4;++i) {
            if (i!=3 && fmin(handles.w,handles.h)<radius*4) continue;
            double x=i%2 ? right(handles) : handles.x,y=i/2 ? bottom(handles) : handles.y;
            Rect knob={x-radius,y-radius,radius*2,radius*2};
            if (!contains(app.view.canvas,{x,y})) continue;
            fill(knob,paper,2);
            border(knob,app.blocked ? warning : pine,2.2,2);
            double touch=app.touch ? fmin(16,fmin(handles.w,handles.h)*.38) : 9;
            target({x-touch,y-touch,2*touch,2*touch},ItemHandle,i+1,"Drag to resize the item");
        }
    }
    char text[64];
    Rect size=roomMeasurement(room);
    shortDistance(text,sizeof(text),size.w,plan.metric);
    label(text,midX(floor),floor.y-19,13.5,ink,true,.5);
    cairo_translate(pen,floor.x-20,midY(floor));cairo_rotate(pen,-pi*.5);
    shortDistance(text,sizeof(text),size.h,plan.metric);
    label(text,0,0,13.5,ink,true,.5);
    cairo_restore(pen);
}

static const char *collections[]={"Bedroom","Seating","Dining","Office","Decor","Home gym","Plants","Outdoor","Laundry","Vehicles","Roof"};

static void productPicture(Rect frame,Article article,Palette colour,ItemSize item) {
    double scale=fmin((frame.w-3)/item.width,(frame.h-3)/item.depth);
    if (scale<=0) return;
    cairo_save(pen);
    clip(frame);
    cairo_translate(pen,midX(frame)-item.width*scale*.5,midY(frame)-item.depth*scale*.5);
    cairo_scale(pen,scale,scale);
    productPlan(article,materials[colour],item);
    cairo_restore(pen);
}

static void productSize(char *text,int length,ItemSize p) {
    const Plan &plan=walkPlan();
    if (plan.metric) snprintf(text,length,"%.0f × %.0f mm",p.width*304.8,p.depth*304.8);
    else sizeText(text,length,p.width,p.depth);
}

static void cataloguePanel(Rect r,const Space &room,bool compact) {
    RoomEditor &v=app.room;
    double x=r.x,w=r.w,y=r.y;
    int groups=enclosed(room) ? Rooftop : collectionCount;
    const char *heading=v.swap ? "Swap furniture" : "Add furniture";
    label(heading,x,y+18,16,ink,true,0,w-85);
    button({right(r)-66,y,66,37},CloseCatalogue,0,NoIcon,"Back",false,false,true);
    y+=43;
    if (!compact || v.collections) {
        int columns=compact ? 3 : 2;
        double stride=compact ? 45 : 35;
        for (int i=0;i<groups;++i) {
            Rect cell=optionCell({x,y+i/columns*stride,w,stride-4},i%columns,columns,4);
            button(cell,SelectCollection,i,NoIcon,collections[i],v.collection==i,false,true);
        }
        if (compact) {
            Rect back=optionCell({x,y+3*stride,w,stride-4},2,3,4);
            button(back,ShowCollections,0,NoIcon,"Return",false,true);
            return;
        }
        y+=(groups+1)/2*stride+10;
    } else {
        button({x,y,42,40},SelectCollection,(v.collection+groups-1)%groups,NoIcon,"‹",false,false,true);
        button({x+47,y,w-94,40},ShowCollections,0,ChevronIcon,collections[v.collection],true,false,true);
        button({right(r)-42,y,42,40},SelectCollection,(v.collection+1)%groups,NoIcon,"›",false,false,true);
        y+=46;
    }
    int columns=compact ? 3 : 2;
    double step=fmin(compact ? 86 : 113,(bottom(r)-y)/(compact ? 2 : 3));
    int cell=0;
    for (int i=SingleFrame;i<articleCount;++i) {
        Article article=(Article)i;
        const Product &p=product(article);
        if (p.group!=v.collection) continue;
        Rect b=optionCell({x,y+step*(cell/columns),w,step-5},cell%columns,columns,5);
        bool active=optionFrame(b,PlaceFurniture,i,false);
        bool details=b.h>82;
        productPicture({b.x+4,b.y+4,b.w-8,b.h-(details ? 47 : 27)},article,room.decor.palette,standardSize(article));
        label(p.name,midX(b),bottom(b)-(details ? 29 : 12),12.4,active ? pine : ink,true,.5,b.w-5);
        if (details) {
            char size[60];productSize(size,sizeof(size),standardSize(article));
            label(size,midX(b),bottom(b)-12,11.6,muted,false,.5,b.w-4);
        }
        ++cell;
    }
    if (!compact) {
        double y0=y+step*3;
        if (bottom(r)-y0>52) {
            label(v.swap ? "Select a new piece." : "Choose a piece, then drag it in the room.",x,y0+16,12.5,muted,false,0,w);
            if (!v.swap) button({x,y0+37,w,37},ClearFurniture,0,TrashIcon,"Empty room",false,false,true);
        }
    }
}

static void itemSizePanel(Rect r,const Fitting &piece,bool compact) {
    ItemSize size=itemSize(piece);
    double x=r.x,y=r.y,w=r.w;
    if (!compact) {
        heading({x,y,w,28},"FURNITURE SIZE",walkPlan().metric ? "50 mm step" : "2 in step");
        y+=35;
    }
    for (int i=0;i<2;++i) {
        double buttonWidth=fmin(44,w*.16);
        double left=x+fmin(66,w*.23);
        label(i ? "Depth" : "Width",x,y+21,13,ink,true,0,left-x-4);
        button({left,y,buttonWidth,42},AdjustItemSize,-i-1,MinusIcon,nullptr,false,false,true);
        button({x+w-buttonWidth,y,buttonWidth,42},AdjustItemSize,i+1,AddIcon,nullptr,false,false,true);
        itemLengthField({left+buttonWidth+4,y,x+w-left-2*buttonWidth-8,42},i ? ItemDepth : ItemWidth,i ? size.depth : size.width);
        y+=49;
    }
    button({x,y,w,41},AdjustItemSize,0,UndoIcon,"Restore catalogue size",false,false,true);
    y+=51;
    const Product &item=product(piece.article);
    bool chairs=item.group==DiningRoom || piece.article==OutdoorTable || piece.article==Desk || piece.article==WritingTable;
    label(chairs ? "The size includes the chair space." : "Select a length to enter an exact size.",x,y+10,12.5,muted,false,0,w);
}

void drawFurniturePanel(Rect r,const Space &room,bool compact) {
    if (app.room.catalogue) {cataloguePanel(r,room,compact);return;}
    Fittings set=roomFittings(walkPlan(),room);
    int index=app.room.item-1;
    if (index<0 || index>=set.count) return;
    const Fitting &piece=set.pieces[index];
    Article article=piece.article;
    Palette palette=piece.colour==paletteCount ? room.decor.palette : piece.colour;
    double x=r.x,y=r.y,w=r.w;
    bool adjustable=sizeLimits(article).maximum.width>0;
    double labelWidth=w-(adjustable ? 146 : 68);
    label(product(article).name,x,y+11,17,ink,true,0,labelWidth);
    char size[52];
    productSize(size,sizeof(size),itemSize(piece));
    label(size,x,y+32,12.9,muted,true,0,labelWidth);
    if (adjustable) button({right(r)-140,y,72,40},ShowItemSize,0,NoIcon,app.room.sizing ? "Back" : "Size",app.room.sizing,false,true);
    button({right(r)-62,y,62,40},DeselectFurniture,0,NoIcon,"Done",false,true);
    y+=51;
    if (!compact) {
        fill({x,y,w,136},canvas,3);
        productPicture({x+13,y+9,w-26,118},article,palette,itemSize(piece));
        y+=149;
    }
    if (app.room.sizing && adjustable) {
        itemSizePanel({x,y,w,bottom(r)-y},piece,compact);
        if (compact) return;
        y+=206;
    } else {
        const char *names[]={"Turn","Swap","Copy","Remove"};
        const Action change[]={TurnFurniture,SwapFurniture,CopyFurniture,RemoveFurniture};
        const Icon marks[]={RotateIcon,RotateIcon,CopyIcon,TrashIcon};
        int columns=compact ? 4 : 2;
        for (int i=0;i<4;++i) {
            Rect cell=optionCell({x,y+48*(i/columns),w,42},i%columns,columns,5);
            button(cell,change[i],0,compact ? NoIcon : marks[i],names[i],false,false,true);
        }
        y+=compact ? 48 : 104;
        if (!compact) {heading({x,y,w,27},"ITEM COLOUR",materials[palette].name);y+=32;}
        for (int i=0;i<paletteCount;++i) {
            Rect b=optionCell({x,y,w,compact ? 43. : 54.},i,paletteCount,4);
            optionFrame(b,FinishFurniture,i,i==piece.colour);
            Rect tile=inset(b,4);
            fill(tile,materials[i].cabinet,2);
            fill({tile.x,midY(tile),tile.w,tile.h*.5},materials[i].textile,2);
            if (i==piece.colour) {circle(midX(tile),midY(tile),8,pine);icon(CheckIcon,midX(tile),midY(tile),paper,12);}
        }
        y+=compact ? 48 : 62;
        double half=(w-6)*.5;
        button({x,y,half,42},FinishFurniture,paletteCount,NoIcon,"Match room",piece.colour==paletteCount,false,true);
        button({x+half+6,y,half,42},AddFurniture,0,AddIcon,"Add item",false,false,true);
        y+=52;
        if (bottom(r)-y>=25)
            label(app.room.flat ? (adjustable ? "Drag a corner to resize the item." : "Gaps stop at the nearest object or wall.") : "Drag a piece to move it. Drag the floor to turn.",x,y+12,12.5,muted,false,0,w);
    }
    if (!compact) {
        y+=41;
        label("CLEAR SPACE",x,y+9,12,muted,true);
        Clearance distances[4];
        clearances(room,set,index,distances);
        const char *sides[]={"Back","Right","Front","Left"};
        for (int i=0;i<4;++i) {
            char value[46];shortDistance(value,sizeof(value),distances[i].gap,walkPlan().metric);
            Rect cell=optionCell({x,y+23+i/2*29,w,27},i%2,2,18);
            label(sides[i],cell.x,midY(cell),12,muted,true);
            label(value,right(cell),midY(cell),12.3,ink,true,1);
        }
    }
}

static void fittingPicture(Rect r,Action action,int value,const Decor &style) {
    double x=midX(r),y=midY(r);
    Color wood=materials[style.palette].cabinet,metal=hardwareColor(style.metal,style.palette);
    if (action==ChooseFront) {
        double w=fmin(r.w-4,r.h*1.4);
        Rect face={x-w*.5,r.y,w,r.h};
        fill(face,wood,1);
        if (value==ShakerFront) {
            border(inset(face,4),ink,1,1,.46);
            line(face.x+4,face.y+5,right(face)-4,face.y+5,paper,1,.7);
        } else if (value==FlutedFront) {
            for (double u=face.x+3;u<right(face)-1;u+=3.3) {
                line(u,r.y,u,bottom(r),ink,1,.36);
                line(u+1,r.y,u+1,bottom(r),paper,.86,.47);
            }
        } else if (value==Handleless) {
            fill({face.x,r.y,w,3},ink,0,.65);
            return;
        }
        if (value==ShakerFront) circle(x+6,y,2.3,metal);
        else fill({x-w*.24,r.y+4,w*.48,2.2},metal,1);
    } else if (action==ChooseBasin) {
        double w=fmin(r.w-8,r.h*1.25);
        if (value==Pedestal) fill({x-w*.14,y,w*.28,r.h*.47},0xcedad9,2);
        else {
            fill({x-w*.5,y,w,r.h*.4},wood,1);
            line(x-w*.5,y+5,x+w*.5,y+5,ink,.85,.52);
        }
        fill({x-w*.48,y-4,w*.96,4},0xaebebe,1);
        if (value==Vessel) {
            fill({x-w*.32,y-8,w*.64,5},0xbad2d4,3);
            line(x-w*.33,y-8,x+w*.33,y-8,muted,1);
        }
        line(x-w*.35,y-4,x-w*.35,r.y+1,metal,2);
        line(x-w*.35,r.y+1,x-2,r.y+1,metal,2);
    } else {
        Rect frame={x-r.h*.386,r.y,r.h*.772,r.h};
        if (value==RoundMirror) {
            circle(x,y,r.h*.49,metal);
            circle(x,y,r.h*.49-2,0xbdd7dd);
        } else {
            bool arch=value==ArchMirror;
            fill(frame,metal,arch ? frame.w*.5 : 1);
            if (arch) fill({frame.x,y,frame.w,frame.h*.5},metal);
            fill(inset(frame,2),0xbdd7dd,arch ? frame.w*.5-2 : 0);
            if (arch) fill({frame.x+2,y,frame.w-4,frame.h*.5-2},0xbdd7dd);
        }
        line(x-3,y+1,x+1,y-4,paper,1.42,.88);
        line(x,y+3,x+4,y-2,paper,1,.8);
    }
}

static double styleRow(Rect panel,Action action,const Decor &style,bool compact) {
    const char *fronts[]={"Flat","Shaker","Fluted","No pull"};
    const char *basins[]={"Vanity","Vessel","Pedestal"};
    const char *mirrors[]={"Rectangle","Round","Arch"};
    bool front=action==ChooseFront,basin=action==ChooseBasin;
    const char **names=front ? fronts : basin ? basins : mirrors;
    const int count=front ? (int)frontCount : basin ? (int)basinCount : (int)mirrorCount;
    int selected=front ? (int)style.front : basin ? (int)style.basin : (int)style.mirror;
    if (!compact) {
        heading({panel.x,panel.y,panel.w,24},front ? "CABINET FRONTS" : basin ? "BASIN" : "MIRROR",names[selected]);
        panel.y+=27;
    }
    panel.h=compact ? 61 : 69;
    for (int i=0;i<count;++i) {
        Rect b=optionCell(panel,i,count,5);
        bool active=optionFrame(b,action,i,selected==i);
        fittingPicture({b.x+4,b.y+6,b.w-8,b.h-31},action,i,style);
        label(names[i],midX(b),bottom(b)-12,12,active ? pine : ink,true,.5,b.w-5);
    }
    return bottom(panel)+(compact ? 5 : 11);
}

static void materialChip(Rect c,Action action,int value,Palette palette) {
    Color tone=action==ChooseTile ? tileColor((WallTile)value,palette) :
               action==ChooseMetal ? hardwareColor((Hardware)value,palette) : worktopColor((WorkSurface)value,palette);
    fill(c,tone,2);
    if (action==ChooseMetal) {
        fill({c.x,c.y+c.h*.16,c.w,c.h*.12},paper,0,.38);
        fill({c.x,c.y+c.h*.64,c.w,c.h*.23},ink,0,.13);
    } else if (action==ChooseTile && value!=MarbleTile) {
        double step=value==JadeTile ? 5 : value==ClayTile ? 12 : value==NavyTile ? 8 : 17;
        double h=value==JadeTile ? c.h : value==MatchingTile ? 7 : step;
        for (int j=0;j*h<c.h;++j) {
            double y=c.y+j*h;
            if (j) line(c.x,y,right(c),y,paper,1,.64);
            for (double x=c.x+(value==MatchingTile && j%2 ? step*.5 : step);x<right(c);x+=step)
                line(x,y,x,fmin(y+h,bottom(c)),paper,.94,.65);
        }
    } else if (action==ChooseWorktop && value==WoodTop) {
        for (double y=c.y+2;y<bottom(c);y+=3.6) line(c.x,y,right(c),y,0x935537,1,.47);
    } else if (action==ChooseWorktop && (value==GraniteTop || value==TerrazzoTop)) {
        for (int j=0;j<50;++j)
            circle(midX(c)+cos(j*7.9)*c.w*.46,midY(c)+sin(j*12.8)*c.h*.44,
                   value==TerrazzoTop ? 1.2 : .66,j%3 ? paper : 0x665758,.72);
    } else if (value!=0) {
        line(c.x,c.y+2,midX(c),midY(c),0xb4bdba,.92);
        line(midX(c),midY(c),right(c),bottom(c)-3,0xb4bdba,1.4);
    }
}

static double materialRow(Rect row,Action action,const Decor &style,bool compact) {
    const char *metals[]={"Match","Chrome","Brass","Black"};
    const char *surfaces[]={"Match","Quartz","Granite","Wood","Chips"};
    const char *tiles[]={"Match","Jade","Marble","Clay","Navy"};
    bool tile=action==ChooseTile,metal=action==ChooseMetal;
    const char **names=metal ? metals : tile ? tiles : surfaces;
    int count=metal ? (int)metalCount : tile ? (int)tileCount : (int)surfaceCount;
    int selected=metal ? (int)style.metal : tile ? (int)style.tile : (int)style.worktop;
    if (compact) {
        double w=fmin(71,row.w*.204);
        label(metal ? "Metal" : tile ? "Tiles" : "Top",row.x,row.y+12,12,muted,true,0,w-3);
        label(names[selected],row.x,row.y+28,11.9,pine,true,0,w-3);
        row.x+=w;row.w-=w;row.h=41;
    } else {
        heading({row.x,row.y,row.w,24},metal ? "TAPS & HANDLES" : tile ? "WALL TILES" : "WORKTOP",names[selected]);
        row.y+=25;row.h=54;
    }
    for (int i=0;i<count;++i) {
        Rect b=optionCell(row,i,count,4);
        bool active=optionFrame(b,action,i,selected==i);
        Rect sample=inset(b,4);
        if (!compact) sample.h-=19;
        materialChip(sample,action,i,style.palette);
        if (selected==i) {
            circle(midX(sample),midY(sample),7.6,pine);
            icon(CheckIcon,midX(sample),midY(sample),paper,12);
        }
        if (!compact) label(names[i],midX(b),bottom(b)-11,11.7,active ? pine : ink,true,.5,b.w-3);
    }
    return bottom(row)+(compact ? 4 : 10);
}

static void equipmentPicture(Rect r,Action action,int choice,const Space &room) {
    const Decor &decor=room.decor;
    double x=midX(r),y=midY(r);
    Color metal=hardwareColor(decor.metal,decor.palette);
    Color wood=materials[decor.palette].cabinet;
    if (action==ChooseSink) {
        Rect plate={x-28,y-15,56,30};
        fill(plate,0x9aaeb3,4);
        double scale=plate.w/mm(780);
        for (int i=0;i<(choice==TwinSink ? 2 : 1);++i) {
            Rect bowl=sinkBowl({0,0,mm(780),mm(415)},(SinkType)choice,decor.sinkRight,i);
            Rect image={plate.x+bowl.x*scale,plate.y+bowl.y*scale,bowl.w*scale,bowl.h*scale};
            fill(image,0xdce6e4,3);
            border(image,muted,1,3);
            circle(midX(image),midY(image),2.5,muted);
            if (choice==DrainboardSink) {
                double start=decor.sinkRight ? plate.x+3 : right(image)+3;
                for (int j=0;j<5;++j) line(start,plate.y+5+j*5,start+15,plate.y+5+j*5,paper,1);
            }
        }
    } else if (action==ChooseStorage) {
        Rect wall={x-23,y-17,46,35};
        fill(wall,wallPaint(room),1);
        border(wall,edge,1,1);
        for (int i=0;i<2;++i) {
            double start=x-22+i*22;
            if (choice==NoUpperUnits) continue;
            if (choice==OpenShelves || (!i && choice==MixedStorage)) {
                for (int j=0;j<3;++j) {
                    double z=y+14-j*11;
                    line(start,z,start+22,z,wood,2);
                    for (int k=0;k<3;++k) fill({start+2+k*6,z-7,4,6},j ? 0x7c9695 : 0xcbae97,1);
                }
            } else {
                fill({start+.25,y-16,21,32},wood,1);
                line(start+5,y+11,start+16,y+11,metal,1.5);
            }
        }
    } else if (action==ChooseOven) {
        fill({x-21,y-17,42,35},choice ? 0x25363b : wood,2);
        if (choice) {
            fill({x-17,y-5,34,19},0x475860,2);
            line(x-17,y-7,x+17,y-7,0xbac9c8,2.5);
            for (int i=-1;i<=1;i+=2) circle(x+14*i,y-12,2.7,0xc4d1d4);
            line(x-3,y-12,x+3,y-12,0xf8b058,2);
        } else for (int i=0;i<3;++i) {
            if (i) line(x-21,y-17+12*i,x+21,y-17+12*i,paper,1);
            line(x-8,y-13+12*i,x+8,y-13+12*i,metal,1.5);
        }
    } else if (action==ChooseFridge) {
        fill({x-10,y-21,20,42},choice==BrushedSteel ? 0xb7c5c7 : choice==BlackSteel ? 0x384950 : wood,2);
        line(x-10,y+7,x+10,y+7,paper);
        line(x-7,y-12,x-7,y+2,choice==BlackSteel ? 0xacbaba : graphite,1.4);
    } else if (action==ChooseShower) {
        line(x,y-18,x,y+17,metal,2.6);
        if (choice!=HandShower) {
            line(x,y-18,x+9,y-18,metal,2.4);
            if (choice==RoundShower) fill({x+1,y-18,16,5},metal,3);
            else fill({x-3,y-18,24,3},metal,1);
            for (int i=0;i<3;++i) line(x+4+i*5,y-11,x+3+i*5,y-3,0x5898ae,1.5);
        }
        if (choice==HandShower || choice==DualShower) {
            line(x-7,y+5,x-14,y-9,metal,3.7);
            circle(x-14,y-10,5.2,metal);
            line(x-7,y+5,x-7,y+16,metal,1.4);
            line(x-7,y+16,x,y+16,metal,1.4);
        }
        fill({x-6,y+13,12,6},metal,1.5);
    } else if (action==ChooseTub) {
        fill({x-38,y-17,76,34},paper,choice ? 17 : 4);
        border({x-38,y-17,76,34},muted,1.1,choice ? 17 : 4);
        fill({x-33,y-12,66,24},0xafd3dd,choice ? 12 : 4);
        circle(x-21,y,2.7,muted);
    } else {
        fill({x-13,y-15,26,31},paper,10);
        border({x-13,y-15,26,31},muted,1.2,10);
        border({x-7,y-6,14,18},0x98b2b4,1.7,7);
        if (choice) {
            line(x+18,y-5,x+20,y-17,metal,3);
            line(x+20,y-17,x+24,y-16,metal,3);
            line(x+18,y-5,x+18,y+10,metal);
            line(x+18,y+10,x+13,y+10,metal);
        }
    }
}

static void equipmentPanel(Rect panel,const Space &room,bool compact) {
    const Decor &d=room.decor;
    Fittings set=roomFittings(walkPlan(),room);
    bool fridge=false;
    for (int i=0;i<set.count;++i) if (set.pieces[i].article==Refrigerator) fridge=true;
    double y=panel.y;
    auto row=[&](const char *title,Action action,int selected,int count,const char *const *names) {
        Rect strip={panel.x,y,panel.w,compact ? 40. : 74.};
        if (compact) {
            double w=fmin(62,panel.w*.2);
            label(title,panel.x,y+20,12,muted,true,0,w-4);
            strip.x+=w;strip.w-=w;
        } else {
            heading({panel.x,y,panel.w,24},title,names[selected]);
            strip.y+=27;
        }
        for (int i=0;i<count;++i) {
            Rect cell=optionCell(strip,i,count,4);
            bool active=optionFrame(cell,action,i,i==selected);
            if (!compact) equipmentPicture({cell.x,cell.y+2,cell.w,cell.h-24},action,i,room);
            label(names[i],midX(cell),compact ? midY(cell) : bottom(cell)-12,12.4,active ? pine : ink,true,.5,cell.w-5);
        }
        y=bottom(strip)+(compact ? 5 : 14);
    };
    if (room.kind==Kitchen) {
        const char *sinks[]={"Single","Double","Drainer"};
        const char *ovens[]={"Storage","Oven"};
        const char *uppers[]={"Mixed","Doors","Open","None"};
        const char *doors[]={"Steel","Black","Panel"};
        row(compact ? "Sink" : "SINK",ChooseSink,d.sink,sinkTypeCount,sinks);
        row(compact ? "Below hob" : "UNDER THE COOKTOP",ChooseOven,d.oven,2,ovens);
        row(compact ? "Wall units" : "WALL STORAGE",ChooseStorage,d.storage,storageCount,uppers);
        if (fridge) row(compact ? "Fridge" : "FRIDGE FINISH",ChooseFridge,d.fridge,fridgeFinishCount,doors);
        else label("No fridge in this layout.",panel.x,y+17,12.8,muted,true,0,panel.w);
    } else {
        const char *sprays[]={"None","Hand spray"};
        const char *types[]={"Round","Rain","Hand","Both"};
        const char *baths[]={"Fitted","Oval"};
        if (set.layout==Shower || set.layout==WetRoom)
            row(compact ? "Shower" : "SHOWER HEAD",ChooseShower,d.shower,showerTypeCount,types);
        if (set.layout==BathTub) row(compact ? "Tub" : "BATH SHAPE",ChooseTub,d.ovalTub,2,baths);
        row(compact ? "Toilet" : "TOILET SPRAY",ChooseSpray,d.rinseSpray,2,sprays);
        button({panel.x,y+7,panel.w,42},RoomCategory,ArrangementTab,NoIcon,"Toilet type & layout",false,false,true);
    }
}

static void fittingPanel(Rect panel,const Space &room,bool compact) {
    const Decor &style=room.decor;
    double x=panel.x,y=panel.y,w=panel.w;
    bool kitchen=room.kind==Kitchen;
    if (compact) {
        Rect row={x,y,w,39};
        button(optionCell(row,0,2),RoomCategory,FittingTab,NoIcon,kitchen ? "Units & hob" : "Basin & mirror",app.room.category==FittingTab,false,true);
        button(optionCell(row,1,2),RoomCategory,SurfaceTab,NoIcon,"Surfaces & taps",app.room.category==SurfaceTab,false,true);
        y+=46;
    }
    Fittings set=roomFittings(walkPlan(),room);
    bool basin=false;
    for (int i=0;i<set.count;++i) if (set.pieces[i].article==Basin) basin=true;
    if (!compact || app.room.category==FittingTab) {
        if (kitchen) {
            y=styleRow({x,y,w,0},ChooseFront,style,compact);
            if (!compact) {heading({x,y,w,26},"COOKTOP & SINK");y+=28;}
            double h=compact ? 60 : 42;
            for (int i=0;i<2;++i) {
                Rect b=optionCell({x,y,w,h},i,2,5);
                if (compact) {
                    for (int j=0;j<2;++j) {
                        Rect option=optionCell(b,j,2,3);
                        Action action=i ? ChooseSinkSide : ChooseCooktop;
                        bool active=optionFrame(option,action,j,i ? style.sinkRight==j : style.cooktop==j);
                        Rect diagram={midX(option)-19,option.y+11,38,18};
                        fill(diagram,0x384950,2);
                        if (i) {
                            double start=diagram.x+(j ? 22 : 2);
                            fill({start,diagram.y+2,14,14},0xadc8ca,2);
                            line(start+7,diagram.y,start+7,diagram.y+6,paper,1.8);
                        } else {
                            for (int k=0;k<2;++k) {
                                double cx=diagram.x+10+k*18;
                                ring(cx,midY(diagram),5.5,0xd4dedd,1);
                                if (j) {line(cx-7,midY(diagram),cx+7,midY(diagram),paper);line(cx,diagram.y+2,cx,bottom(diagram)-2,paper);}
                            }
                        }
                        label(i ? (j ? "Sink R" : "Sink L") : (j ? "Gas" : "Induction"),
                              midX(option),bottom(option)-13,12,active ? pine : ink,true,.5,option.w-4);
                    }
                } else {
                    button(b,ChooseCooktop,i,NoIcon,i ? "Gas" : "Induction",style.cooktop==i,false,true);
                    b.y+=48;
                    button(b,ChooseSinkSide,i,NoIcon,i ? "Sink on right" : "Sink on left",style.sinkRight==i,false,true);
                }
            }
            y+=compact ? 64 : 99;
        } else if (basin) {
            y=styleRow({x,y,w,0},ChooseBasin,style,compact);
            y=styleRow({x,y,w,0},ChooseMirror,style,compact);
        } else {
            label("This layout has no basin.",x,y+18,13,ink,true,0,w);
            button({x,y+36,w,41},RoomCategory,ArrangementTab,NoIcon,"Choose a layout",false,true);
            y+=94;
        }
    }
    if (!compact || app.room.category==SurfaceTab) {
        if (kitchen || (basin && style.basin!=Pedestal)) y=materialRow({x,y,w,0},ChooseWorktop,style,compact);
        y=materialRow({x,y,w,0},ChooseTile,style,compact);
        materialRow({x,y,w,0},ChooseMetal,style,compact);
    }
}

static void deleteOpening(Rect button,bool entrance,bool removed=false) {
    bool hover=contains(button,app.mouse);
    Color tone=removed ? pine : warning;
    fill(button,removed ? mint : hover ? 0xffede4 : paper,4);
    border(inset(button,.5),removed || hover ? tone : 0xe5cbc0,removed ? 1.6 : 1,4);
    const char *name=removed ? "None" : entrance ? "Delete door" : "Delete";
    if (button.h>56) {
        icon(removed ? CheckIcon : TrashIcon,midX(button),button.y+24,tone,22);
        label(name,midX(button),bottom(button)-13,12.4,tone,true,.5,button.w-6);
    } else {
        bool withIcon=button.w>textWidth(name,12.4,true)+31;
        if (withIcon) icon(removed ? CheckIcon : TrashIcon,midX(button)-textWidth(name,12.4,true)*.5-3,midY(button),tone,16);
        label(name,midX(button)+(withIcon ? 10 : 0),midY(button),12.4,tone,true,.5,button.w-6);
    }
    target(button,entrance ? RemoveEntrance : ChooseWindow,entrance ? 0 : (int)SolidWall,
           entrance ? "Remove the entrance door" : "Leave a solid wall");
}

static bool adjoiningRoomControls(const Space &room,const RoomWall &wall,int side,double x,double y,double width,bool entrance) {
    if (wall.adjacentRoom<0 || wall.adjoining) return false;
    const Plan &plan=walkPlan();
    int adjacent=wall.adjacentRoom;
    if (app.room.wallRoom) {
        adjacent=findSpace(plan,app.room.wallRoom);
        if (adjacent<0) return false;
    } else {
        double minimum=entrance ? mm(600) : mm(450)+.92;
        for (int i=0;i<wall.exposed.count;++i)
            if (wall.exposed[i].end-wall.exposed[i].start>=minimum) return false;
    }
    const Space &next=plan.spaces[adjacent];
    RoomWall other[4];
    Opening door={};
    int entryRoom=room.floor ? 0 : frontEntry(plan,door);
    bool owner=entryRoom==next.id;
    roomWalls(plan,next,owner ? &door : nullptr,other,false);
    int index=linkIndex(plan,room.id,next.id);
    bool passage=index>=0 && opening(plan,room,next,plan.links[index].door).width>0;
    const char *sides[]={"Back","Right","Front","Left"};
    char title[128],detail[128];
    snprintf(title,sizeof(title),"%s wall shared with %s",sides[side],spaceName(next));
    snprintf(detail,sizeof(detail),"%s   ·   Outside wall",spaceName(next));
    label(title,x,y+13,14.5,ink,true,0,width);
    if (passage) {
        button({x,y+31,width,40},PickDoorway,next.id,NoIcon,"Edit connecting door",false,false,true);
        y+=48;
    } else if (index<0) {
        Opening proposed=opening(plan,room,next);
        if (proposed.width) {
            markDoorPosition(room,proposed,next.id);
            button({x,y+31,width,40},AddDoorway,next.id,AddIcon,"Add connecting door",false,true);
        } else label(room.kind==Stairs || next.kind==Stairs ? "No landing on this wall." : "Too short for a door.",
                   x,y+51,13,muted,false,0,width);
        y+=48;
    }
    y+=32;
    bool window=other[side].window.available>0;
    bool entry=owner && door.side==side;
    if (!room.floor && !entryRoom) entry=placedEntrance(plan,{PlacedEntrance,next.id,(Side)side,500,0,TimberEntrance},door)!=0;
    if (!window && !entry) {
        snprintf(detail,sizeof(detail),"Go to %s",spaceName(next));
        button({x,y,width,40},ChooseInterior,next.id,NoIcon,detail,false,true);
        return true;
    }
    label(detail,x,y+12,13,muted,true,0,width);
    y+=30;
    double w=window && entry ? (width-5)*.5 : width;
    if (window) button({x,y,w,41},PickWindow,next.id*4+side,NoIcon,
                       other[side].window.width ? "Window" : "Add window",false,!entrance || !entry,true);
    if (entry) button({x+width-w,y,w,41},PickEntrance,next.id*4+side,NoIcon,"Entry door",false,entrance || !window,true);
    return true;
}

static void entrancePanel(Rect panel,const Space &room,bool compact) {
    const Plan &plan=walkPlan();
    int side=app.room.windowSide;
    Opening door={};
    int owner=frontEntry(plan,door);
    bool active=owner==room.id && door.side==side;
    double x=panel.x,y=panel.y,w=panel.w;
    const char *sides[]={"Back","Right","Front","Left"};
    if (!compact) {
        heading({x,y,w,24},"ENTRY DOOR",sides[side]);
        y+=27;
    }
    for (int i=0;i<4;++i) {
        Rect b=optionCell({x,y,w,41},i,4,4);
        bool selected=optionFrame(b,EditEntrance,i,i==side);
        label(sides[i],midX(b),midY(b)-1,12.6,selected ? pine : ink,true,.5,b.w-4);
        if (owner==room.id && door.side==i) line(midX(b)-9,bottom(b)-6,midX(b)+9,bottom(b)-6,pine,1.8);
    }
    y+=compact ? 46 : 55;
    if (!active) {
        RoomWall walls[4];
        roomWalls(plan,room,owner==room.id ? &door : nullptr,walls,false);
        if (adjoiningRoomControls(room,walls[side],side,x,y,w,true)) return;
        bool home=flat(plan.plot);
        bool shared=home ? plan.plot.sides[side]!=Road : walls[side].adjoining;
        bool closed=shared && closedBoundary(plan.plot,side);
        label(home && shared ? "Not the main door side" : closed ? "No openings at this plot line" : shared ? "Shared wall with the next house" : owner ? "The entrance is on another wall" : "No entrance door",
              x,y+12,14,ink,true,0,w);
        label(home && shared ? "Change it on the Flat tab." : closed ? "See Roads › Spacing for this side." : shared ? "Try another side or change the gap." : "Choose a position on the plan.",x,y+35,13,muted,false,0,w);
        y+=50;
        if (!shared) {
            button({x,y,w,40},EntrancePosition,500,AddIcon,owner ? "Move door here" : "Add door",false,true);
            y+=45;
        }
    } else {
        const char *styles[]={"Timber","Painted","Glass"};
        int style=plan.entrance.style;
        if (!compact) {
            heading({x,y,w,24},"FINISH",styles[style]);
            y+=27;
        }
        double h=compact ? 40 : 88;
        for (int i=0;i<entranceStyleCount;++i) {
            Rect b=optionCell({x,y,w,h},i,entranceStyleCount,4);
            bool selected=optionFrame(b,ChooseEntrance,i,style==i);
            if (!compact) {
                double left=midX(b)-14;
                fill({left-2,b.y+7,32,57},graphite);
                fill({left,b.y+9,28,55},i==TimberEntrance ? 0xab7650 : 0x3f5d5d);
                if (i==TimberEntrance) {
                    for (int n=1;n<8;++n) line(left,b.y+9+n*7,left+28,b.y+9+n*7,0x855839,.8);
                } else if (i==PaintedEntrance) {
                    border({left+4,b.y+13,20,24},0x7b9490,1);
                    border({left+4,b.y+41,20,18},0x7b9490,1);
                } else {
                    for (int n=0;n<3;++n) fill({left+4,b.y+13+n*16,20,14},0xc3d7dd);
                }
                line(left+3,b.y+34,left+3,b.y+44,0xf0d7a6,1.6);
            }
            label(styles[i],midX(b),compact ? midY(b) : bottom(b)-12,12.4,selected ? pine : ink,true,.5,b.w-4);
        }
        y+=h+(compact ? 5 : 14);
        char width[32];
        shortDistance(width,sizeof(width),door.width,plan.metric);
        if (!compact) {
            heading({x,y,w,24},"DOOR WIDTH",width);
            y+=28;
        }
        button({x,y,42,40},EntranceWidth,-1,MinusIcon,nullptr,false,false,true,"Narrower");
        button({x+w-42,y,42,40},EntranceWidth,1,AddIcon,nullptr,false,false,true,"Wider");
        itemLengthField({x+46,y,w-136,40},OpeningWidth,door.width);
        button({x+w-86,y,40,40},EntranceWidth,0,UndoIcon,nullptr,false,false,true,"Restore the standard width");
        y+=compact ? 45 : 52;
    }
    if (active || (flat(plan.plot) ? plan.plot.sides[side]==Road : !adjoiningWall(plan.plot,room,side))) {
        int position=active ? entrancePosition(plan,room,door) : -1;
        if (!compact) {heading({x,y,w,24},"POSITION ON PLAN");y+=27;}
        for (int i=0;i<3;++i) {
            const char *name=i==1 ? "Centre" : side%2 ? (i ? "Front" : "Back") : (i ? "Right" : "Left");
            button(optionCell({x,y,w,40},i,3,4),EntrancePosition,i*500,NoIcon,name,position==i*500,false,true);
        }
        y+=compact ? 45 : 54;
    }
    if (active) deleteOpening({x,y,w*.5-3,40},true);
    button({active ? x+w*.5+3 : x,y,active ? w*.5-3 : w,40},RestoreEntrance,0,NoIcon,"Auto entrance",
           plan.entrance.mode==AutomaticEntrance,false,true,"Let the planner choose a door facing the road");
    if (!compact) {
        y+=59;
        line(x,y,x+w,y,edge);
        const char *note=!owner ? "Check plan will report no entrance." :
                         plan.plot.sides[door.side]!=Road ? "This entrance has no road in front." :
                         active ? flat(plan.plot) ? "The door is on the main door side." : "The door faces a road." : "Only one main entrance is active.";
        label(note,x,y+23,13,owner && plan.plot.sides[door.side]==Road ? muted : warning,true,0,w);
        if (active) {
            char clear[32],detail[92];
            shortDistance(clear,sizeof(clear),clearDoorWidth(door),plan.metric);
            snprintf(detail,sizeof(detail),room.kind==Stairs ? "%s clear on the landing" : "%s clear between jambs",clear);
            label(detail,x,y+48,12.4,muted,false,0,w);
        } else label(flat(plan.plot) ? "Auto entrance picks the hall." : "Auto entrance finds a route to the road.",x,y+48,12.4,muted,false,0,w);
    }
}

static void windowSizes(double x,double y,double w,const WindowOpening &window) {
    const char *names[]={"Width","Height","Sill"};
    const Field fields[]={OpeningWidth,WindowHeight,WindowSill};
    const Action actions[]={WindowWidth,AdjustWindowHeight,AdjustWindowSill};
    double sizes[]={window.width,window.head-window.sill,window.sill};
    double start=x+fmin(60,w*.2);
    for (int i=0;i<3;++i) {
        label(names[i],x,y+20,13,ink,true,0,start-x-3);
        button({start,y,39,40},actions[i],-1,MinusIcon,nullptr,false,false,true);
        itemLengthField({start+43,y,x+w-start-86,40},fields[i],sizes[i]);
        button({x+w-39,y,39,40},actions[i],1,AddIcon,nullptr,false,false,true);
        y+=45;
    }
}

static void windowPanel(Rect panel,const Space &room,bool compact) {
    RoomWall walls[4];
    roomWindows(walkPlan(),room,walls);
    int side=app.room.windowSide;
    const WindowChoice &choice=room.decor.windows[side];
    const WindowOpening &window=walls[side].window;
    const char *sides[]={"Back","Right","Front","Left"};
    const char *names[]={"Auto","None","Standard","Wide","Tall","High"};
    const char *covers[]={"Bare","Curtain","Blinds","Shade"};
    double x=panel.x,y=panel.y,w=panel.w;
    if (!compact) {
        heading({x,y,w,24},"WALL OPENINGS",sides[side]);
        y+=27;
    }
    for (int i=0;i<4;++i) {
        Rect option=optionCell({x,y,w,41},i,4,4);
        bool active=optionFrame(option,WindowSide,i,i==side);
        Color tone=active ? pine : walls[i].window.available ? ink : 0x86939c;
        label(sides[i],midX(option),midY(option)-1,12.6,tone,true,.5,option.w-5);
        if (walls[i].window.width) line(midX(option)-9,bottom(option)-6,midX(option)+9,bottom(option)-6,pine,1.8);
    }
    y+=48;
    if ((!window.available || app.room.wallRoom) && adjoiningRoomControls(room,walls[side],side,x,y,w,false)) return;
    if (!window.available) {
        bool closed=walls[side].adjoining && closedBoundary(walkPlan().plot,side);
        bool home=flat(walkPlan().plot) && walls[side].adjoining;
        label(home ? walkPlan().plot.sides[side]==Road ? "Main door side" : "Shared wall" : closed ? "No openings at this plot line" : walls[side].adjoining ? "Shared wall with the next house" :
              walls[side].exposed.count ? "Too little clear wall" : "This wall joins another room",x,y+16,15,ink,true,0,w);
        label(home ? "Windows fit only on the open sides." : closed ? "See Roads › Spacing for this side." : walls[side].adjoining ? "Choose another side or change the gap." :
              walls[side].exposed.count ? "Try another side or move a tall item." : "Select a wall that faces outside.",x,y+46,13,muted,false,0,w);
        button({x,y+72,w,42},EditWindows,0,NoIcon,"Back to room",false,true);
        return;
    }
    if (compact && app.room.sizing && window.width) {
        windowSizes(x,y,w,window);
        button({x,y+137,w,40},ShowOpeningSize,0,GridIcon,"Window options",false,true);
        return;
    }
    if (!compact) {
        heading({x,y,w,22},"WINDOW",names[choice.type]);
        y+=29;
    }
    double h=compact ? 39 : 67;
    double sizeButton=compact && window.width ? fmin(116,w*.36) : 0;
    if (sizeButton) {
        char length[32],text[48];
        shortDistance(length,sizeof(length),window.width,walkPlan().metric);
        snprintf(text,sizeof(text),"Size  %s",length);
        button({x+w-sizeButton,y+h+4,sizeButton,h},ShowOpeningSize,0,NoIcon,text,false,true);
    }
    for (int i=0;i<windowTypeCount;++i) {
        double row=i>=3 && sizeButton ? w-sizeButton-4 : w;
        Rect b=optionCell({x,y+(h+4)*(i/3),row,h},i%3,3,4);
        if (i==SolidWall) {deleteOpening(b,false,choice.type==SolidWall);continue;}
        bool active=optionFrame(b,ChooseWindow,i,i==choice.type);
        if (!compact) {
            Rect plate={midX(b)-27,b.y+5,54,37};
            fill(plate,0xe9e2d7,1);
            double width=i==WideWindow ? 46 : i==TallWindow ? 21 : 30;
            Rect area={midX(b)-width*.5,b.y+10,width,i==TallWindow ? 29. : i==HighWindow ? 9. : 21.};
            fill(area,0xb0d3de);
            border(area,0x4d656e,1.35);
            int n=i==TallWindow ? 1 : i==WideWindow ? 3 : 2;
            for (int p=1;p<n;++p) line(area.x+p*width/n,area.y,area.x+p*width/n,bottom(area),0x4d656e);
            line(area.x-2,bottom(area)+1,right(area)+2,bottom(area)+1,0xac8659,1.5);
        }
        label(names[i],midX(b),compact ? midY(b) : bottom(b)-13,12.4,active ? pine : ink,true,.5,b.w-6);
    }
    y+=2*(h+4)+2;
    if (!window.width) {
        if (!compact) label("Choose a window to let light in.",x,y+18,13,muted,false,0,w);
        return;
    }
    if (!compact) {heading({x,y,w,22},"COVER",covers[choice.cover]);y+=26;}
    for (int i=0;i<windowCoverCount;++i) {
        Rect b=optionCell({x,y,w,40},i,4,4);
        bool active=optionFrame(b,ChooseCover,i,i==choice.cover);
        label(covers[i],midX(b),midY(b),12,active ? pine : ink,true,.5,b.w-3);
    }
    y+=45;
    if (!compact) {
        windowSizes(x,y,w,window);
        y+=141;
        heading({x,y,w,26},"POSITION ON PLAN");y+=28;
    }
    double border=compact ? 46 : 0;
    if (compact) {
        button({x,y,41,41},WindowWidth,-1,MinusIcon,nullptr,false,false,true);
        button({x+w-41,y,41,41},WindowWidth,1,AddIcon,nullptr,false,false,true);
    }
    for (int i=0;i<3;++i) {
        Rect b=optionCell({x+border,y,w-2*border,41},i,3,4);
        const char *name=i==1 ? "Centre" : side%2 ? (i ? "Front" : "Back") : (i ? "Right" : "Left");
        button(b,WindowPosition,50*i,NoIcon,name,choice.position==50*i,false,true);
    }
    if (!compact) {
        y+=62;
        label("Sill height is measured from the floor.",x,y,12.5,muted,false,0,w);
        if (bottom(panel)>y+27)
            label(room.kind==Bath ? "Frosted glass for privacy" : "Select a size for exact input.",x,y+23,12.5,muted,false,0,w);
    }
}

static void stylePanel(Rect panel,const Space &room,bool compact) {
    const Plan &plan=walkPlan();
    int otherRooms=0;
    for (int i=0;i<plan.spaces.count;++i)
        if (plan.spaces[i].kind==room.kind && plan.spaces[i].id!=room.id) ++otherRooms;
    double x=panel.x,y=panel.y,w=panel.w;
    label("Room styles",x,y+19,compact ? 15 : 17,ink,true,0,w-145);
    button({right(panel)-142,y,74,39},RestoreRoomStyle,0,NoIcon,"Original",false,false,true,"Restore the finishes from when you opened Styles");
    button({right(panel)-63,y,63,39},RoomCategory,ArrangementTab,NoIcon,"Back",false,true);
    y+=45;
    if (!compact) {
        label("Try a finish on your layout.",x,y+12,13,muted,false,0,w);
        y+=33;
    }
    int columns=compact ? 3 : 2;
    int rows=paletteCount/columns;
    double footer=otherRooms ? 48 : 0;
    double step=fmin((bottom(panel)-y-footer)/rows,compact ? 110 : 167);
    for (int i=0;i<paletteCount;++i) {
        Rect b=optionCell({x,y+(i/columns)*step,w,step-5},i%columns,columns,5);
        Decor decor=room.decor;
        applyStyle(decor,room.kind,styleChoice(room.kind,(Palette)i));
        for (int side=0;side<4;++side) decor.finishes[side]=room.decor.finishes[side];
        bool selected=room.decor==decor;
        bool active=optionFrame(b,ChooseRoomStyle,i,selected);
        Rect image={b.x+4,b.y+4,b.w-8,b.h-25};
        double swatch=compact ? fmin(12,b.w*.16) : 0;
        if (compact) {image.w-=swatch+2;image.x+=swatch+2;}
        drawStylePicture(image,i);
        double detail=compact ? image.h/3 : 7;
        Color samples[]={materials[i].cabinet,hasFittings(room.kind) ? tileColor(decor.tile,(Palette)i) : materials[i].textile,floorColors[decor.floor]};
        for (int j=0;j<3;++j) {
            if (compact) fill({b.x+4,image.y+j*detail,swatch,detail+.1},samples[j],.7);
            else fill({image.x+j*image.w/3,bottom(image)-detail,image.w/3+.1,detail},samples[j]);
        }
        if (selected) {
            circle(right(b)-13,b.y+13,9,pine);
            icon(CheckIcon,right(b)-13,b.y+13,paper,13);
        }
        label(styleNames[i],midX(b),bottom(b)-11,12.2,active ? pine : ink,true,.5,b.w-7);
    }
    y+=step*rows;
    if (otherRooms) {
        char title[82];
        const char *rooms[]={"gardens","parking spaces","halls","stairs","bedrooms","kitchens","bathrooms","dining rooms",
                             "offices","balconies","utility rooms","passages","custom rooms","terraces","home gyms"};
        snprintf(title,sizeof(title),"Use in all %d %s",otherRooms+1,rooms[room.kind]);
        button({x,y+3,w,42},MatchRoomStyle,0,CopyIcon,title,false,false,true,"Copy these finishes to every room of this type");
        y+=52;
    }
    if (!compact && bottom(panel)-y>43) {
        label(hasFittings(room.kind) ? "Keep the layout and fixture positions." : "Keep the furniture and its positions.",x,y+16,12.5,muted,false,0,w);
        label("Original restores the previous finishes.",x,y+36,12.5,muted,false,0,w);
    }
}

static void wallSample(Rect r,const Space &s,int i) {
    fill(r,wallColor(s,(WallFinish)i),2);
    if (i==OakSlats) {
        for (double x=r.x+3;x<right(r)-1;x+=4) line(x,r.y,x,bottom(r),0x74472f,1.3);
    } else if (i==LimestoneWall) {
        line(r.x,midY(r),right(r),midY(r),0xb7a999);
        line(r.x+r.w*.32,r.y,r.x+r.w*.32,midY(r),0xb7a999);
        line(r.x+r.w*.62,midY(r),r.x+r.w*.62,bottom(r),0xb7a999);
    }
    border(r,ink,.6,2,.22);
}

static void artSample(Rect r,int i) {
    double x=midX(r),y=midY(r),h=fmin(r.w*.68,r.h);
    if (i==WallMirror) {
        circle(x,y,h*.44,0xb1c7cc);
        ring(x,y,h*.44,0xb68a56,1.6);
        line(x-h*.1,y+h*.15,x+h*.1,y-h*.18,paper,1.2);
    } else if (i==LandscapePrint) {
        fill({x-h*.67,y-h*.4,h*1.34,h*.8},0xf2d7a8);
        circle(x+h*.24,y-h*.15,h*.138,0xd76a49);
        Point a[]={{x-h*.67,y+h*.04},{x-h*.38,y-h*.16},{x+h*.14,y+h*.13},{x+h*.67,y-.04*h},
                   {x+h*.67,y+h*.38},{x-h*.67,y+h*.38}};
        poly(a,6,0xb97853);
        Point b[]={{x-h*.67,y+.09*h},{x-.04*h,y+.22*h},{x+.67*h,y},{x+h*.67,y+h*.4},{x-h*.67,y+h*.4}};
        poly(b,5,0x385957);
        border({x-h*.67,y-h*.4,h*1.34,h*.8},0x684835,1.2);
    } else if (i==SunPrints) {
        for (int j=0;j<2;++j) {
            double u=x+(j ? .32 : -.32)*h;
            Color c=j ? 0xe5b08a : 0x304e51,d=j ? 0x304e51 : 0xf8d59b;
            fill({u-.273*h,y-.413*h,h*.546,h*.826},c);
            circle(u,y-h*.12,h*.15,d);
            for (int k=0;k<3;++k) line(u-h*.15,y+h*(.14+.08*k),u+h*.15,y+h*(.14+.08*k),d,.9);
        }
    } else if (i==LeafPrint) {
        fill({x-h*.349,y-h*.44,h*.698,h*.88},0xfff6df,1);
        border({x-h*.349,y-h*.44,h*.698,h*.88},0x9f7549,1);
        circle(x-.1*h,y-h*.19,h*.153,0xe4a06a);
        line(x,y+h*.32,x,y-h*.2,0x365748,1);
        for (int k=0;k<5;++k) {
            double v=y+h*(.25-k*.098),u=x+(k%2 ? -.134 : .134)*h;
            line(x,v,u,v-.112*h,0x41694c,h*.105);
        }
    } else {
        border({x-h*.33,y-h*.4,h*.66,h*.8},muted,1,2);
        line(x-h*.3,y+h*.37,x+h*.3,y-h*.37,muted,1);
    }
}

static void lampSample(Rect b,int type) {
    double x=midX(b),y=midY(b),h=b.h;
    if (type==AutoLamp) {icon(SunIcon,x,y,muted,h*.78);return;}
    if (type==Downlights) {
        for (int i=-1;i<=1;++i) {
            double a=x+h*.42*i;
            Point light[]={{a-h*.08,y-h*.16},{a+h*.08,y-h*.16},{a+h*.19,y+h*.32},{a-h*.19,y+h*.32}};
            poly(light,4,0xfbe0a4);
            line(a-h*.112,y-h*.18,a+h*.112,y-h*.18,graphite,1.8);
        }
    } else if (type==GlobeCluster) {
        for (int i=-1;i<=1;++i) {
            double a=x+h*.345*i,v=y-h*.17*i;
            line(a,b.y,a,v,graphite,1.2);
            circle(a,v+h*.105,h*.177,0xfcdf9a);
            ring(a,v+h*.105,h*.177,0xbd8b4e,1);
        }
    } else if (type==LinearPendant) {
        for (int i=-1;i<=1;i+=2) line(x+h*i*.4,b.y,x+h*i*.4,y+h*.105,ink,1);
        fill({x-h*.6,y,h*1.2,h*.18},graphite,1);
        line(x-h*.58,y+h*.21,x+h*.58,y+h*.21,0xe9bd70,2);
    } else {
        line(x,b.y,x,y,ink,1.3);
        fill({x-.42*h,y-h*.16,.84*h,h*.47},0xf7ca78,2);
        for (int i=-3;i<=3;++i) line(x+i*.118*h,y-h*.14,x+i*.118*h,y+h*.29,0xb17346,1);
    }
}

static void decorPanel(Rect panel,const Space &s,bool compact) {
    int side=app.room.decorSide;
    const Decor &d=s.decor;
    const char *const sides[]={"Back","Right","Front","Left"};
    const char *const finishes[]={"Room","Moss","Blue","Clay","Slats","Stone"};
    const char *const pictures[]={"None","Hills","Pair","Leaf","Mirror"};
    const char *const lights[]={"Auto","Spots","Woven","Globes","Bar"};
    const char *const levels[]={"Off","Dim","Normal","Bright"};
    constexpr LightSetting settings[]={LightsOff,DimLight,NormalLight,BrightLight};
    double y=panel.y,x=panel.x,w=panel.w;
    auto title=[&](const char *name,const char *description) {
        if (compact) return;
        heading({x,y,w,24},name,description);
        y+=28;
    };
    title("WALL",sides[side]);
    RoomWall walls[4];
    Opening entry={};
    const Plan &plan=walkPlan();
    bool front=!s.floor && frontEntry(plan,entry)==s.id;
    roomWalls(plan,s,front ? &entry : nullptr,walls,true);
    bool available=false;
    for (int i=0;i<4;++i) {
        Rect b=optionCell({x,y,w,40},i,4,4);
        bool active=optionFrame(b,DecorSide,i,i==side);
        bool clear=artSpace(plan,s,i,walls[i]).end>0;
        if (i==side) available=clear;
        label(sides[i],midX(b),midY(b)-1,13,active ? pine : ink,true,.5,b.w-6);
        if (clear) line(midX(b)-10,bottom(b)-6,midX(b)+10,bottom(b)-6,pine,2);
    }
    y+=compact ? 45 : 56;
    title("WALL FINISH",finishes[d.finishes[side]]);
    double h=compact ? 40 : 62;
    for (int i=0;i<wallFinishCount;++i) {
        Rect b=optionCell({x,y,w,h},i,wallFinishCount,4);
        bool active=optionFrame(b,ChooseWallFinish,i,d.finishes[side]==i);
        wallSample({b.x+5,b.y+5,b.w-10,b.h-(compact ? 23 : 29)},s,i);
        label(finishes[i],midX(b),bottom(b)-(compact ? 10 : 13),11.5,active ? pine : ink,true,.5,b.w-4);
    }
    y+=h+(compact ? 5 : 14);
    h=compact ? 44 : 70;
    title("WALL ART",available ? pictures[d.art[side]] : "No space");
    if (!available && !d.art[side]) {
        fill({x,y,w,h},canvas,3);
        label("No room for art. Try another wall.",x+w*.5,y+h*.5,13,muted,true,.5,w-10);
    } else for (int i=0;i<wallArtCount;++i) {
        Rect b=optionCell({x,y,w,h},i,wallArtCount,4);
        bool active=optionFrame(b,ChooseWallArt,i,d.art[side]==i);
        artSample({b.x+3,b.y+4,b.w-6,b.h-(compact ? 22 : 29)},i);
        label(pictures[i],midX(b),bottom(b)-(compact ? 10 : 13),12,active ? pine : ink,true,.5,b.w-5);
    }
    y+=h+(compact ? 5 : 14);
    title("CEILING LIGHT",lights[d.lamp]);
    for (int i=0;i<ceilingLampCount;++i) {
        Rect b=optionCell({x,y,w,h},i,ceilingLampCount,4);
        bool active=optionFrame(b,ChooseLamp,i,d.lamp==i);
        lampSample({b.x+4,b.y+5,b.w-8,fmin(30,b.h-23)},i);
        label(lights[i],midX(b),bottom(b)-(compact ? 10 : 13),12,active ? pine : ink,true,.5,b.w-5);
    }
    y+=h+(compact ? 5 : 14);
    title("ROOM LIGHTS",nullptr);
    for (int i=0;i<4;++i) {
        Rect b=optionCell({x,y,w,40},i,4,4);
        bool active=optionFrame(b,SetLighting,settings[i],d.lighting==settings[i]);
        label(levels[i],midX(b),midY(b),12.5,active ? pine : ink,true,.5,b.w-4);
    }
    if (bottom(panel)>y+106) {
        label("Underlined walls have room for art.",x,y+68,13,muted,false,0,w);
        label("Switch to Night to see the lights.",x,y+90,13,muted,false,0,w);
    }
}

static void roomPanel(Rect panel,const Space &s,bool compact) {
    fill(panel,paper);
    Rect content=inset(panel,compact ? 10 : 17);
    double x=content.x,y=content.y,w=content.w;
    if (app.wall.first) {
        const Plan &plan=walkPlan();
        int link=linkIndex(plan,s.id,app.wall.second);
        if (link>=0) {
            doorControls(content,plan,s,plan.spaces[findSpace(plan,app.wall.second)],link);
            return;
        }
    }
    if (app.room.entrance) {entrancePanel(content,s,compact);return;}
    if (app.room.windowSide>=0) {windowPanel(content,s,compact);return;}
    if (app.room.category==StyleTab) {stylePanel(content,s,compact);return;}
    if (app.room.category==DecorTab) {decorPanel(content,s,compact);return;}
    if (s.kind==Stairs) {
        const Plan &plan=walkPlan();
        bool above=linkedFlight(plan,s,1)>=0,below=linkedFlight(plan,s,-1)>=0;
        StairRun run=stairRun(plan,s);
        bool shortStep=run.tread<mm(250)-epsilon;
        char notes[94];
        stairNotes(notes,sizeof(notes),run,plan.metric);
        label(notes,x,y+10,12.5,shortStep ? warning : muted,true,0,w);
        label("Stair shape   /   Entry side",x,y+31,12.5,ink,true,0,w);
        stairControls({x,y+47,w,86},s);
        double half=(w-6)*.5;
        button({x,y+139,half,40},ToggleWalls,0,NoIcon,s.wallFree ? "Add walls" : "Remove walls",false,false,true);
        if (s.floor==plan.floors-1 && plan.floors<floorLimit && !app.room.resume)
            button({x+half+6,y+139,half,40},NewFloor,0,AddIcon,"Add floor above",false,true);
        else if (above && !app.room.resume)
            button({x+half+6,y+139,half,40},ChooseInterior,plan.spaces[linkedFlight(plan,s,1)].id,FloorIcon,"View above",false,true);
        else if (below) button({x+half+6,y+139,half,40},ChooseInterior,plan.spaces[linkedFlight(plan,s,-1)].id,FloorIcon,"View below",false,true);
        if (!s.wallFree) {
            button({x,y+185,half,40},EditWindows,0,GridIcon,"Windows",false,false,true);
            if (!s.floor && !shortStep) button({x+half+6,y+185,half,40},EditEntrance,-1,NoIcon,"Entry door",false,false,true);
        }
        if (shortStep && !app.menu && !app.room.resume)
            button({x+half+6,y+185,half,40},CheckPlan,0,NoIcon,"Check steps",false,false,true);
        return;
    }
    bool movable=movableRoom(s.kind);
    if (movable && (app.room.item || app.room.catalogue)) {drawFurniturePanel(content,s,compact);return;}
    int available;
    bool options=choices(s.kind,available)!=nullptr;
    int category=app.room.category;
    if (!options && category==0) category=1;
    if (hasFittings(s.kind)) {
        bool details=category==FittingTab || category==SurfaceTab;
        bool equipment=category==EquipmentTab;
        Rect row={x,y,w,compact ? 40. : 38.};
        const char *title=s.kind==Kitchen ? "Appliances" : "Bath";
        if (compact) {
            const char *tabs[]={"Layout","Fittings",title,"Colour","Finish"};
            const int pages[]={ArrangementTab,FittingTab,EquipmentTab,ColourTab,FinishTab};
            double slot=(w-16)/5;
            double extra=s.kind==Kitchen ? slot*.27 : 0;
            double start=x;
            for (int i=0;i<5;++i) {
                double span=slot+(i==2 ? extra : -extra*.25);
                bool active=pages[i]==FittingTab ? details : pages[i]==category;
                Rect tab={start,y,span,row.h};
                optionFrame(tab,RoomCategory,pages[i],active);
                label(tabs[i],midX(tab),midY(tab),12.4,active ? pine : ink,true,.5,tab.w-5);
                start+=span+4;
            }
        } else {
            button(optionCell(row,0,3,4),RoomCategory,ArrangementTab,NoIcon,"Layout",!details && !equipment,false,true);
            button(optionCell(row,1,3,4),RoomCategory,FittingTab,NoIcon,"Fittings",details,false,true);
            button(optionCell(row,2,3,4),RoomCategory,EquipmentTab,NoIcon,title,equipment,false,true);
        }
        if (equipment) {
            equipmentPanel({x,y+49,w,bottom(content)-y-49},s,compact);
            return;
        }
        y+=49;
        if (details) {
            fittingPanel({x,y,w,bottom(content)-y},s,compact);
            return;
        }
    } else if (compact) {
        int n=(options ? 3 : 2)+int(movable);
        const char *names[]={"Layout","Colours","Finishes"};
        for (int i=0;i<n;++i) {
            int index=options ? i : i+1;
            if (index==3) button(optionCell({x,y,w,40},i,n),AddFurniture,0,NoIcon,"+ Item",false,true);
            else button(optionCell({x,y,w,40},i,n),RoomCategory,index,NoIcon,names[index],category==index,false,true);
        }
        y+=49;
    } else {
        label(furnishingTitle(s.kind),x,y+11,18,ink,true,0,w);
        y+=37;
        if (movable) {
            button({x,y,w-91,39},AddFurniture,0,AddIcon,"Add furniture",false,true);
            button({x+w-84,y,84,39},ClearFurniture,0,NoIcon,"Empty",false,false,true);
            y+=49;
        }
    }
    if (options && (!compact || category==0)) y=arrangements({x,y,w,0},s,compact);
    if (!compact || category==1) y=paletteOptions({x,y,w,0},s.decor,compact);
    if (!compact || category==2) {
        samples({x,y,w,0},s,false,compact);
        y+=compact ? 84 : 66;
        if (enclosed(s)) samples({x,y,w,0},s,true,compact);
        else if (compact && movable) button({x,y+3,w,40},ClearFurniture,0,TrashIcon,"Empty space",false,false,true);
    }
}

static void roomTitle(Rect r,const Space &s) {
    const char *title=spaceName(s);
    r.w=fmin(r.w,textWidth(title,15,true)+55);
    fill(r,contains(r,app.mouse) ? 0x425a69 : 0x344653,3);
    label(title,r.x+12,midY(r),15,paper,true,0,r.w-39);
    icon(ChevronIcon,right(r)-17,midY(r),highlight,16);
    target(r,BrowseFloors,ChooseInterior,"Choose another room");
}

void stairControls(Rect area,const Space &room) {
    double step=(area.w+5)/3;
    StairRun run=stairRun(walkPlan(),room);
    const char *forms[]={"Straight","Left first","Right first"};
    int selected=!run.folded ? 0 : run.rightFirst ? 2 : 1;
    for (int i=0;i<3;++i)
        button({area.x+i*step,area.y,step-5,40},ChooseStairForm,i+1,NoIcon,forms[i],selected==i,false,true);
    const char *entrances[]={"Front","Left","Back","Right"};
    const char *approaches[]={"Walk in from the front","Walk in from the left","Walk in from the back","Walk in from the right"};
    step=(area.w+5)/4;
    for (int i=0;i<4;++i)
        button({area.x+i*step,area.y+46,step-5,40},TurnStairs,i,NoIcon,entrances[i],roomTurn(room)==i,false,true,approaches[i]);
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
    double footer=app.touch ? 0 : 59;
    Rect frame={side,bottom(strip),rightWidth,base-bottom(strip)-footer};
    app.view.canvas=frame;
    if (app.room.category==StyleTab && app.room.windowSide<0) prepareStylePictures(plan,s);
    if (app.room.inside) drawInteriorView(plan,frame);
    else if (app.room.flat) roomPlan(plan,s);
    else drawModel(plan,s.floor,app.room.outside ? app.modelView : FloorCutaway);
    if (!app.room.flat && (app.room.windowSide>=0 || app.wall.first) && !app.exporting) markOpening();
    drawOpeningDrag();
    if (app.touch) {
        fill({side,0,rightWidth,header},graphite);
        roomTitle({side+4,3,rightWidth-231,header-6},s);
    } else {
        commandBar(width,"Interiors");
        roomTitle({side+5,5,rightWidth-279,36},s);
    }
    if (!app.room.flat) {
        double w=app.touch ? 42 : 86;
        commandButton({width-180-w,3,w,header-6},SaveView,CameraIcon,app.touch ? nullptr : "Photo",false,false,"Save this view without controls (P)");
    }
    commandButton({width-177,3,42,header-6},canUndo() ? Undo : None,UndoIcon,nullptr);
    commandButton({width-134,3,42,header-6},canRedo() ? Redo : None,RedoIcon,nullptr);
    commandButton({width-86,6,78,header-12},LeaveRoom,app.room.resume ? NoIcon : CheckIcon,app.room.resume ? "Resume" : "Done",false,true);
    fill(strip,paper);
    line(side,bottom(strip)-.5,width,bottom(strip)-.5,edge);
    double split=width-(app.touch ? fmin(261,rightWidth-96) : 337);
    if (app.touch) {
        double w=split-side-54;
        button({side+4,header+3,w,39},Rotate,0,RotateIcon,w>=65 ? "Turn" : nullptr,false,false,true,"Turn layout");
        button({split-46,header+3,41,39},Measure,0,RulerIcon,nullptr,false,false,true,"Measure");
    } else {
        char info[128];
        Rect size=roomMeasurement(s);
        char w[30],d[30],amount[36];
        squareText(amount,sizeof(amount),area(size),plan.metric);
        shortDistance(w,sizeof(w),size.w,plan.metric);
        shortDistance(d,sizeof(d),size.h,plan.metric);
        snprintf(info,sizeof(info),"%s    /    %s%s × %s    /    %s",levelName(s.floor),
                 app.insideSizes && (enclosed(s) || deck(s.kind)) ? "Inside  " : "",w,d,amount);
        label(info,side+17,midY(strip),13,muted,true,0,split-side-28);
    }
    bool editing=app.room.windowSide>=0;
    bool outside=editing && !flat(plan.plot);
    double step=(width-split-8)/(app.room.resume && !outside ? 3 : 4);
    button({split,header+4,step-5,37},RoomPlan,0,app.touch ? NoIcon : PlotIcon,"Plan",app.room.flat,false,true);
    button({split+step-1,header+4,step-9,37},RoomModel,0,app.touch ? NoIcon : CubeIcon,"3D",!app.room.flat && !app.room.inside && !app.room.outside,false,true);
    button({split+2*step-6,header+4,step+3,37},RoomInside,0,app.touch ? NoIcon : EyeIcon,"Inside",app.room.inside,false,true);
    if (outside) button({split+3*step+1,header+4,step-3,37},RoomOutside,0,NoIcon,"Outside",app.room.outside,false,true);
    else if (!app.room.resume) button({split+3*step+1,header+4,step-3,37},EnterWalk,0,NoIcon,"Walk",false,true);
    if (!app.touch) {
        fill({side,base-footer,rightWidth,footer},paper);
        line(side,base-footer,width,base-footer,edge);
        double y=base-48;
        button({side+12,y,108,36},Rotate,0,RotateIcon,s.kind==Stairs ? "Turn 90°" : "Turn layout",false,false,true);
        button({side+126,y,103,36},Measure,0,RulerIcon,"Measure",false,false,true);
        if (app.room.inside) {
            button({width-133,y,36,36},TurnModel,-1,UndoIcon,nullptr,false,false,true,"Look left");
            button({width-93,y,36,36},TurnModel,1,RedoIcon,nullptr,false,false,true,"Look right");
        } else {
            button({width-133,y,36,36},ZoomOut,0,MinusIcon,nullptr,false,false,true);
            button({width-93,y,36,36},ZoomIn,0,AddIcon,nullptr,false,false,true);
        }
        button({width-53,y,40,36},Fit,0,FitIcon,nullptr,false,false,true);
        if (rightWidth>645) {
            bool marked=!app.room.flat && (app.opening.axis.x || app.opening.axis.y);
            const char *help=editing && marked ? "Drag ends to resize    /    Centre to move    /    Delete to remove" :
                             editing ? "Select a wall or an opening to edit" :
                             app.wall.first ? "Drag the doorway to move    /    Delete to remove" :
                             app.room.inside ? "Drag to look    /    Click an item to edit" :
                             movableRoom(s.kind) ? "Click furniture to edit    /    Drag to move" :
                             s.kind==Bath ? "Drag fittings to a wall    /    Click to change" :
                             s.kind==Kitchen ? "Drag the fridge or island    /    Click to change" : "Scroll to zoom";
            label(help,midX(frame)+50,y+18,12,muted,false,.5,rightWidth-390);
        }
    } else button({width-52,base-48,42,40},Fit,0,FitIcon,nullptr,false,false,true);
    bool hasNext=false;
    for (int i=0;i<plan.spaces.count;++i) {
        if (plan.spaces[i].floor==s.floor && i!=index) {hasNext=true;break;}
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
    if (!app.room.flat && app.room.proposal==Automatic && !app.blocked && app.room.obstruction<0 && app.messageUntil<=now())
        lightButton({side+9,frame.y+8,app.touch ? 45. : 96.,app.touch ? 43. : 33.});
    if (enclosed(s) && !app.blocked && app.room.proposal==Automatic && app.messageUntil<=now() && (editing || app.room.obstruction<0)) {
        double x=side+9+(app.room.flat || app.room.obstruction>=0 ? 0 : app.touch ? 50 : 102);
        double h=app.touch ? 43 : 33;
        bool entry=!s.floor;
        double gap=app.touch ? 4 : 6;
        double y=frame.y+8;
        if (editing) {
            double size=app.touch ? 64 : 89;
            button({x,y,size,h},EditWindows,0,NoIcon,"Room",false,false,true);
            x+=size+gap;
            button({x,y,app.touch ? 80. : 105.,h},WindowSide,app.room.windowSide,app.touch ? NoIcon : GridIcon,
                   "Window",!app.room.entrance,false,true);
            x+=(app.touch ? 80 : 105)+gap;
            if (entry) button({x,y,app.touch ? 91. : 112.,h},EditEntrance,app.room.windowSide,NoIcon,"Entry door",app.room.entrance,false,true);
        } else {
            double size=app.touch ? 77 : 107;
            button({x,y,size,h},EditWindows,0,app.touch ? NoIcon : GridIcon,"Windows",false,false,true);
            x+=size+gap;
            if (entry) {
                size=app.touch ? 48 : 95;
                button({x,y,size,h},EditEntrance,-1,NoIcon,app.touch ? "Door" : "Entry door",false,false,true);
                x+=size+gap;
            }
            bool styles=app.room.category==StyleTab;
            Rect b={x,y,app.touch ? 64. : 99.,h};
            button(b,RoomCategory,styles ? ArrangementTab : StyleTab,NoIcon,nullptr,styles,false,true,"Try a complete room style");
            if (!app.touch) {
                constexpr Color shades[]={0xc28b55,0x5b937c,0x34486b};
                for (int i=0;i<3;++i) fill({b.x+8+i*5,midY(b)-8,4,16},shades[i],1);
            }
            label(styles ? "Room" : "Styles",midX(b)+(app.touch ? 0 : 9),midY(b),13,styles ? pine : ink,true,.5,b.w-(app.touch ? 6 : 32));
            bool decor=app.room.category==DecorTab;
            Rect next={right(b)+gap,b.y,fmin(app.touch ? 71. : 99.,width-right(b)-gap-6),b.h};
            button(next,RoomCategory,decor ? ArrangementTab : DecorTab,NoIcon,decor ? "Room" : "Decor",decor,false,true,
                   "Choose wall finishes, art and lighting");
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
        drawMessage(app.message,{midX(frame),frame.y+26},frame.w-16,app.error);
    } else if (hasFittings(s.kind) && s.decor.count && !furnitureFits(plan,s)) {
        double w=fmin(frame.w-12,396);
        Rect bar={midX(frame)-w*.5,frame.y+5,w,51};
        fill(bar,graphite,4,.97);
        label("Positions no longer fit",bar.x+12,midY(bar),13,0xffc59e,true,0,w-114);
        button({right(bar)-95,bar.y+5,90,41},ResetFittings,0,NoIcon,"Reset",false,true);
    } else if (app.blocked || (s.decor.layout==Individual && !furnitureFits(plan,s))) {
        drawMessage(app.blocked ? app.refusal : "Furniture overlaps. Move a piece or change layout.",
                    {midX(frame),frame.y+26},frame.w-16,true);
    } else if (app.room.obstruction>=0 && app.drag!=MoveFurniture) {
        double width=fmin(frame.w-(app.touch && editing ? 68 : 12),392);
        Rect bar={midX(frame)-width*.5-(app.touch && editing ? 26 : 0),editing ? bottom(frame)-57 : frame.y+5,width,51};
        fill(bar,graphite,4,.96);
        label("Doorway blocked",bar.x+12,midY(bar),13,0xffc59e,true,0,width-143);
        button({right(bar)-123,bar.y+5,118,41},ClearDoorway,0,NoIcon,"Clear path",false,true);
    } else if (s.decor.layout!=Automatic && !configurationFits(s.decor.layout,s.bounds)) {
        char text[124];
        snprintf(text,sizeof(text),"%s no longer fits. Showing Auto.",configurationName(s.decor.layout));
        double w=fmin(frame.w-16,textWidth(text,13,true)+28);
        fill({midX(frame)-w/2,frame.y+8,w,35},warning,4,.96);
        label(text,midX(frame),frame.y+25,13,paper,true,.5,w-12);
    }
    double detailLeft=frame.x+7;
    if (app.room.windowSide<0 && hasFittings(s.kind) && s.decor.count && app.messageUntil<=now() && app.room.proposal==Automatic &&
        app.room.obstruction<0 && !app.blocked && furnitureFits(plan,s)) {
        Rect reset={right(frame)-157,frame.y+8,148,34};
        if (app.touch) {
            reset={frame.x+9,bottom(frame)-48,frame.w<420 ? 84. : 117.,40};
            detailLeft=right(reset)+6;
        }
        button(reset,ResetFittings,0,UndoIcon,app.touch ? (reset.w<90 ? "Reset" : "Reset spots") : "Reset positions",
               false,false,true,"Restore the original fixture positions");
    }
    if (app.room.item && hasFittings(s.kind) && app.messageUntil<=now() && app.room.proposal==Automatic) {
        Fittings set=roomFittings(plan,s);
        int i=app.room.item-1;
        if (i<set.count) {
            const Fitting &item=set.pieces[i];
            Rect r=item.bounds;
            double w=item.turn%2 ? r.h : r.w,d=item.turn%2 ? r.w : r.h;
            char detail[100];
            char across[32],along[32];
            shortDistance(across,sizeof(across),w,plan.metric);
            shortDistance(along,sizeof(along),d,plan.metric);
            double end=right(frame)-(app.touch ? 58 : 7);
            bool compact=end-detailLeft<265;
            snprintf(detail,sizeof(detail),"%s%s%s × %s",compact ? "" : articleName(item.article),compact ? "" : "    ",across,along);
            double width=fmin(end-detailLeft,textWidth(detail,13,true)+27);
            Rect measure={(detailLeft+end-width)*.5,bottom(frame)-(app.touch ? 44 : 38),width,32};
            fill(measure,graphite,4,.95);
            label(detail,midX(measure),midY(measure),13,paper,true,.5,width-12);
        }
    }
    roomPanel(panel,s,compact);
    if (portrait) line(0,panel.y,width,panel.y,edge);
    else line(side-.5,top,side-.5,height,edge);
}
