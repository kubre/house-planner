#include "planner.h"
#include "model.h"

static constexpr int levelsPerPage=20;

static int currentFloor(Action action) {
    if (action==PreviewFloor) return app.ideaLevel;
    if (action==VisitFloor) return app.walk.level;
    if (action==CompareFloor) return app.comparisonFloor;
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
        app.floorPage=currentFloor(app.floorPicker)/levelsPerPage;
        app.walk.approaching=false;
        app.floorSample=app.homeSample={};
        app.messageUntil=0;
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

void drawFloorPicker(double width,double height) {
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
