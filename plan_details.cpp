#include "planner.h"
#include "fittings.h"

void detailsAction(Action action,int value) {
    app.dirty=true;
    if (action==PlanDetails) {
        if (app.field && !finishField()) return;
        app.detailsSection=flat(app.plan.plot) ? RoomDetails : SiteDetails;
        app.detailsInside=true;
        app.detailsFloor=app.level;
        app.roomPage=0;
        app.menu=PlanDetails;
        app.messageUntil=0;
        app.floorSample=app.homeSample={};
        return;
    }
    if (action==DetailsTab) {
        app.detailsSection=(DetailsSection)value;
        app.roomPage=0;
        return;
    }
    if (action==DetailsFloor) {
        app.detailsFloor=(int)limit(value,0,app.plan.floors-1);
        app.roomPage=0;
        return;
    }
    if (action==RoomPage) {
        app.roomPage=value;
        return;
    }
    if (action==SizeBasis) {
        app.detailsInside=value!=0;
        return;
    }
    app.menu=None;
    if (action==Cancel) return;
    cancelEdit();
    app.selected=app.lastAdded=0;
    app.scroll=0;
    app.hand=false;
    app.step=app.plan.spaces.count ? Rooms : Land;
    if (action==DetailsModel || action==DetailsPlan || action==DetailsWalk || action==CheckPlan ||
        action==ChooseInterior || action==SelectStairs) {
        app.level=app.detailsFloor;
        if (app.plan.spaces.count || action==DetailsPlan) app.step=Rooms;
    }
    if (app.model) execute(ShowPlan);
    if (action==DetailsPlan) return;
    if (action==DetailsModel || action==DetailsWalk) {
        if (!app.plan.spaces.count && app.touch) {
            execute(EditRoads);
            if (hasSetbacks(app.plan.plot)) execute(SelectSiteTab,SetbacksTab);
        }
        execute(ShowModel);
        if (action==DetailsWalk) startWalk(app.level,value);
    } else if (action==SelectStairs) {
        int index=findSpace(app.plan,value);
        if (index>=0) app.level=app.plan.spaces[index].floor;
        execute(SelectStairs,value);
    } else execute(action,value);
}

static void rowBackground(Rect r,Action action,int value) {
    if (contains(r,app.mouse)) fill(r,mint,3);
    line(r.x,bottom(r)-.5,right(r),bottom(r)-.5,edge);
    icon(ChevronIcon,right(r)-10,midY(r),pine,14);
    target(r,action,value);
}

static void areaText(char *text,int capacity,double feet,bool metric,int digits=2) {
    char value[40];
    number(value,sizeof(value),feet*(metric ? metresPerFoot*metresPerFoot : 1),digits);
    snprintf(text,capacity,"%s %s",value,metric ? "m²" : "ft²");
}

static void boundaryText(char *text,int size,int side) {
    const Plot &plot=app.plan.plot;
    const Boundary &b=plot.surroundings[side];
    char value[30],width[30];
    if (plot.sides[side]==Road) {
        siteLength(width,sizeof(width),b.roadWidth);
        if (approachSide(plot,side)>=0 && b.approachWidth && b.approachWidth<b.roadWidth) {
            siteLength(value,sizeof(value),b.approachWidth);
            snprintf(text,size,"Road  %s%s to %s",b.estimatedApproach ? "≈ " : "",value,width);
        } else snprintf(text,size,"%s road   ·   %s",side==plot.mainRoad ? "Main" : "Side",width);
    } else if (layoutBoundary(plot,side)) snprintf(text,size,"Layout boundary");
    else if (b.plotNumber) snprintf(text,size,"Plot %d%s",b.plotNumber,closedBoundary(plot,side) ? "   ·   No openings" : "");
    else if (plot.sides[side]==Neighbour) {
        siteLength(value,sizeof(value),b.houseHeight);
        snprintf(text,size,"%s   ·   %s high",b.houseGap<epsilon && setback(plot,side)<epsilon ? "Shared wall" : "House",value);
    } else snprintf(text,size,"%s%s",plot.sides[side]==Trees ? "Trees" : "Open land",closedBoundary(plot,side) ? "   ·   No openings" : "");
}

static void siteDetails(Rect r) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    double inside=buildableArea(p);
    bool estimated=estimatedSetbacks(p);
    bool compact=r.h<365;
    bool wide=r.w>=430;
    char value[120],land[52],insideText[52],xLength[28],yLength[28];
    double x=r.x,y=r.y,w=r.w,end=right(r);
    double head=compact ? 56 : 97;
    areaText(land,sizeof(land),p.area,plan.metric,3);
    areaText(insideText,sizeof(insideText),inside,plan.metric);
    label("Land area",x,y+9,12.5,muted,true);
    label(hasSetbacks(p) ? "Inside setbacks" : "Setbacks",end,y+9,12.5,muted,true,1);
    snprintf(value,sizeof(value),"%s%s",estimated ? "≈ " : "",hasSetbacks(p) ? insideText : "None entered");
    label(land,x,y+32,compact ? 17 : 22,ink,true,0,w*.48);
    label(value,end,y+32,compact ? 17 : 22,pine,true,1,w*.5);
    if (!compact) {
        areaText(land,sizeof(land),p.area,!plan.metric,3);
        areaText(insideText,sizeof(insideText),inside,!plan.metric);
        label(land,x,y+56,13,muted,false,0,w*.48);
        if (hasSetbacks(p)) label(insideText,end,y+56,13,muted,false,1,w*.48);
        else label("Set each side below",end,y+56,13,muted,false,1,w*.5);
    }
    double bar=y+head-11;
    fill({x,bar,w,5},0xdde7d2,2);
    fill({x,bar,w*limit(inside/p.area,0,1),5},pine,2);
    y+=head;
    if (r.h>385) {
        siteLength(xLength,sizeof(xLength),p.width);
        siteLength(yLength,sizeof(yLength),depth(p));
        snprintf(value,sizeof(value),"%s × %s",xLength,yLength);
        label(p.shape==Rectangle ? "Plot size" : "Overall size",x,y+13,13,muted);
        label(value,end,y+13,14,ink,true,1,w-96);
        y+=25;
        if (hasSetbacks(p) && p.shape==Rectangle) {
            Rect box=envelope(p);
            siteLength(xLength,sizeof(xLength),box.w);
            siteLength(yLength,sizeof(yLength),box.h);
            snprintf(value,sizeof(value),"%s × %s",xLength,yLength);
            label("Inside setbacks",x,y+13,13,muted);
            label(value,end,y+13,14,pine,true,1,w-116);
            y+=25;
        }
        y+=8;
    }
    double note=compact ? 24 : 51;
    double step=fmin(64,(bottom(r)-note-y-27)/4);
    label("SIDE  /  SURROUNDINGS",x+3,y+12,11.5,muted,true,0,w-143);
    label("SETBACK",end-26,y+12,11.5,muted,true,1);
    y+=25;
    line(x,y,end,y,edge);
    const Side sides[]={FrontSide,BackSide,LeftSide,RightSide};
    for (Side side:sides) {
        Rect row={x,y,w,step};
        rowBackground(row,SelectSetback,side);
        char context[120],gap[50];
        boundaryText(context,sizeof(context),side);
        setbackLabel(gap,sizeof(gap),p,side);
        bool shortfall=shortSetback(p,side);
        Color tone=shortfall ? warning : pine;
        double center=midY(row);
        bool inlineLabel=wide && step<43;
        label(sideNames[side],x+4,center-(inlineLabel ? 0 : 9),14,ink,true);
        label(context,x+(inlineLabel ? 65 : 4),center+(inlineLabel ? 0 : 9),12.5,muted,false,0,w-(inlineLabel ? 190 : 132));
        label(gap,end-26,center-(shortfall && !inlineLabel ? 9 : 0),14,tone,true,1,98);
        if (shortfall && !inlineLabel) label("Below limit",end-26,center+9,12,warning,true,1,98);
        y+=step;
    }
    if (compact) {
        label(estimated ? "≈ Estimated from the layout. Confirm before building." : "Select a side to set the gap and check its limit.",x,y+13,12,estimated ? warning : muted,true,0,w);
        return;
    }
    y+=10;
    label(estimated ? "≈ Setbacks estimated from the dashed outline." : "Select a side to edit its setback.",x,y+9,13,estimated ? warning : pine,true,0,w);
    label(estimated ? "Confirm these gaps with the planning authority." : "Check local rules before using these dimensions.",x,y+29,12.5,muted,false,0,w);
    if (bottom(r)-y>=103) {
        const SunStudy &sun=p.sun;
        char date[24];
        studyDate(date,sizeof(date),sun.day);
        SunPosition position=sunPosition(sun);
        if (sun.northSet && position.elevation>0)
            snprintf(value,sizeof(value),"%s   ·   %02d:%02d solar   ·   Sun %.1f° above horizon",date,sun.minutes/60,sun.minutes%60,position.elevation*180/pi);
        if (sun.northSet && position.elevation<=0)
            snprintf(value,sizeof(value),"%s   ·   %02d:%02d solar   ·   Sun below horizon",date,sun.minutes/60,sun.minutes%60);
        Rect row={x,y+49,w,51};
        rowBackground(row,SelectSiteTab,SunTab);
        icon(SunIcon,x+16,midY(row),0x9f6725,22);
        label("Direct sunlight",x+35,row.y+14,14,ink,true);
        label(sun.northSet ? value : "Set north and latitude to study shade.",x+35,row.y+34,12.5,muted,false,0,w-59);
    }
}

static void roomDetails(Rect r) {
    const Plan &plan=app.plan;
    int level=app.detailsFloor;
    int count=0;
    double inside=0,open=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level || s.kind==Cutout) continue;
        ++count;
        double size=area(app.detailsInside ? clearInside(plan,s) : s.bounds);
        if (enclosed(s)) inside+=size;
        else open+=size;
    }
    double x=r.x,y=r.y,w=r.w,end=right(r);
    double mode=w>=375 ? 136 : 117;
    if (flat(plan.plot)) label("Room sizes",x,y+21,17,ink,true);
    else floorNavigation({x,y,w-mode-8,41},DetailsFloor,level,plan.floors);
    button({end-mode,y,mode*.5-2,41},SizeBasis,0,NoIcon,"Plan",!app.detailsInside,false,true);
    button({end-mode*.5+2,y,mode*.5-2,41},SizeBasis,1,NoIcon,"Inside",app.detailsInside,false,true);
    y+=47;
    if (!count) {
        icon(SpacesIcon,midX(r),midY(r)-40,pine,34);
        label(flat(plan.plot) ? "No rooms yet" : "No spaces on this floor",midX(r),midY(r),17,ink,true,.5,w);
        button({midX(r)-96,midY(r)+24,192,41},DetailsPlan,0,AddIcon,flat(plan.plot) ? "Plan rooms" : "Plan this floor",false,true);
        return;
    }
    char value[128],enclosedText[48],outsideText[48];
    areaText(enclosedText,sizeof(enclosedText),inside,plan.metric,plan.metric ? 2 : 1);
    areaText(outsideText,sizeof(outsideText),open,plan.metric,plan.metric ? 2 : 1);
    snprintf(value,sizeof(value),"Enclosed  %s     /     Open  %s",enclosedText,outsideText);
    label(value,x,y+14,15,pine,true,0,w);
    y+=33;
    double columns=w-45;
    double center=x+columns*.53;
    label("EDIT ROOM",x+5,y+11,11,muted,true);
    label(app.detailsInside ? "CLEAR SIZE" : "PLAN SIZE",center,y+11,11,muted,true,.5);
    label("AREA",end-47,y+11,11,muted,true,1);
    label("WALK",end-19,y+11,11,pine,true,.5);
    y+=24;
    line(x,y,end,y,edge);
    double room=bottom(r)-y;
    int perPage=(int)fmax(1,floor(room/44));
    if (count>perPage) perPage=(int)fmax(1,floor((room-48)/44));
    int pages=(count+perPage-1)/perPage;
    int page=(int)limit(app.roomPage,0,pages-1);
    double step=fmin(55,(room-(pages>1 ? 48 : 0))/perPage);
    int position=0;
    for (int i=0;i<plan.spaces.count && position<(page+1)*perPage;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level || s.kind==Cutout || position++<page*perPage) continue;
        Rect net=app.detailsInside ? clearInside(plan,s) : s.bounds;
        char across[32],along[32],size[80];
        shortDistance(across,sizeof(across),net.w,plan.metric);
        shortDistance(along,sizeof(along),net.h,plan.metric);
        snprintf(size,sizeof(size),"%s × %s",across,along);
        areaText(value,sizeof(value),area(net),plan.metric,plan.metric ? 2 : 1);
        Rect row={x,y,w-43,step};
        Rect walk={end-43,y,43,step};
        if (contains(row,app.mouse)) fill(row,mint,3);
        if (contains(walk,app.mouse)) fill(walk,mint,3);
        line(x,bottom(row)-.5,end,bottom(row)-.5,edge);
        fill({x+2,midY(row)-9,4,18},types[s.kind].ink,1);
        label(spaceName(s),x+11,midY(row),14,ink,true,0,columns*.31-12);
        label(size,center,midY(row),13,muted,false,.5,columns*.415);
        label(value,end-47,midY(row),13,ink,true,1,columns*.25-3);
        icon(EyeIcon,end-19,midY(walk),pine,20);
        target(row,ChooseInterior,s.id,"Edit this room");
        target(walk,DetailsWalk,s.id,"Start a walk here");
        y+=step;
    }
    if (pages>1) {
        double top=bottom(r)-42;
        button({x,top,88,42},page ? RoomPage : None,page-1,NoIcon,"Previous",false,false,true);
        snprintf(value,sizeof(value),"%d / %d",page+1,pages);
        label(value,midX(r),top+21,13,muted,true,.5);
        button({end-88,top,88,42},page+1<pages ? RoomPage : None,page+1,NoIcon,"Next",false,false,true);
    } else if (bottom(r)-y>43) {
        label("Select a room to edit it or the eye to walk inside.",x,y+16,12.5,pine,true,0,w);
        label(app.detailsInside ? "Inside sizes exclude wall edges and terrace rails." : "Plan sizes use outer faces and partition centres.",x,y+35,12,muted,false,0,w);
    }
}

static void constructionDetails(Rect r) {
    const Appearance &a=app.plan.appearance;
    const char *names[]={"Outside walls","Partitions","Square columns","Target spacing"};
    int values[]={a.exteriorMM,a.partitionMM,a.columnMM,a.bayMM};
    bool compact=r.h<350;
    double step=fmin(65,(r.h-(compact ? 50 : 131))/4);
    double y=r.y;
    char text[132];
    bool home=flat(app.plan.plot);
    if (!compact) {
        label(home ? "Walls" : "Walls and supports",r.x,y+10,17,ink,true);
        y+=34;
    }
    for (int i=0;i<(home ? 2 : 4);++i) {
        double h=fmin(43,step-4),end=right(r);
        label(names[i],r.x,y+h*.5,14,ink,true,0,r.w-167);
        button({end-162,y,42,h},AdjustConstruction,-i-1,MinusIcon,nullptr);
        snprintf(text,sizeof(text),"%d mm",values[i]);
        label(text,end-81,y+h*.5,14,pine,true,.5,76);
        button({end-42,y,42,h},AdjustConstruction,i+1,AddIcon,nullptr);
        y+=step;
    }
    if (home) {
        label("Measure your walls and enter them here.",r.x,y+11,13,muted,false,0,r.w-92);
        button({right(r)-82,y,82,41},ResetConstruction,0,NoIcon,"Reset",false,false,true);
        return;
    }
    ColumnLayout layout;
    supportColumns(app.plan,layout);
    int used=snprintf(text,sizeof(text),"%d columns",layout.columns.count);
    if (layout.shortened) used+=snprintf(text+used,sizeof(text)-used,"  ·  %d stop below a room",layout.shortened);
    if (layout.omitted) snprintf(text+used,sizeof(text)-used,"  ·  %d left out",layout.omitted);
    label(text,r.x,y+11,13,layout.omitted || layout.shortened ? warning : pine,true,0,r.w-(compact ? 86 : 0));
    label("Concept only. Ask a structural engineer.",r.x,y+31,12.5,muted,false,0,r.w-(compact ? 86 : 0));
    if (!compact && r.h>430) {
        y+=45;
        label("Columns stop where a room or opening is in the way.",r.x,y+8,13,muted,false,0,r.w);
        label("Check room sizes after changing wall thickness.",r.x,y+28,13,muted,false,0,r.w);
    }
    button({right(r)-82,compact ? y : y+48,82,41},ResetConstruction,0,NoIcon,"Reset",false,false,true);
}

static void guide(Rect r) {
    const Plan &plan=app.plan;
    int stairs=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind!=Stairs) continue;
        stairs=s.id;
        if (s.floor==app.detailsFloor) break;
    }
    bool furnished=plan.spaces.count;
    struct Topic {Icon glyph;const char *title,*detail;Action action;int value;};
    const Topic topics[]={
        {LandIcon,"Start with the area","Drag an edge. The area stays fixed.",PlotTab,0},
        {RoadIcon,"Set roads and neighbours","Move a road or give each side its own use.",SelectBoundary,plan.plot.mainRoad},
        {SunIcon,"See where sunlight falls","Set north, latitude, day and solar time.",SelectSiteTab,SunTab},
        {SpacesIcon,"Try a layout","Choose the ground floor, then the bedrooms.",HouseIdeas,0},
        {stairs ? StairIcon : FileIcon,stairs ? "Move the stairs" : "Open a furnished example",
            stairs ? "Use Centre or drag. Linked flights move together." : "Try the two-bedroom home or roof terrace.",
            stairs ? SelectStairs : BrowsePlans,stairs ? stairs : 1},
        {furnished ? PencilIcon : EyeIcon,furnished ? "Furnish a room" : "Walk the land",
            furnished ? "Choose a room for finishes, fittings and windows." : "Select a point on the ground to walk there.",
            furnished ? BrowseFloors : DetailsWalk,furnished ? ChooseInterior : 0}
    };
    double step=fmin(80,r.h/6);
    double y=r.y;
    for (const Topic &topic:topics) {
        Rect row={r.x,y,r.w,step};
        rowBackground(row,topic.action,topic.value);
        icon(topic.glyph,row.x+16,midY(row),pine,22);
        label(topic.title,row.x+37,midY(row)-9,14,ink,true,0,r.w-60);
        label(topic.detail,row.x+37,midY(row)+9,12.5,muted,false,0,r.w-60);
        y+=step;
    }
    if (bottom(r)-y>42) {
        label("Keep a copy before you try a new layout.",r.x,y+16,13,pine,true,0,r.w);
        label("Save a .house file to move between devices.",r.x,y+35,12.5,muted,false,0,r.w);
    }
}

void drawPlanDetails(double width,double height) {
    bool shortView=height<530;
    bool split=width>=850 && !shortView;
    double gap=shortView ? 9 : width<600 ? 15 : 24;
    double sheetWidth=fmin(width,split ? 1150 : shortView ? 800 : 600);
    double sheetHeight=fmin(height,835);
    double x=(width-sheetWidth)*.5;
    Rect sheet={x,50,sheetWidth,sheetHeight-50};
    fill({0,0,width,50},graphite);
    drawMark(x+9,7,36);
    label(app.plan.name,x+55,25,16,paper,true,0,sheetWidth-154);
    commandButton({right(sheet)-92,4,85,42},Cancel,CheckIcon,"Done",false,true);
    double panelWidth=split ? fmin(490,sheetWidth*.49) : sheetWidth;
    Rect panel={x,50,panelWidth,sheet.h};
    fill(panel,paper);
    double left=panel.x+gap;
    double w=shortView ? 154 : panel.w-gap*2;
    double top=panel.y+gap;
    if (split) {
        Rect drawing={right(panel)+gap,top,sheetWidth-panel.w-gap*2,sheet.h-gap*2};
        double scale=fmin((drawing.w-114)/app.plan.plot.width,(drawing.h-155)/depth(app.plan.plot));
        int previous=app.targetCount;
        drawComparisonFloor(app.plan,app.detailsFloor,drawing,scale);
        app.targetCount=previous;
        char title[80],floor[48];
        floorTitle(floor,sizeof(floor),app.detailsFloor);
        bool home=flat(app.plan.plot);
        if (home) snprintf(title,sizeof(title),"Floor plan");
        else snprintf(title,sizeof(title),"%s   /   %d %s",floor,app.plan.floors,app.plan.floors==1 ? "level" : "levels");
        label(home || app.plan.spaces.count ? title : "Site plan",midX(drawing),drawing.y+18,16,ink,true,.5,drawing.w);
        label("Select the drawing to edit this plan",midX(drawing),bottom(drawing)-15,13,pine,true,.5,drawing.w);
        target(drawing,DetailsPlan);
    }
    const char *tabs[]={"Site","Rooms","Build","Guide"};
    double rowStep=fmin(45,(panel.h-gap*2)/7);
    int firstTab=flat(app.plan.plot) ? RoomDetails : SiteDetails,count=flat(app.plan.plot) ? 2 : 4;
    for (int i=0;i<count;++i) {
        double step=(w+5)/count;
        Rect cell=shortView ? Rect{left,top+i*rowStep,w,rowStep-3} : Rect{left+i*step,top,step-5,42};
        button(cell,DetailsTab,firstTab+i,NoIcon,tabs[firstTab+i],firstTab+i==app.detailsSection,false,true);
    }
    Rect content=shortView ? Rect{left+w+gap*2,top,panel.w-w-gap*4,panel.h-gap*2} :
        Rect{left,top+55,w,panel.h-gap*2-111};
    if (app.detailsSection==SiteDetails) siteDetails(content);
    else if (app.detailsSection==RoomDetails) roomDetails(content);
    else if (app.detailsSection==ConstructionDetails) constructionDetails(content);
    else guide(content);
    double end=bottom(panel)-gap;
    bool rooms=flat(app.plan.plot) || (app.detailsSection==RoomDetails && app.plan.spaces.count);
    for (int i=0;i<3;++i) {
        double step=(w+5)/3;
        Rect cell=shortView ? Rect{left,end-(3-i)*rowStep+3,w,rowStep-3} : Rect{left+i*step,end-42,step-5,42};
        Action action=i==0 ? (rooms ? CheckPlan : EditRoads) : i==1 ? DetailsModel : DetailsWalk;
        const char *title=i==0 ? (rooms ? "Check" : "Roads") : i==1 ? "3D" : "Walk";
        Icon glyph=i==0 ? (rooms ? CheckIcon : RoadIcon) : i==1 ? CubeIcon : EyeIcon;
        button(cell,action,0,glyph,title,false,i==2,true);
    }
}
