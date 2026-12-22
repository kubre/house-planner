#include "planner.h"
#include "model.h"

static constexpr int levelsPerPage=20;
static constexpr int roomsPerPage=6;

static int currentFloor(Action action) {
    if (action==PreviewFloor) return app.ideaLevel;
    if (action==InteriorFloor) return app.interiorFloor;
    if (action==VisitFloor) return app.walk.level;
    if (action==CompareFloor) return app.comparisonFloor;
    if (action==DetailsFloor) return app.detailsFloor;
    return app.level;
}

static int floorCount(Action action) {
    if (action==CompareFloor) return (int)fmax(app.plan.floors,designs[app.comparedPlan].plan.floors);
    return walkPlan().floors;
}

bool handleFloorPicker(Action action,int value) {
    app.dirty=true;
    if (action==BrowseFloors) {
        app.floorPicker=(Action)value;
        if (app.floorPicker==ChooseInterior) {
            app.interiorFloor=app.menu==HouseIdeas ? app.ideaLevel : app.level;
            app.floorPage=0;
            if (app.room.id) {
                const Plan &plan=walkPlan();
                int position=0;
                for (int i=0;i<plan.spaces.count;++i) {
                    const Space &s=plan.spaces[i];
                    if (s.id==app.room.id) {app.floorPage=position/roomsPerPage;break;}
                    if (s.floor==app.interiorFloor && s.kind!=Cutout) ++position;
                }
            }
        } else app.floorPage=currentFloor(app.floorPicker)/levelsPerPage;
        app.walk.approaching=false;
        app.floorSample=app.homeSample={};
        app.messageUntil=0;
        return true;
    }
    if (action==InteriorFloor || (app.floorPicker==InteriorFloor && (action==CloseFloors || action==Cancel))) {
        if (action==InteriorFloor) app.interiorFloor=(int)limit(value,0,walkPlan().floors-1);
        app.floorPicker=ChooseInterior;
        app.floorPage=0;
        return true;
    }
    if (action==FloorPage && app.floorPicker==ChooseInterior) {
        app.floorPage=(int)limit(value,0,walkPlan().spaces.count/roomsPerPage);
        return true;
    }
    if (action==FloorPage) {
        int pages=(floorCount(app.floorPicker)+levelsPerPage-1)/levelsPerPage;
        app.floorPage=(int)limit(value,0,pages-1);
        return true;
    }
    app.floorPicker=None;
    return action==CloseFloors || action==Cancel;
}

static void levelStep(Rect r,Action action,int value,bool next) {
    button(r,action,value,NoIcon,nullptr,false,false,true,next ? "Next floor" : "Previous floor");
    cairo_save(pen);
    cairo_translate(pen,midX(r),midY(r));
    cairo_rotate(pen,next ? -pi*.5 : pi*.5);
    icon(ChevronIcon,0,0,action ? pine : edge,17);
    cairo_restore(pen);
}

void floorNavigation(Rect r,Action action,int level,int floors) {
    double w=fmin(r.h+6,43);
    levelStep({r.x,r.y,w,r.h},level ? action : None,level-1,false);
    levelStep({right(r)-w,r.y,w,r.h},level+1<floors ? action : None,level+1,true);
    char title[52];
    snprintf(title,sizeof(title),"%s  /  %d",levelName(level),floors);
    button({r.x+w+4,r.y,r.w-2*w-8,r.h},BrowseFloors,action,FloorIcon,title,true,false,true,"Choose a floor");
}

static void roomLocation(const Plot &plot,Rect room,Rect frame) {
    double scale=fmin(frame.w/plot.width,frame.h/depth(plot));
    double x=midX(frame)-plot.width*scale*.5,y=midY(frame)-depth(plot)*scale*.5;
    Point points[6];
    int count=outline(plot,false,points);
    for (int i=0;i<count;++i) points[i]={x+points[i].x*scale,y+points[i].y*scale};
    poly(points,count,0xe9eff1);
    poly(points,count,0x92a7b0,1);
    fill({x+room.x*scale,y+room.y*scale,room.w*scale,room.h*scale},pine);
}

static void roomDirectory(double width,double height) {
    constexpr int perPage=roomsPerPage;
    const Plan &plan=walkPlan();
    int indexes[perPage]={};
    int count=0,first=app.floorPage*perPage;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.floor!=app.interiorFloor || room.kind==Cutout) continue;
        if (count>=first && count<first+perPage) indexes[count-first]=i;
        ++count;
    }
    if (first && first>=count) {
        app.floorPage=(int)fmax(0,ceil(count/double(perPage))-1);
        roomDirectory(width,height);
        return;
    }
    bool portrait=width<563;
    int columns=portrait && height>=440 ? 2 : 3;
    int rows=(int)ceil(fmax(1,fmin(count,perPage))/columns);
    double w=fmin(687,width-16);
    double top=portrait ? 100 : 69;
    double footer=count>perPage ? 62 : 11;
    double cellHeight=fmin(portrait ? 148 : 177,(height-top-footer-18)/rows);
    double cellWidth=(w-18)/columns;
    double h=top+cellHeight*rows+footer;
    Rect panel={(width-w)*.5,(height-h)*.5,w,h};
    app.targetCount=0;
    fill({0,0,width,height},graphite,0,.44);
    target({0,0,width,height},CloseFloors);
    card(panel,7);
    label("Interiors",panel.x+16,panel.y+(portrait ? 25 : 32),18,ink,true,0,154);
    button({right(panel)-52,panel.y+(portrait ? 4 : 10),43,43},CloseFloors,0,CloseIcon,nullptr,false,false,false,"Close");
    Rect floor=portrait ? Rect{panel.x+12,panel.y+49,w-24,41} : Rect{right(panel)-333,panel.y+11,263,41};
    if (plan.floors>1) floorNavigation(floor,InteriorFloor,app.interiorFloor,plan.floors);
    else if (!flat(plan.plot)) label("Ground floor",midX(floor),midY(floor),14,muted,true,.5);
    if (!count) label(flat(plan.plot) ? "No rooms yet." : "No rooms on this floor.",midX(panel),panel.y+top+cellHeight*.5,14,muted,true,.5,w-32);
    for (int j=0;j<perPage && j<count-first;++j) {
        const Space &s=plan.spaces[indexes[j]];
        Rect cell={panel.x+12+j%columns*cellWidth,panel.y+top+j/columns*cellHeight,cellWidth-6,cellHeight-6};
        bool active=s.id==app.room.id,over=contains(cell,app.mouse);
        fill(cell,active ? mint : over ? canvas : paper,4);
        border(inset(cell,.75),active || over ? pine : edge,active ? 1.75 : 1,4);
        target(cell,ChooseInterior,s.id);
        bool detail=cell.h>=98;
        double base=bottom(cell)-(detail ? 36 : 16);
        Rect sample={cell.x+12,cell.y+8,cell.w-24,base-cell.y-24};
        double location=fmin(sample.h,limit(cell.w*.17,22,36));
        roomLocation(plan.plot,s.bounds,{cell.x+7,cell.y+8,location,location});
        double scale=fmin((cell.w-2*location-23)/s.bounds.w,sample.h/s.bounds.h);
        double a=s.bounds.w*scale,b=s.bounds.h*scale;
        Rect image={midX(sample)-a*.5,midY(sample)-b*.5,a,b};
        fill(image,types[s.kind].fill);
        drawContents(plan,s,image,scale);
        border(image,types[s.kind].ink,1.1);
        if (active) {circle(right(cell)-15,cell.y+15,9,pine);icon(CheckIcon,right(cell)-15,cell.y+15,paper,13);}
        label(spaceName(s),midX(cell),base,14,active || over ? pine : ink,true,.5,cell.w-12);
        if (detail) {
            char size[90];
            snprintf(size,sizeof(size),"%.2f × %.2f %s",s.bounds.w*unit(plan),s.bounds.h*unit(plan),lengthUnit());
            label(size,midX(cell),base+20,12.6,muted,false,.5,cell.w-12);
        }
    }
    if (count>perPage) {
        double y=bottom(panel)-54;
        button({panel.x+12,y,99,43},first ? FloorPage : None,app.floorPage-1,NoIcon,"Previous",false,false,true);
        char pages[60];
        snprintf(pages,sizeof(pages),"%d / %d",app.floorPage+1,(count+perPage-1)/perPage);
        label(pages,midX(panel),y+21,13,ink,true,.5,w-226);
        button({right(panel)-111,y,99,43},first+perPage<count ? FloorPage : None,app.floorPage+1,NoIcon,"Next",false,false,true);
    }
}

void drawFloorPicker(double width,double height) {
    if (app.floorPicker==ChooseInterior) {roomDirectory(width,height);return;}
    Action action=app.floorPicker;
    int count=floorCount(action);
    int active=currentFloor(action);
    int pages=(count+levelsPerPage-1)/levelsPerPage;
    if (!count) {app.floorPicker=None;return;}
    int first=app.floorPage*levelsPerPage;
    int end=(int)fmin(count,first+levelsPerPage);
    bool detail=width>=600 && height>=480;
    bool range=pages>1;
    int columns=width<390 && height>480 ? 4 : 5;
    int rows=(int)ceil(fmin(count,levelsPerPage)/columns);
    double w=fmin(width-16,detail ? 658. : 462.);
    double header=detail ? 68 : 54;
    double footer=range ? (detail ? 92 : 69) : 11;
    double stepY=fmin(detail ? 75 : 54,(height-16-header-footer)/rows);
    double h=header+rows*stepY+footer;
    double stepX=(w-24)/columns;
    Rect panel={(width-w)*.5,(height-h)*.5,w,h};
    app.targetCount=0;
    fill({0,0,width,height},graphite,0,.4);
    target({0,0,width,height},CloseFloors);
    card(panel,6);
    char title[64];
    snprintf(title,sizeof(title),"Choose floor    /    %d levels",count);
    label(title,panel.x+16,panel.y+header*.5,detail ? 18 : 15,ink,true,0,w-75);
    button({right(panel)-52,panel.y+(header-42)*.5,42,42},CloseFloors,0,CloseIcon,nullptr);
    int rooms[levelsPerPage]={};
    const Plan &plan=walkPlan();
    if (detail) {
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor>=first && s.floor<end) ++rooms[s.floor-first];
        }
    }
    for (int i=first;i<end;++i) {
        int place=i-first;
        Rect b={panel.x+14+place%columns*stepX,panel.y+header+place/columns*stepY,stepX-4,stepY-5};
        bool selected=i==active;
        button(b,action,i,NoIcon,nullptr,false,selected,true);
        char text[56];
        if (i && !detail) snprintf(text,sizeof(text),"%d",i);
        if (detail && i) snprintf(text,sizeof(text),"%s floor",levelName(i));
        label(!i ? (detail ? "Ground" : "G") : text,midX(b),midY(b)-(detail ? 10 : 0),
              detail ? 14 : 15,selected ? paper : ink,true,.5,b.w-7);
        if (detail) {
            if (action==CompareFloor) snprintf(text,sizeof(text),"%.2f %s",i*storeyHeight*unit(plan),lengthUnit());
            else if (rooms[place]) snprintf(text,sizeof(text),"%d %s",rooms[place],rooms[place]==1 ? "space" : "spaces");
            else snprintf(text,sizeof(text),"Empty");
            label(text,midX(b),midY(b)+11,12,selected ? paper : muted,false,.5,b.w-8);
        }
    }
    if (!range) return;
    double y=bottom(panel)-footer+5;
    double size=(w-29)*.25;
    for (int i=0;i<4;++i) {
        int page=i==0 ? 0 : i==1 ? app.floorPage-1 : i==2 ? app.floorPage+1 : pages-1;
        const char *names[]={"First","Previous","Next","Last"};
        bool available=page!=app.floorPage && page>=0 && page<pages;
        button({panel.x+14+size*i,y,size-3,42},available ? FloorPage : None,page,NoIcon,names[i],false,false,true);
    }
    int stops=(int)fmin(pages,detail ? 27 : 12);
    double cell=(w-32)/stops;
    for (int i=0;i<stops;++i) {
        int page=(int)round(i*(pages-1.)/(stops-1));
        int current=(int)round(app.floorPage*(stops-1.)/(pages-1));
        Rect section={panel.x+16+cell*i,y+43,cell,footer-49};
        fill({section.x+1,midY(section)-2,cell-2,4},current==i ? pine : edge,2);
        target(section,FloorPage,page);
    }
}
