#include "touch.h"
#include "model.h"

enum Page {
    AutomaticPage, LandPage, MarginsPage, StreetsPage, RoomsPage, IdeasPage, FloorsPage, FilesPage,
    AddPage, ReadyPage, LayoutsPage, ChangePage, SplitPage, MorePage, DesignPage, DetailPage, InspectPage, ConfirmPage
};

struct Phone {
    Page page;
    Rect canvas,panel;
    Point press,stick,look;
    Target control;
    bool drag,pointer,moving,looking,upper;
    unsigned long long pressed;
    double forward,across;
    int firstFloor;
};

static Phone phone;

static const Plan &design() {return app.menu==HouseIdeas ? proposedHome : app.plan;}
static int level() {return app.menu==HouseIdeas ? app.ideaLevel : app.level;}
static int selection() {return app.menu==HouseIdeas ? app.ideaSelected : app.selected;}

static bool ideasInModel() {
    return app.menu==HouseIdeas && app.model && app.ideaValid && !app.trialLand && !app.individualFloors && !flat(design().plot);
}

static Page tools() {
    if (app.confirmation) return ConfirmPage;
    if (app.menu==BrowsePlans) return FilesPage;
    if (app.menu==CheckPlan) return InspectPage;
    if (app.sitePanel) return StreetsPage;
    if (phone.page!=AutomaticPage) return phone.page;
    if (app.model) return ideasInModel() ? IdeasPage : DesignPage;
    if (app.anchored || app.addingRoom) return AddPage;
    if (selection()) return DetailPage;
    if (app.menu==HouseIdeas) return app.trialLand ? MarginsPage : IdeasPage;
    return app.step==Rooms ? RoomsPage : app.step==Margins ? MarginsPage : LandPage;
}

static void tile(Rect r, Action action, int value, const char *name, bool selected=false, Icon glyph=NoIcon, bool solid=false) {
    bool pressed=phone.pointer && contains(r,phone.press) && contains(r,app.mouse);
    bool active=selected || pressed;
    Color tint=solid ? paper : active ? pine : ink;
    if (!action) tint=0x9babb5;
    fill(r,solid ? pine : active ? mint : paper,5);
    border(inset(r,.5),active || solid ? pine : edge,active ? 1.4 : 1,5);
    bool pictogram=glyph!=NoIcon;
    double shift=pictogram && name ? fmin(13,r.w*.15) : 0;
    if (pictogram) icon(glyph,name ? r.x+shift+3 : midX(r),midY(r),tint,18);
    if (name) label(name,midX(r)+shift,midY(r),13.5,tint,true,.5,r.w-2*shift-9);
    target(r,action,value);
}

static Rect cell(Rect row, int i, int count, double gap=5) {
    double w=(row.w+gap)/count;
    return {row.x+i*w,row.y,w-gap,row.h};
}

static void toolName(Rect panel, const char *name, bool back=false) {
    label(name,panel.x,panel.y+16,16,ink,true,0,panel.w-(back ? 48 : 0));
    if (back) button({right(panel)-40,panel.y-5,40,40},TouchBack,0,CloseIcon,nullptr);
}

static void valueText(char *buffer,size_t capacity,double length) {
    lengthText(buffer,(int)capacity,length,design().metric,3);
}

static void shapeChoice(Rect r,int value) {
    const char *names[]={"Square","Wide","Deep","Taper","L-shape"};
    Plot p=design().plot;
    double ratio=p.width/depth(p);
    int current=p.shape==Corner ? 4 : p.shape==Taper ? 3 : ratio>1.08 ? 1 : ratio<.92 ? 2 : 0;
    bool active=value==current;
    fill(r,active ? mint : paper,5);
    border(inset(r,.5),active ? pine : edge,active ? 1.5 : 1,5);
    double w=value==1 ? 31 : value==2 ? 17 : 24,h=value==1 ? 16 : 22;
    double x=midX(r)-w/2,y=r.y+(r.h-17-h)/2;
    Point shape[]={{x,y},{x+w*.6,y},{x+w*.6,y+h*.43},{x+w,y+h*.43},{x+w,y+h},{x,y+h}};
    if (value!=4) {
        shape[0].x+=value==3 ? 4 : 0;
        shape[1]={x+w-(value==3 ? 4 : 0),y};
        shape[2]=shape[4];shape[3]=shape[5];
    }
    poly(shape,value==4 ? 6 : 4,active ? 0x2c8b8d : 0xdce8df);
    poly(shape,value==4 ? 6 : 4,active ? pine : 0x617975,1.4);
    label(names[value],midX(r),bottom(r)-11,12,active ? pine : ink,true,.5,r.w-6);
    target(r,ChooseProportions,value);
}

static void spaceTile(Rect r, Kind kind, Action action, int value, const char *name, bool selected=false) {
    fill(r,selected ? mint : paper,5);
    border(inset(r,.5),selected ? pine : edge,selected ? 1.6 : 1,5);
    Rect picture={r.x+5,r.y+4,r.w-10,r.h-24};
    double scale=fmin(picture.w/types[kind].width,picture.h/types[kind].depth);
    double w=scale*types[kind].width,h=scale*types[kind].depth;
    Rect rect={midX(picture)-w*.5,midY(picture)-h*.5,w,h};
    fill(rect,types[kind].fill,2);
    cairo_save(pen);clip(rect,2);
    drawContents(kind,rect,scale,0);
    cairo_restore(pen);
    if (kind==Custom) {dash(3,3);border(inset(rect,1),pine,1.2);dash();}
    label(name,midX(r),bottom(r)-11,12.5,selected ? pine : ink,true,.5,r.w-6);
    target(r,action,value);
}

static void groundChoices(Rect r,bool start) {
    const char *names[]={"Garden + car","Parking","Garden","Living"};
    Kind ground[]={Garden,Parking,Garden,Hall};
    for (int i=0;i<4;++i) {
        Rect b=cell(r,i,4);
        if (i==0) {
            groundOption(b,GardenAndParking,start);
            continue;
        }
        spaceTile(b,ground[i],start ? StartHome : GroundChoice,i,names[i],!start && app.options.ground==i);
    }
}

static void landTools(Rect r) {
    bool trial=app.menu==HouseIdeas;
    bool metric=design().metric;
    char amount[32],text[64];
    number(amount,sizeof(amount),design().plot.area*squareUnit(design()),3);
    snprintf(text,sizeof(text),"%s %s",amount,areaUnit());
    double y=r.y;
    Plot p=design().plot;
    int columns=p.shape==Corner ? 3 : 2;
    if (!trial) {
        Icon edit=columns==3 && r.w<358 ? NoIcon : PencilIcon;
        Rect row={r.x,y,r.w,43};
        char length[32],side[48];
        valueText(length,sizeof(length),p.width);
        snprintf(side,sizeof(side),"%s wide",length);
        tile(cell(row,0,columns),EditField,Width,side,false,edit);
        valueText(length,sizeof(length),depth(p));
        snprintf(side,sizeof(side),"%s deep",length);
        tile(cell(row,1,columns),EditField,Depth,side,false,edit);
        if (columns==3) tile(cell(row,2,columns),PickCorner,(p.corner+1)%4,r.w<390 ? "Corner" : "Move corner",false,RotateIcon);
        y+=49;
        tile({r.x,y,r.w-112,43},EditField,Area,text,false,PencilIcon);
        tile({right(r)-105,y,50,43},SetFeet,0,"ft²",!metric);
        tile({right(r)-50,y,50,43},SetMetres,0,"m²",metric);
    } else {
        label(text,r.x,y+20,17,ink,true);
    }
    y+=49;
    for (int i=0;i<5;++i) shapeChoice(cell({r.x,y,r.w,54},i,5),i);
    y+=62;
    if (trial) {
        Rect row={r.x,y,r.w,40};
        tile(cell(row,0,columns),AdjustEdge,-1,"Deeper",false,MinusIcon);
        tile(cell(row,1,columns),AdjustEdge,1,"Wider",false,AddIcon);
        if (columns==3) tile(cell(row,2,columns),PickCorner,(p.corner+1)%4,r.w<390 ? "Corner" : "Move corner",false,RotateIcon);
        return;
    }
    if (app.plan.spaces.count) tile({r.x,y,r.w,43},HouseIdeas,0,"Try house ideas",false,HomeIcon,true);
    else {
        label("START WITH A GROUND FLOOR",r.x,y+5,10.8,muted,true);
        groundChoices({r.x,y+17,r.w,fmin(66,bottom(r)-y-17)},true);
    }
}

static void flatTools(Rect r) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    char width[36],length[36],amount[32],size[44];
    valueText(width,sizeof(width),p.width);valueText(length,sizeof(length),depth(p));
    number(amount,sizeof(amount),p.area*squareUnit(plan),2);
    snprintf(size,sizeof(size),"%s %s",amount,areaUnit());
    double y=r.y,step=(r.h+6)/5;
    Rect row={r.x,y,r.w-60,fmin(43,step-5)};
    tile(cell(row,0,3),EditField,Width,width);
    tile(cell(row,1,3),EditField,Depth,length);
    tile(cell(row,2,3),EditField,Area,size);
    tile({right(r)-54,y,54,row.h},SwitchUnits,0,plan.metric ? "m" : "ft",true);
    y+=step;
    for (int i=0;i<5;++i) shapeChoice(cell({r.x,y,r.w,step-1},i,5),i);
    y+=step+5;
    const int sides[]={BackSide,LeftSide,RightSide,FrontSide};
    for (int j=0;j<2;++j) {
        Rect choices={r.x+82,y,r.w-82,fmin(40,step-6)};
        label(j ? "Shared walls" : "Main door",r.x,midY(choices),12.5,ink,true,0,80);
        for (int i=0;i<4;++i) {
            bool door=p.sides[sides[i]]==Road;
            tile(cell(choices,i,4),j && door ? None : j ? FlatWall : FlatEntrance,sides[i],sideNames[sides[i]],j ? p.sides[sides[i]]==Neighbour : door);
        }
        y+=step-1;
    }
    int columns=p.shape==Corner ? 2 : 1;
    Rect last={r.x,y,r.w,fmin(41,bottom(r)-y)};
    tile(cell(last,0,columns),QuickAdd,Cutout,"Cut out a part",false,PlotIcon);
    if (p.shape==Corner) tile(cell(last,1,columns),PickCorner,(p.corner+1)%4,"Move corner",false,RotateIcon);
}

static void limitTools(Rect r) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    BuildingUse use=buildingUse(plan);
    double limits[]={p.coverLimit,p.ratioLimit,p.heightLimit},used[]={use.cover,use.ratio,use.height};
    double height=fmin(58,r.h/3);
    for (int i=0;i<3;++i) {
        const char *names[]={"Ground cover","FSI (FAR)","Height"};
        Field id=(Field)(CoverLimit+i);
        char now[40],value[32]="No limit",size[32];
        double y=r.y+i*height,h=fmin(43,height-4);
        bool over=limits[i] && used[i]>limits[i]+.0001;
        shortDistance(size,sizeof(size),use.height,plan.metric);
        if (i==0) snprintf(now,sizeof(now),"Now %.0f%%",use.cover);
        else if (i==1) snprintf(now,sizeof(now),"Now %.2f",use.ratio);
        else snprintf(now,sizeof(now),"Now %s",size);
        if (limits[i]) {
            if (i==0) snprintf(value,sizeof(value),"%g%%",p.coverLimit);
            else if (i==1) snprintf(value,sizeof(value),"%g",p.ratioLimit);
            else shortDistance(value,sizeof(value),p.heightLimit,plan.metric);
        }
        label(names[i],r.x+4,y+h/2-8,13.5,ink,true,0,r.w-200);
        label(now,r.x+4,y+h/2+10,12,over ? warning : muted,over,0,r.w-200);
        tile({right(r)-192,y,44,h},NudgeLimit,-id,nullptr,false,MinusIcon);
        tile({right(r)-143,y,94,h},NudgeLimit,limits[i] ? 0 : id,value);
        tile({right(r)-44,y,44,h},NudgeLimit,id,nullptr,false,AddIcon);
    }
}

static void placeLimits(Rect r) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    BuildingUse use=buildingUse(plan);
    double y=houseForms(r.x,r.y,fmax(330,r.w));
    if (sharedSide(p)>=0) {
        sharedWall({r.x+4,y,r.w-4,34});
        y+=38;
    }
    bool outside=placeRules(plan).outside;
    const char *notice=outside ? "This rulebook gives no gaps for this plot, road or height. Ask your local authority." : findPlace(p.place)->note;
    if (notice[0]) y=wrappedText(notice,r.x+4,y+7,r.w-8,12,outside ? warning : muted)-6;
    double height=fmin(40,(bottom(r)-y)/(p.coverLimit ? 4 : 3));
    for (int i=p.coverLimit ? 0 : 1;i<3;++i) {
        double limit=i==2 ? p.heightLimit : i ? p.ratioLimit : p.coverLimit,used=i==2 ? use.height : i ? use.ratio : use.cover;
        bool over=limit && used>limit+.0001;
        char now[32],most[32],text[72];
        if (i==2) {
            lengthText(now,sizeof(now),used,app.plan.metric);
            lengthText(most,sizeof(most),limit,app.plan.metric);
        } else {
            snprintf(now,sizeof(now),i ? "%.2f" : "%.0f%%",used);
            snprintf(most,sizeof(most),i ? "%.4g" : "%g%%",limit);
        }
        if (limit) snprintf(text,sizeof(text),"%s of %s",now,most);
        else snprintf(text,sizeof(text),"%s, no limit",now);
        const char *names[]={"Ground cover","Floor area (FSI)",use.parkingFree ? "Height above parking" : "Height"};
        label(names[i],r.x+4,y+height/2-3,13.5,ink,true);
        label(text,right(r)-4,y+height/2-3,13.5,over ? warning : pine,true,1);
        if (limit) {
            fill({r.x+4,y+height-6,r.w-8,4},edge,2);
            fill({r.x+4,y+height-6,(r.w-8)*fmin(1,used/limit),4},over ? warning : 0x2f9a63,2);
        }
        y+=height;
    }
    RuleCheck checks[ruleCheckLimit];
    int count=ruleChecks(plan,checks),broken=0,first=-1;
    for (int i=0;i<count;++i) if (checks[i].status==RuleBroken) {
        ++broken;
        if (first<0) first=i;
    }
    if (!count) return;
    char text[110];
    if (!broken) snprintf(text,sizeof(text),"Bathrooms, stairs and parking fit");
    else if (broken==1) snprintf(text,sizeof(text),"%s: %s",checks[first].name,checks[first].text);
    else snprintf(text,sizeof(text),"%s: %s  +%d",checks[first].name,checks[first].text,broken-1);
    icon(broken ? CloseIcon : CheckIcon,r.x+12,y+height/2,broken ? warning : 0x2f9a63,16);
    label(text,r.x+27,y+height/2,13,broken ? warning : muted,false,0,r.w-31);
}

static void marginTools(Rect r) {
    const Locality *place=findPlace(design().plot.place);
    if (app.menu!=HouseIdeas) tile({r.x,r.y-5,r.w-111,36},BrowsePlaces,0,place ? place->name : hasSetbacks(design().plot) || hasBuildingLimits(design().plot) || design().plot.setbackMode!=EnforceSetbacks ? "Custom rules" : "Find your city",false,LandIcon);
    else toolName(r,estimatedSetbacks(design().plot) ? "Estimated gaps" : "Building rules");
    bool limits=app.menu!=HouseIdeas && design().plot.setbackMode!=IgnoreSetbacks;
    if (limits) tile({right(r)-103,r.y-5,103,36},ShowLimits,0,app.limits ? "Setbacks" : "Limits",app.limits);
    else tile({right(r)-103,r.y-5,103,36},ChooseGap,0,"Clear gaps");
    const char *names[]={"Front","Back","Left","Right"};
    double y=r.y+38;
    if (app.menu!=HouseIdeas) {
        setbackModes({r.x,y,r.w,38});
        y+=42;
    }
    if (limits && app.limits) {
        Rect area={r.x,y,r.w,bottom(r)-y};
        if (rulebook(design().plot.place)) placeLimits(area);
        else limitTools(area);
        return;
    }
    double height=fmin(47,(bottom(r)-y)/4);
    bool outside=placeRules(design()).outside;
    for (int i=0;i<4;++i) {
        Field field=(Field)(Front+i);
        char text[32];valueText(text,sizeof(text),gapValue(design().plot,field));
        label(names[i],r.x+4,y+height/2,14,app.activeEdge==field ? pine : ink,true);
        if (outside && gapValue(design().plot,field)<epsilon) label("No rule found",r.x+54,y+height/2,12.5,muted);
        tile({right(r)-192,y+2,44,height-4},NudgeGap,-field,nullptr,false,MinusIcon);
        tile({right(r)-143,y+2,94,height-4},EditField,field,text,app.activeEdge==field);
        tile({right(r)-44,y+2,44,height-4},NudgeGap,field,nullptr,false,AddIcon);
        y+=height;
    }
}

static void ideaTools(Rect r) {
    if (!app.ideaValid) {
        toolName(r,"Try a layout that fits");
        for (int i=0;i<app.alternativeCount;++i) {
            const Plan &p=layouts[i];
            char text[96],across[32];
            lengthText(across,sizeof(across),p.plot.width,p.metric);
            snprintf(text,sizeof(text),"%d beds   /   %d floors   /   %s wide",p.requirements.bedrooms,p.floors,across);
            tile({r.x,r.y+38+46*i,r.w,40},ChooseLayout,i,text,false,HomeIcon);
        }
        tile({r.x,bottom(r)-44,r.w,42},Cancel,0,"Return to the plot");
        return;
    }
    if (app.individualFloors) {
        toolName(r,"Edit by floor");
        double y=r.y+36;
        tile(cell({r.x,y,r.w,47},0,2),TouchPage,FloorsPage,"Floors",false,FloorIcon);
        tile(cell({r.x,y,r.w,47},1,2),TouchPage,AddPage,"Add room",false,AddIcon,true);
        y+=55;
        tile(cell({r.x,y,r.w,47},0,2),NewFloor,0,"Add floor",false,AddIcon);
        tile(cell({r.x,y,r.w,47},1,2),CopyFloor,0,"Copy floor",false,CopyIcon);
        y+=55;
        tile({r.x,y,r.w,47},RoofTerrace,0,roofFloor(design())<0 ? "Add roof with stairs" : "Go to the roof",false,StairIcon);
        return;
    }
    const HomeOptions &o=app.options;
    double y=r.y;
    label("Bedrooms",r.x,y+19,13,ink,true);
    for (int i=0;i<5;++i) {
        char count[3];snprintf(count,sizeof(count),"%d",i);
        tile(cell({r.x+76,y,r.w-76,40},i,5),BedroomChoice,i,count,o.bedrooms==i);
    }
    y+=47;
    groundChoices({r.x,y,r.w,59},false);
    y+=66;
    int extras[]={Dining,Office,Balcony};
    for (int i=0;i<3;++i)
        tile(cell({r.x,y,r.w,40},i,3),ToggleExtra,extras[i],types[extras[i]].name,i==0 ? o.dining : i==1 ? o.office : o.balcony);
    y+=49;
    double height=limit(bottom(r)-y,40,82);
    for (int i=0;i<layoutCount;++i) {
        const Plan &plan=layouts[i];
        if (!plan.floors) continue;
        Rect option=cell({r.x,y,r.w-79,height},i,layoutCount);
        miniature(plan,option,app.ideaLevel<plan.floors ? app.ideaLevel : plan.floors-1);
        bool active=app.activeLayout==i;
        border(option,active ? pine : edge,active ? 2.4 : 1,3);
        target(option,ChooseLayout,i,layoutNames[i]);
    }
    tile({right(r)-74,y,74,height},FlipHome,0,"Flip",false,RotateIcon);
}

static void roomChoices(Rect r, Page page) {
    bool trial=app.menu==HouseIdeas;
    bool upper=level()>0;
    const char *title=page==ChangePage ? "Replace room" : page==SplitPage ? "Split room" : app.anchored ? "Place here" : "Add a space";
    toolName(r,title,true);
    if (page==SplitPage) tile({right(r)-151,r.y,105,33},ChangeDivision,0,"Turn split",false,RotateIcon);
    else if (app.anchored) tile({right(r)-155,r.y,112,34},TouchPage,AddPage,"Find space");
    const Kind ground[]={Custom,Stairs,Parking,Garden,Hall,Kitchen,Dining,Bedroom,Bath,Office,Balcony,Terrace,Passage,Utility,Gym};
    const Kind upstairs[]={Custom,Stairs,Hall,Bedroom,Kitchen,Dining,Bath,Office,Gym,Balcony,Utility,Passage,Terrace,Garden,Parking};
    const Kind apartment[]={Custom,Hall,Kitchen,Dining,Bedroom,Bath,Office,Balcony,Passage,Utility,Gym,Cutout};
    bool home=flat(app.plan.plot);
    const Kind *order=home ? apartment : upper ? upstairs : ground;
    double y=r.y+39;
    int n=0;
    double step=fmin(65,(r.h-35)/3);
    for (int i=0;i<(home ? 12 : 15);++i) {
        Kind k=order[i];
        if (k==Cutout && page==SplitPage) continue;
        if (k==Stairs && (trial || page!=AddPage)) continue;
        if (trial && upper && page==AddPage && (k==Parking || k==Garden)) continue;
        int columns=5;
        Rect b=cell({r.x,y+(n/columns)*step,r.w,step-5},n%columns,columns);
        spaceTile(b,k,ChooseTouchRoom,k,k==Custom ? "Open area" : types[k].name);
        ++n;
    }
}

static void readyFloors(Rect r) {
    int ideas[floorIdeaCount],count=fittingFloorIdeas(ideas);
    if (!count) {
        label(flat(app.plan.plot) ? "Too small for these. Add rooms yourself." : "Nothing fits around these stairs.",r.x,r.y+14,14,muted,false,0,r.w);
        return;
    }
    int columns=count>6 ? 4 : 3;
    double height=fmin(92,(r.h+5)/2-5);
    for (int i=0;i<count;++i)
        floorIdeaTile(cell({r.x,r.y+i/columns*(height+5),r.w,height},i%columns,columns),ideas[i]);
}

static void layoutTools(Rect r) {
    bool wide=r.h<r.w*.8;
    double top=r.y-4,y=otherLayouts({r.x,top,r.w,wide ? fmin(150,r.h-58) : fmin(300,r.h-58)},wide ? 4 : 2);
    if (y==top) {
        toolName(r,"Other layouts",true);
        label("Needs two rooms that can move.",r.x,r.y+42,13,muted,false,0,r.w);
        y+=66;
    } else button({right(r)-40,r.y-5,40,40},TouchBack,0,CloseIcon,nullptr);
    if (y<top+80) {
        label("Ready-made floors",r.x,y+10,14,ink,true);
        y+=28;
        readyFloors({r.x,y,r.w,bottom(r)-y});
        return;
    }
    tile({r.x,y+4,r.w,42},Arrange,0,"Fit rooms",false,PlotIcon);
}

static void roofTools(Rect r) {
    double foot=bottom(r)-43;
    if (roofPieceSelected()) {
        double y=roofItemControls(r.x,r.y,r.w,42)+10;
        roofTiles({r.x,y,r.w,fmin(76,foot-y-8)},4,5);
    } else {
        roofTiles({r.x,r.y,r.w,92},4,5);
        double y=r.y+100;
        tile(cell({r.x,y,r.w,43},0,2),CoverStairs,0,"Room over stairs",roofStairsCovered(),StairIcon);
        tile(cell({r.x,y,r.w,43},1,2),ChooseInterior,largestTerrace(),"Plants, seating");
    }
    tile({r.x,foot,r.w,43},TouchPage,FloorsPage,"Floors",false,FloorIcon);
}

static void roomsTools(Rect r) {
    if (roofShown()) {roofTools(r);return;}
    bool occupied=false;
    for (int i=0;i<app.plan.spaces.count;++i) {
        const Space &s=app.plan.spaces[i];
        if (s.floor==app.level && s.kind!=Stairs && s.kind!=Cutout) occupied=true;
    }
    double y=r.y;
    bool home=flat(app.plan.plot);
    tile(cell({r.x,y,r.w,46},0,home ? 1 : 2),TouchPage,AddPage,"Add a space",false,AddIcon,true);
    if (!home) tile(cell({r.x,y,r.w,46},1,2),TouchPage,FloorsPage,"Floors",false,FloorIcon);
    y+=55;
    if (!occupied) {
        readyFloors({r.x,y,r.w,bottom(r)-y});
        return;
    }
    if (home) {
        tile(cell({r.x,y+7,r.w,46},0,2),TouchPage,ReadyPage,"Ready-made",false,PlotIcon);
        tile(cell({r.x,y+7,r.w,46},1,2),TouchPage,LayoutsPage,"Other layouts",false,SpacesIcon);
        y+=62;
        tile(cell({r.x,y,r.w,43},0,3),ToggleFurniture,0,"Furniture",app.furniture,EyeIcon);
        tile(cell({r.x,y,r.w,43},1,3),ToggleSizes,0,"Sizes",app.showSizes);
        tile(cell({r.x,y,r.w,43},2,3),ToggleGrid,0,"Grid",app.grid,GridIcon);
        return;
    }
    tile(cell({r.x,y,r.w,46},0,2),TouchPage,ReadyPage,"Ready-made",false,PlotIcon);
    tile(cell({r.x,y,r.w,46},1,2),TouchPage,LayoutsPage,"Other layouts",false,SpacesIcon);
    label("Tap a room to change it.",r.x,y+64,14,ink,true,0,r.w);
    y+=80;
    tile(cell({r.x,y,r.w,41},0,3),ToggleFurniture,0,"Furniture",app.furniture);
    tile(cell({r.x,y,r.w,41},1,3),ToggleSizes,0,"Sizes",app.showSizes);
    tile(cell({r.x,y,r.w,41},2,3),ToggleGrid,0,"Grid",app.grid);
}

static void lengthStep(Rect r,Field field,double length) {
    char text[26];
    int step=field==SpaceWidth ? 2 : 3;
    tile({r.x,r.y,42,r.h},ChangeSize,-step,nullptr,false,MinusIcon);
    tile({right(r)-42,r.y,42,r.h},ChangeSize,step,nullptr,false,AddIcon);
    Rect value={r.x+45,r.y,r.w-90,r.h};
    shortDistance(text,sizeof(text),length,design().metric);
    label(field==SpaceWidth ? "Width" : "Depth",midX(value),value.y+12,12,muted,false,.5,value.w);
    label(text,midX(value),value.y+31,14,pine,true,.5,value.w);
    target(value,EditField,field);
}

static void roomTools(Rect r) {
    const Plan &plan=design();
    int index=findSpace(plan,selection());
    if (index<0) return;
    const Space &s=plan.spaces[index];
    bool trial=app.menu==HouseIdeas;
    double y=r.y;
    bool swapping=trial ? app.ideaSwap : app.swapSource!=0;
    if (swapping || (app.linkSource && !trial)) {
        toolName(r,swapping ? "Tap the room to swap with" : "Tap the room to join");
        tile({r.x,r.y+50,r.w,46},swapping ? Swap : StartLink,0,"Cancel",false,CloseIcon);
        return;
    }
    if (app.wall.first) {
        int link=linkIndex(plan,s.id,app.wall.second);
        int other=findSpace(plan,app.wall.second);
        if (link>=0 && other>=0 && opening(plan,s,plan.spaces[other],plan.links[link].door).width>0) {
            doorControls(r,plan,s,plan.spaces[other],link);
            return;
        }
    }
    if (!trial && app.balconyRoom==s.id && !app.wall.first) {
        balconyControls(r);
        return;
    }
    bool inside=(enclosed(s) || deck(s.kind)) && s.kind!=Stairs && !app.wall.first;
    double amountWidth=fmin(91,r.w*.286);
    if (s.kind==Stairs && !app.wall.first) {
        tile({r.x,y-6,r.w-147,41},FurnishRoom,0,"Flight & 3D",false,StairIcon);
        tile({right(r)-141,y-6,92,41},Rotate,0,"Turn 90°",false,RotateIcon);
    } else label(spaceName(s),r.x,y+16,16,ink,true,0,r.w-55-amountWidth);
    button({right(r)-40,y-5,40,40},TouchBack,0,CloseIcon,nullptr);
    Rect size=inside ? roomMeasurement(s) : s.bounds;
    char text[64];
    squareText(text,sizeof(text),area(size),plan.metric);
    if (s.kind!=Stairs && !app.wall.first) {
        Rect amountField={right(r)-43-amountWidth,y-3,amountWidth,38};
        fill(amountField,mint,3);
        target(amountField,EditField,Size);
        label(text,midX(amountField),midY(amountField),13,pine,true,.5,amountWidth-5);
    } else if (s.kind!=Stairs) label(text,right(r)-49,y+16,13,pine,true,1,98);
    y+=38;
    if (app.wall.first) {
        int second=findSpace(plan,app.wall.second);
        if (second>=0) {
            const Space &other=plan.spaces[second];
            bool door=linked(plan,s.id,other.id);
            snprintf(text,sizeof(text),"Wall to %.39s",spaceName(other));
            label(text,r.x,y+18,14,muted,true,0,r.w);
            tile({r.x,y+39,r.w,46},ToggleDoor,0,door ? "Close doorway" : "Add doorway",false,LinkIcon,true);
            if (!door && removableWall(plan,s,other)) {
                tile({r.x,y+93,r.w,44},DoorForm,NoPartition,"Remove wall",false,PlotIcon);
                y+=48;
            } else if (!door && (s.kind==Stairs || other.kind==Stairs)) {
                label("Only the wall at the landing can be removed.",r.x,y+110,13,muted,false,0,r.w);
                y+=40;
            }
            if (canJoin(s,other)) tile({r.x,y+93,r.w,46},JoinRooms,0,"Join rooms",false,PlotIcon);
            return;
        }
    }
    if (s.kind==Stairs) {
        tile(cell({r.x,y,r.w,42},0,2),ToggleWalls,0,s.wallFree ? "Add walls" : "Remove walls",s.wallFree);
        if (s.floor==plan.floors-1)
            tile(cell({r.x,y,r.w,42},1,2),NewFloor,0,"Add floor above",false,AddIcon,true);
        else if (!trial && linkedFlight(plan,s,1)<0)
            tile(cell({r.x,y,r.w,42},1,2),AddStairs,s.floor+1,"Connect above",false,StairIcon,true);
        else tile(cell({r.x,y,r.w,42},1,2),trial ? PreviewFloor : ChangeFloor,s.floor+1,"Floor above",false,FloorIcon,true);
        y+=48;
        double side=fmin(r.w*.5,bottom(r)-y);
        stairMap({r.x,y,side,side},plan,s);
        double x=r.x+side+14;
        label("Move the stairs",x,y+22,15,ink,true,0,right(r)-x);
        wrappedText("Tap a place on this map, or drag the stairs on the plan.",x,y+48,right(r)-x,13,muted);
        return;
    }
    if (s.kind!=Cutout) {
        lengthStep(cell({r.x,y,r.w,42},0,2,8),SpaceWidth,size.w);
        lengthStep(cell({r.x,y,r.w,42},1,2,8),SpaceDepth,size.h);
    }
    y+=47;
    tile(cell({r.x,y,r.w,42},0,3),Rotate,0,"Turn",false,RotateIcon);
    tile(cell({r.x,y,r.w,42},1,3),TouchPage,ChangePage,"Change");
    tile(cell({r.x,y,r.w,42},2,3),Remove,0,"Remove");
    y+=47;
    double main=s.kind==Cutout ? 0 : r.w*.667;
    if (main) tile({r.x,y,main-3,42},FurnishRoom,0,furnishingTitle(s.kind),false,CubeIcon,true);
    tile({r.x+main+(main ? 2 : 0),y,r.w-main-(main ? 2 : 0),42},TouchPage,MorePage,"More",false,MoreIcon);
    label(s.kind==Passage ? "A passage joins rooms. Tap a wall to open it." : "Drag to move or resize. Tap a wall to open it.",
          r.x,y+54,13,muted,false,0,r.w);
}

static void moreTools(Rect r) {
    const Plan &plan=design();
    int index=findSpace(plan,selection());
    if (index<0) return;
    const Space &s=plan.spaces[index];
    bool trial=app.menu==HouseIdeas;
    toolName(r,spaceName(s),true);
    struct Choice {Action action;int value;const char *name;Icon glyph;bool selected;} choices[8];
    int count=0;
    choices[count++]={EditField,Name,"Rename",PencilIcon,false};
    choices[count++]={EditField,Size,"Set area",PencilIcon,false};
    choices[count++]={TouchPage,SplitPage,"Split in two",PlotIcon,false};
    choices[count++]={Swap,0,"Swap places",RotateIcon,false};
    if (!trial) choices[count++]={StartLink,0,"Join by a door",LinkIcon,false};
    else choices[count++]={EnterWalk,0,"Walk",EyeIcon,false};
    if (enclosed(s.kind) && !flat(plan.plot)) choices[count++]={ToggleWalls,0,s.wallFree ? "Add walls" : "Remove all walls",GridIcon,s.wallFree};
    if (!trial && s.floor && enclosed(s) && plan.plot.shape==Rectangle) choices[count++]={BalconyPanel,1,"Balcony",AddIcon,false};
    if (enclosed(s) || deck(s.kind)) choices[count++]={SizeBasis,0,"Inside sizes",RulerIcon,app.insideSizes};
    for (int i=0;i<count;++i) {
        const Choice &c=choices[i];
        tile(cell({r.x,r.y+43+i/2*48.,r.w,42},i%2,2),c.action,c.value,c.name,c.selected,c.glyph);
    }
}

static void modelTools(Rect r) {
    double y=r.y;
    if (flat(design().plot)) {
        if (furnishedFloor(app.plan,0)) {
            interiorStyleTiles({r.x,y,r.w,r.h-50},3,app.plan);
            tile({r.x,bottom(r)-44,r.w,42},Fit,0,"Reset view",false,FitIcon);
            return;
        }
        label("Drag to turn. Pinch to zoom.",r.x,y+15,14,ink,true,0,r.w);
        label("Hold a wall, window or door, then drag.",r.x,y+39,13,muted,false,0,r.w);
        tile({r.x,y+66,r.w,46},Fit,0,"Reset view",false,FitIcon);
        return;
    }
    Rect row={r.x,y,r.w,45};
    tile(cell(row,0,3),TouchView,1,"Floor",app.modelView==FloorCutaway,PlotIcon);
    tile(cell(row,1,3),ShowExterior,0,"Exterior",exteriorView(app.modelView),HomeIcon);
    tile(cell(row,2,3),ToggleLevels,0,"All floors",app.modelView==FloorStack,FloorIcon);
    y+=58;
    if (exteriorView(app.modelView)) {
        exteriorChoices({r.x,y-9,r.w,184},design().appearance);
        return;
    } else {
        if (app.modelView==FloorCutaway && app.menu!=HouseIdeas && furnishedFloor(app.plan,app.level)) {
            interiorStyleTiles({r.x,y-9,r.w,140},3,app.plan);
            Rect row={r.x,y+137,r.w,38};
            tile(cell(row,0,2),TouchPage,FloorsPage,"Floors",false,FloorIcon);
            tile(cell(row,1,2),Fit,0,"Reset view",false,FitIcon);
            return;
        }
        label("Drag to turn. Pinch to zoom.",r.x,y+15,14,ink,true,0,r.w);
        label("Hold a wall, window or door, then drag.",r.x,y+39,13,muted,false,0,r.w);
        y+=54;
        tile(cell({r.x,y,r.w,44},0,2),TouchPage,FloorsPage,"Floors",false,FloorIcon);
        tile(cell({r.x,y,r.w,44},1,2),NewFloor,0,"Add floor",false,AddIcon);
    }
    y+=55;
    int stairs=0;
    if (app.modelView==FloorCutaway) {
        const Plan &plan=design();
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor==level() && s.kind==Stairs) {stairs=s.id;break;}
        }
    }
    Rect actions={r.x,y,r.w,46};
    if (stairs) tile(cell(actions,1,2),ChooseInterior,stairs,"Edit stairs",false,StairIcon);
    tile(stairs ? cell(actions,0,2) : actions,Fit,0,"Reset view",false,FitIcon);
}

static void floorsTools(Rect r) {
    const Plan &plan=design();
    bool trial=app.menu==HouseIdeas;
    char name[48];
    snprintf(name,sizeof(name),"Floors   /   %d",plan.floors);
    toolName(r,name,true);
    if (plan.floors>10 && !trial)
        tile({right(r)-151,r.y-6,104,39},RoofTerrace,0,"Roof",false,StairIcon);
    int start=phone.firstFloor;
    double y=r.y+38;
    for (int i=start;i<start+10 && i<plan.floors;++i) {
        int pos=i-start;
        char text[14];if (i && i==roofFloor(plan)) snprintf(text,sizeof(text),"Roof");
        else snprintf(text,sizeof(text),i ? "%d" : "G",i);
        tile(cell({r.x,y+pos/5*44.,r.w,40},pos%5,5),trial ? PreviewFloor : ChangeFloor,i,text,i==level());
    }
    y+=91;
    if (plan.floors>10) {
        tile(cell({r.x,y,r.w,38},0,3),start>0 ? TouchFloor : None,-10,"Previous");
        tile(cell({r.x,y,r.w,38},1,3),BrowseFloors,trial ? PreviewFloor : ChangeFloor,"All floors");
        tile(cell({r.x,y,r.w,38},2,3),start+10<plan.floors ? TouchFloor : None,10,"Next");
    } else if (trial && !app.individualFloors) {
        tile(cell({r.x,y,r.w,39},0,3),NewFloor,0,"Add",false,AddIcon);
        tile(cell({r.x,y,r.w,39},1,3),CopyFloor,0,"Copy",false,CopyIcon);
        tile(cell({r.x,y,r.w,39},2,3),RoofTerrace,0,"Roof",false,StairIcon);
    } else tile({r.x,y,r.w,39},RoofTerrace,0,roofFloor(plan)<0 ? "Add roof with stairs" : "Go to the roof",false,StairIcon);
    y+=46;
    if (trial && !app.individualFloors) {
        int first=app.options.ground==LivingRooms ? 1 : 2;
        for (int i=0;i<4;++i) {
            int count=i ? first+i-1 : 0;
            char value[16];snprintf(value,sizeof(value),count>1 ? "%d floors" : count ? "1 floor" : "Auto",count);
            tile(cell({r.x,y,r.w,44},i,4),SetFloorCount,count,value,count==app.options.floorCount);
        }
    } else {
        tile(cell({r.x,y,r.w,44},0,3),NewFloor,0,"Add",false,AddIcon,true);
        tile(cell({r.x,y,r.w,44},1,3),CopyFloor,0,"Copy",false,CopyIcon);
        tile(cell({r.x,y,r.w,44},2,3),trial ? RoofTerrace : plan.floors>1 ? DeleteFloor : None,0,trial ? "Roof" : "Delete",false,trial ? NoIcon : TrashIcon);
    }
}

static void inspectTools(Rect r) {
    char title[104];snprintf(title,sizeof(title),"Plan check   /   %d",app.review.count);
    toolName(r,title,true);
    if (!app.review.count) {
        label("No issues found in these checks.",r.x,r.y+67,14,pine,true,0,r.w);
        label(flat(app.plan.plot) ? "Doors and room sizes" : "Spacing, doors, stairs, drive and room sizes",r.x,r.y+94,13,muted,false,0,r.w);
        return;
    }
    int i=app.concern<0 ? 0 : app.concern;
    const Concern &issue=app.review.concerns[i];
    char text[180];
    concernText(text,sizeof(text),app.plan,issue);
    wrappedText(text,r.x,r.y+59,r.w,14,ink);
    const char *repair=repairName(app.plan,issue);
    tile({r.x,r.y+114,r.w,45},ApplyRepair,0,repair,false,CheckIcon,true);
    if (app.review.count<2) return;
    tile(cell({r.x,r.y+169,r.w,43},0,2),FixAll,0,"Fix all");
    tile(cell({r.x,r.y+169,r.w,43},1,2),ReviewConcern,(i+1)%app.review.count,"Next issue");
}

static void confirmationTools(Rect r) {
    const char *name=app.confirmation==DeleteFloor ? "Delete this floor?" :
                     app.confirmation==FurnishFloor ? flat(app.plan.plot) ? "Replace all rooms?" : "Replace this floor?" : "Clear these spaces?";
    toolName(r,name);
    label("You can undo this change.",r.x,r.y+60,14,muted);
    tile({r.x,r.y+101,r.w,46},Confirm,0,"Continue",false,CheckIcon,true);
    tile({r.x,r.y+156,r.w,44},TouchBack,0,"Cancel");
}

static void plansTools(Rect r) {
    toolName(r,!app.saved ? "Draft not saved" : app.kept ? "Saved in My plans" : "Local draft");
    tile({r.x,r.y+40,r.w,43},EditField,ProjectName,app.plan.name,false,PencilIcon);
    double y=r.y+92;
    const int columns=3;
    tile(cell({r.x,y,r.w,40},0,columns),SaveCopy,0,app.kept ? "In My plans" : "Save version",app.kept,NoIcon,!app.kept);
    tile(cell({r.x,y,r.w,40},1,columns),BlankPlan,0,"New plan",false,AddIcon);
    tile(cell({r.x,y,r.w,40},2,columns),BlankFlat,0,"New flat",false,AddIcon);
    y+=48;
    tile(cell({r.x,y,r.w,40},0,columns),ViewDrawings,0,"Drawings",false,FileIcon);
    tile(cell({r.x,y,r.w,40},1,columns),app.plan.spaces.count ? ExportFile : None,CoverImage,"Presentation");
    tile(cell({r.x,y,r.w,40},2,columns),ExportFile,app.model ? ModelImage : Picture,app.model ? "3D image" : "Plan image");
    y+=49;
    bool paged=designCount>pageSize;
    tile(paged ? cell({r.x,y,r.w,38},0,columns) : Rect{r.x,y,r.w,38},ExportFile,Editable,"Backup");
    if (!paged) return;
    tile(cell({r.x,y,r.w,38},1,columns),designPage ? VersionPage : None,designPage-1,"Previous");
    tile(cell({r.x,y,r.w,38},2,columns),(designPage+1)*pageSize<designCount ? VersionPage : None,designPage+1,"Next");
}

static void planList(Rect r) {
    fill(r,canvas);
    int count=(int)limit(designCount-designPage*pageSize,0,pageSize);
    if (!count) {
        icon(FileIcon,midX(r),midY(r)-33,pine,40);
        label(showingHistory ? "No earlier edits" : "No saved versions yet",midX(r),midY(r)+9,16,ink,true,.5);
        return;
    }
    double h=fmin(93,(r.h-8)/count);
    for (int i=0;i<count;++i) {
        const SavedDesign &file=designs[i];
        Rect row={r.x+10,r.y+5+i*h,r.w-20,h-4};
        fill(row,paper,4);
        const Plan &plan=file.plan;
        if (!plan.floors) {
            label("Cannot open file",row.x+12,midY(row),14,warning,true);
            continue;
        }
        double size=fmin(66,row.h-6),across=size<37 ? size : size*1.3;
        Rect picture={row.x+4,midY(row)-size*.5,across,size};
        if (size<37 || !drawDesignPicture(i,picture)) miniature(plan,picture);
        double x=row.x+across+11;
        double width=right(row)-x-94;
        char detail[120],area[30];
        number(area,sizeof(area),plan.plot.area*squareUnit(plan),3);
        if (flat(plan.plot)) snprintf(detail,sizeof(detail),"%s %s   /   %s",area,plan.metric ? "m²" : "ft²",plan.spaces.count ? "Flat" : "Empty flat");
        else if (plan.spaces.count) snprintf(detail,sizeof(detail),"%s %s   /   %d %s",area,
                                      plan.metric ? "m²" : "ft²",plan.floors,plan.floors==1 ? "floor" : "floors");
        else snprintf(detail,sizeof(detail),"%s %s   /   Empty plot",area,plan.metric ? "m²" : "ft²");
        bool date=h>=64;
        if (showingHistory && !date) snprintf(detail,sizeof(detail),"%s",file.date);
        label(showingHistory && h<=46 ? file.date : plan.name,x,midY(row)-(date ? 17 : h>46 ? 9 : 0),14,ink,true,0,width);
        if (h>46) label(detail,x,midY(row)+(date ? 1 : 10),12.5,muted,false,0,width);
        if (date) label(file.date,x,midY(row)+18,12,muted,false,0,width);
        target({row.x,row.y,row.w-86,row.h},SelectPlan,i);
        double sizeY=fmin(row.h-2,42);
        button({right(row)-84,midY(row)-sizeY*.5,80,sizeY},ComparePlan,i,NoIcon,"Compare",false,false,true);
    }
}

static void compareFiles(double width,double height) {
    const Plan &copy=designs[app.comparedPlan].plan;
    bool landscape=width>=height;
    int count=copy.floors>app.plan.floors ? copy.floors : app.plan.floors;
    double bar=landscape ? 52 : 102;
    bool pictured=app.comparisonFloor<0;
    Rect floors;
    fill({0,0,width,bar},graphite);
    commandButton({6,5,95,42},BrowsePlans,FileIcon,showingHistory ? "History" : showingExamples ? "Examples" : "Files");
    button({width-105,5,99,42},SelectPlan,app.comparedPlan,CheckIcon,showingHistory ? "Restore" : "Open",false,true);
    if (landscape) {
        fill({width*.5-140,4,280,44},paper,5);
        floors={width*.5-138,6,276,40};
    } else {
        label("Compare",width*.5-6,25,16,paper,true,.5,width-202);
        fill({0,52,width,50},paper);
        floors={10,56,width-20,42};
    }
    floorNavigation({floors.x,floors.y,floors.w-68,floors.h},CompareFloor,pictured ? 0 : app.comparisonFloor,count,!pictured);
    button({right(floors)-62,floors.y,62,floors.h},CompareFloor,pictured ? 0 : -1,NoIcon,"3D",pictured,false,true);
    double gap=7;
    Rect panel={gap,bar+gap,landscape ? (width-3*gap)*.5 : width-2*gap,
                landscape ? height-bar-2*gap-30 : (height-bar-3*gap-30)*.5};
    double scale=fmin((panel.w-90)/fmax(app.plan.plot.width,copy.plot.width),
                      (panel.h-136)/fmax(depth(app.plan.plot),depth(copy.plot)));
    for (int i=0;i<2;++i) {
        const Plan &plan=i ? copy : app.plan;
        fill(panel,paper,5);
        label(i ? showingExamples ? "Example" : "Copy" : "Current",panel.x+10,panel.y+15,12,pine,true);
        label(plan.name,panel.x+73,panel.y+15,14,ink,true,0,panel.w-84);
        char summary[112],area[32];
        number(area,sizeof(area),plan.plot.area*squareUnit(app.plan),3);
        snprintf(summary,sizeof(summary),"%s %s   /   %d %s   /   %d %s",area,areaUnit(),
                 plan.floors,plan.floors==1 ? "floor" : "floors",plan.spaces.count,plan.spaces.count==1 ? "space" : "spaces");
        label(summary,panel.x+10,panel.y+35,12.5,muted,false,0,panel.w-20);
        Rect frame={panel.x+4,panel.y+49,panel.w-8,panel.h-53};
        fill(frame,canvas,3);
        if (pictured) drawComparedHome(i,plan,frame);
        else if (app.comparisonFloor<plan.floors) {
            int targets=app.targetCount;
            drawComparisonFloor(plan,app.comparisonFloor,frame,scale);
            app.targetCount=targets;
        } else label("No floor at this level",midX(frame),midY(frame),14,muted,false,.5,frame.w-24);
        if (landscape) panel.x+=panel.w+gap;
        else panel.y+=panel.h+gap;
    }
    label(pictured ? "Open to edit the selected plan" : "Same scale   ·   Open to edit the selected plan",width*.5,height-17,12.5,muted,true,.5,width-18);
}

static void keypad(Rect r) {
    bool search=app.field==PlaceSearch,letters=search || app.field==Name || app.field==ProjectName;
    if (!search) {
        app.targetCount=0;
        fill(r,graphite,0,.54);
    }
    double height=fmin(r.h-8,search ? 250 : 347);
    double width=fmin(r.w,letters ? 568 : 440);
    Rect panel={midX(r)-width*.5,bottom(r)-height,width,height};
    fill(panel,paper,8);
    Rect inner=inset(panel,12);
    const char *names[]={"","Total land area","Land width","Land depth","Front setback","Back setback","Left setback","Right setback",
                         "Corner width","Corner depth","Room width","Room depth","Room name","Plan name","Your state or city","Room area","Ground cover","Floor area ratio","Height limit","Item width","Item depth",
                         "Opening width","Window height","Sill above floor"};
    double x=inner.x,y=inner.y,w=inner.w;
    const char *name=app.field>=SiteSetback ? siteFieldName(app.field) : names[app.field];
    if (flat(app.plan.plot)) {
        if (app.field==Area) name="Flat area";
        if (app.field==Width) name="Flat width";
        if (app.field==Depth) name="Flat depth";
    }
    if (app.insideSizes) {
        if (app.field==SpaceWidth) name="Inside width";
        if (app.field==SpaceDepth) name="Inside depth";
        if (app.field==Size) name="Inside area";
    }
    char problem[180];
    bool wrong=fieldProblem(problem,sizeof(problem));
    if (!search) {
        toolName(inner,wrong ? "" : name,true);
        fill({x,y+39,w,47},canvas,5);
        if (wrong) {
            label(problem,x,y+16,14,warning,true,0,w-48);
            border({x,y+39,w,47},warning,2.2,5);
        }
        label(app.input,x+12,y+62,20,app.replace ? muted : pine,true,0,w-70);
        y+=97;
    }
    bool measure=lengthField(app.field);
    if (measure) {
        double feet;
        if (!wrong && parseLength(app.input,design().metric,feet)) {
            char metric[32],imperial[32],both[72];
            shortDistance(metric,sizeof(metric),feet,true);
            shortDistance(imperial,sizeof(imperial),feet,false);
            snprintf(both,sizeof(both),"%s   /   %s",imperial,metric);
            label(both,x+w-45,inner.y+16,12,pine,true,1,w-163);
        }
        if (strspn(app.input,"0123456789. ")==strlen(app.input))
            label(lengthUnit(),x+w-11,inner.y+62,14,muted,true,1);
    } else if (!letters) {
        const char *suffix=app.field==Area || app.field==Size ? areaUnit() : app.field==StudyDay || app.field==PlotNumber ? "" :
                           app.field==SolarTime ? "HH:MM" : app.field==RatioLimit ? "" : app.field>=TrueNorth ? "°" : "%";
        label(suffix,x+w-11,inner.y+62,14,muted,true,1);
    }
    double h=(bottom(inner)-y+5)/5;
    const char *keynames[]={"QWERTYUIOP","ASDFGHJKL","ZXCVBNM","1234567890"};
    for (int row=0;row<4;++row) {
        int count=letters ? (int)strlen(keynames[row]) : measure ? 4 : 3;
        for (int col=0;col<count;++col) {
            if (measure && col==3) {
                const char *titles[]={"ft  ′","in  ″","m","mm"};
                int keys[]={'\'','"','m','M'};
                tile(cell({x,y+row*h,w,h-4},col,count,3),TouchKey,keys[row],titles[row],true);
                continue;
            }
            int code=letters ? keynames[row][col] : "123456789.0<"[3*row+col];
            if (app.field==SolarTime && code=='.') code=':';
            if (letters && code>='A' && !phone.upper) code+='a'-'A';
            char key[2]={(char)code,0};
            tile(cell({x,y+row*h,w,h-4},col,count,3),TouchKey,code,code=='<' ? "Erase" : key);
        }
    }
    Rect last={x,y+4*h,w,h-4};
    if (letters) {
        tile(cell(last,0,4),TouchKey,'^',"Shift",phone.upper);
        tile(cell(last,1,4),TouchKey,' ',"Space");
        tile(cell(last,2,4),TouchKey,'<',"Erase");
    } else tile(cell(last,0,2),TouchBack,0,"Cancel");
    tile(cell(last,letters ? 3 : 1,letters ? 4 : 2),TouchKey,'=',"Done",false,NoIcon,true);
}

static void walkTools(double width,double height) {
    const Plan &plan=walkPlan();
    WalkView &view=app.walk;
    Rect frame={0,49,width,height-49};
    app.view.canvas=frame;
    drawInteriorView(plan,frame);
    fill({0,0,width,49},graphite);
    int index=findSpace(plan,view.room);
    const char *title=!plan.spaces.count ? plan.name : index<0 ? "Outside" : spaceName(plan.spaces[index]);
    label(title,12,15,15,paper,true,0,width-205);
    const char *place=plan.spaces.count ? levelName(view.level) : plotPosition(plan.plot,view.position);
    char line[70];snprintf(line,sizeof(line),"%s  /  %s",place,plan.metric ? "1.73 m" : "5′8″");
    label(line,12,34,12,edge,false,0,width-205);
    if (plan.floors>1) {
        icon(ChevronIcon,width-211,24,paper,14);
        target({0,0,width-196,49},BrowseFloors,VisitFloor);
    }
    commandButton({width-193,3,61,43},WalkMap,PlotIcon,"Map",view.map);
    commandButton({width-130,3,53,43},WalkStart,FitIcon,nullptr);
    commandButton({width-75,5,68,39},ExitWalk,CloseIcon,"Exit",false,true);
    tile({9,58,99,41},WalkCamera,0,view.follow ? "Eyes" : "Person",view.follow,view.follow ? EyeIcon : CubeIcon);
    lightButton({9,104,99,41});
    tile({114,104,44,41},SaveView,0,nullptr,false,CameraIcon);
    if (index>=0 && !view.trip.climbing)
        tile({height<380 ? 113. : 9.,height<380 ? 58. : 150.,105,41},EditWalkRoom,0,"Edit room",false,PencilIcon);
    if (view.map) {
        double size=limit(width*.4,138,190);
        if (height<480) size=133;
        drawWalkMap(plan,{width-size-9,58,size,size+18});
    }
    Point center={78,height-85};
    phone.stick=center;
    circle(center.x,center.y,61,graphite,.6);
    ring(center.x,center.y,58,0xbdd2d5,1.3);
    for (int i=0;i<4;++i) {
        cairo_save(pen);cairo_translate(pen,center.x,center.y);cairo_rotate(pen,i*pi*.5);
        icon(ChevronIcon,0,45,paper,18);cairo_restore(pen);
    }
    circle(center.x+phone.across*39,center.y-phone.forward*39,22,phone.moving ? highlight : paper,.9);
    double x=width-10;
    for (int direction=-1;direction<=1;direction+=2) {
        if (view.level+direction<0 || view.level+direction>=plan.floors || connectingStair(plan,direction)<0) continue;
        x-=83;
        tile({x,height-63,80,48},TakeStairs,direction,direction>0 ? "Up" : "Down",false,StairIcon,true);
    }
    bool doorway=drawDoorAction({width-174,height-117,164,45});
    if (!doorway && !view.moved && !phone.moving && !phone.looking && (!view.follow || plan.spaces.count)) {
        Rect hint={width-163,height-106,153,30};
        fill(hint,graphite,4,.74);
        label("Drag here to look",midX(hint),midY(hint),13,paper,true,.5);
    }
    if (app.messageUntil>now()) drawMessage(app.message,{width*.5,124},width-18,app.error);
}

static void navigation(Rect row,Page page) {
    fill(row,paper);
    line(row.x,row.y,right(row),row.y,edge);
    bool trial=app.menu==HouseIdeas;
    const char *titles[]={"Land","Rules","Roads","Rooms","Ideas"};
    Icon icons[]={LandIcon,MarginIcon,RoadIcon,PlotIcon,HomeIcon};
    Page pages[]={LandPage,MarginsPage,StreetsPage,trial ? AddPage : RoomsPage,IdeasPage};
    if (flat(design().plot)) {
        for (int i=0;i<2;++i) {
            bool chosen=i==(page!=LandPage);
            Rect b=cell(row,i,2,0);
            Color c=chosen ? pine : muted;
            if (chosen) {
                fill({b.x,b.y+1,b.w,b.h-1},mint);
                fill({b.x+5,b.y,b.w-10,2},pine);
            }
            icon(i ? PlotIcon : LandIcon,midX(b),b.y+18,c,20);
            label(i ? "Rooms" : "Flat",midX(b),bottom(b)-15,12.5,c,true,.5,b.w-4);
            target(b,TouchPage,i ? RoomsPage : LandPage);
        }
        return;
    }
    for (int i=0;i<5;++i) {
        Page option=pages[i];
        bool chosen=page==option || (i==3 && (page==DetailPage || page==AddPage || page==ReadyPage || page==LayoutsPage || page==FloorsPage || page==MorePage || page==ChangePage || page==SplitPage));
        Rect b=cell(row,i,5,0);
        Color c=chosen ? pine : muted;
        if (chosen) {
            fill({b.x,b.y+1,b.w,b.h-1},mint);
            fill({b.x+5,b.y,b.w-10,2},pine);
        }
        icon(icons[i],midX(b),b.y+18,c,20);
        if (option==StreetsPage && firstShortSetback(design().plot)>=0) circle(midX(b)+14,b.y+12,4,warning);
        label(titles[i],midX(b),bottom(b)-15,12.5,c,true,.5,b.w-4);
        target(b,TouchPage,option);
    }
}

static void header(Rect top) {
    bool trial=app.menu==HouseIdeas;
    double end=right(top);
    fill(top,graphite);
    if (app.menu==BrowsePlans) {
        icon(FileIcon,top.x+24,24,highlight,22);
        label(showingHistory ? "History" : showingExamples ? "Examples" : "My plans",top.x+47,24,16,paper,true,0,top.w-245);
        button({end-191,4,99,41},BrowsePlans,!showingExamples,NoIcon,showingExamples ? "My plans" : "Examples",false,true);
        commandButton({end-86,4,80,41},TouchBack,CheckIcon,"Done",false,true);
        return;
    }
    if (trial) {
        commandButton({top.x+4,3,41,43},Cancel,CloseIcon,nullptr);
        if (app.ideaValid) commandButton({top.x+47,3,89,43},SaveCopy,SaveIcon,"Save");
        else label("Ideas",top.x+50,24,15,paper,true,0,top.w-247);
        commandButton({end-103,5,96,39},app.ideaValid ? UseHome : None,CheckIcon,"Use plan",false,app.ideaValid);
        end-=107;
    } else {
        bool kept=app.saved && app.kept;
        commandButton({top.x+4,4,86,41},SaveCopy,kept ? CheckIcon : SaveIcon,kept ? "Saved" : "Save",false,!kept);
        if (top.w>=432) label(app.plan.name,top.x+101,24,14,paper,true,0,top.w-349);
        commandButton({end-239,3,80,43},PlanDetails,FileIcon,"Details");
        commandButton({end-71,3,68,43},BrowsePlans,FileIcon,"Files");
        end-=72;
    }
    commandButton({end-86,3,42,43},canUndo() ? Undo : None,UndoIcon,nullptr);
    commandButton({end-43,3,42,43},canRedo() ? Redo : None,RedoIcon,nullptr);
}

static void viewStrip(Rect row, Page page) {
    fill(row,paper);line(row.x,bottom(row)-.5,right(row),bottom(row)-.5,edge);
    const Plan &plan=design();
    if (!plan.spaces.count) {
        char text[64],numberText[30];
        bool margins=page==MarginsPage;
        if (margins) {
            squareText(numberText,sizeof(numberText),buildableArea(plan.plot),plan.metric);
            snprintf(text,sizeof(text),"%s%s",estimatedSetbacks(plan.plot) ? "≈ " : "",numberText);
        } else {
            number(numberText,sizeof(numberText),plan.plot.area*squareUnit(plan),3);
            snprintf(text,sizeof(text),"%s %s",numberText,areaUnit());
        }
        bool summary=app.model && page==StreetsPage && hasSetbacks(plan.plot);
        label(text,row.x+10,midY(row)-(summary ? 8 : 0),15,ink,true,0,row.w-252);
        if (summary) {
            squareText(numberText,sizeof(numberText),buildableArea(plan.plot),plan.metric);
            snprintf(text,sizeof(text),"Inside %s%s",estimatedSetbacks(plan.plot) ? "≈ " : "",numberText);
            label(text,row.x+10,midY(row)+10,11.5,pine,true,0,row.w-252);
        }
        if (!flat(plan.plot)) tile({right(row)-82,row.y+3,76,38},EnterWalk,0,"Walk",false,EyeIcon,true);
        if (page==StreetsPage) {
            double x=right(row)-239;
            tile({x,row.y+3,52,38},TouchView,0,"Plan",!app.model);
            tile({x+56,row.y+3,48,38},TouchView,1,"3D",app.model);
            button({x+108,row.y+2,45,41},Fit,0,FitIcon,nullptr);
            return;
        }
        tile({right(row)-239,row.y+3,51,38},TouchView,1,"3D");
        button({right(row)-185,row.y+2,48,41},Measure,0,RulerIcon,nullptr);
        button({right(row)-133,row.y+2,47,41},Fit,0,FitIcon,nullptr);
        return;
    }
    double x=right(row)-202;
    char title[56];
    if (row.w<380) snprintf(title,sizeof(title),level()==roofFloor(plan) ? "Roof" : level() ? "%d" : "G",level());
    else snprintf(title,sizeof(title),"%s   /   %d",levelName(level(),plan),plan.floors);
    if (flat(plan.plot)) {
        squareText(title,sizeof(title),flatArea(plan),plan.metric);
        label(title,row.x+12,midY(row),15,ink,true,0,x-row.x-65);
    } else button({row.x+4,row.y+2,x-row.x-53,40},TouchPage,FloorsPage,FloorIcon,title,page==FloorsPage);
    button({x-45,row.y+2,40,40},Measure,0,RulerIcon,nullptr);
    tile({x,row.y+3,57,38},TouchView,0,"Plan",!app.model);
    tile({x+61,row.y+3,55,38},TouchView,1,"3D",app.model);
    bool street=app.model && app.modelView==StreetView;
    tile({x+120,row.y+3,75,38},EnterWalk,0,street ? "Walk in" : "Walk",false,street ? NoIcon : EyeIcon,true);
}

static bool shortPanel(Page page) {
    if (roofShown()) return false;
    if (page==RoomsPage) return true;
    int index=page==DetailPage ? findSpace(design(),selection()) : -1;
    return index>=0 && design().spaces[index].kind!=Stairs && !app.wall.first && !app.balconyRoom;
}

static void drawPhoneWorkspace(double width,double height) {
    app.floorActions=tools()==LayoutsPage;
    app.targetCount=0;
    app.touch=true;
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_ROUND);
    fill({0,0,width,height},canvas);
    if (app.menu==PlanDetails) {phone.canvas={};drawPlanDetails(width,height);return;}
    if (app.menu==ViewDrawings) {drawSheets(width,height);phone.canvas=app.view.canvas;return;}
    if (app.menu==ComparePlan) {phone.canvas={};compareFiles(width,height);return;}
    if (app.menu==BrowsePlaces) {
        phone.canvas={};
        placeMenu(width,height);
        if (app.field) keypad({0,0,width,height});
        return;
    }
    if (app.ruler.active) {
        drawRuler(width,height);
        phone.canvas=app.view.canvas;
        return;
    }
    if (app.walk.active) {walkTools(width,height);return;}
    if (app.room.id) {
        drawRoomEditor(width,height);
        if (app.field) keypad({0,0,width,height});
        phone.canvas=app.view.canvas;
        return;
    }
    Page page=tools();
    bool landscape=width>=615 && width>height;
    double side=landscape ? fmin(336,width*.43) : 0;
    double panelHeight=landscape ? height-55 : fmin(281,fmax(258,height*.333));
    if (!landscape && page!=LandPage) panelHeight=page==StreetsPage ? 284 : fmin(shortPanel(page) ? 218 : 255,panelHeight);
    double footer=page==FilesPage || page==ConfirmPage || page==InspectPage ? 0 : 55;
    Rect r={0,landscape ? 0 : height-panelHeight-footer,landscape ? side : width,landscape ? height-footer : panelHeight};
    phone.panel=r;
    Rect view={side,94,width-side,landscape ? height-94 : r.y-94};
    phone.canvas=app.view.canvas=view;
    if (page==FilesPage) planList(view);
    else if (app.menu==HouseIdeas && !app.ideaValid) {
        label("Too little room",midX(view),midY(view)-14,20,ink,true,.5);
        label("Try a different shape or fewer rooms.",midX(view),midY(view)+17,14,muted,false,.5,view.w-20);
    } else if (app.model) {
        drawModel(design(),level(),app.modelView);
        drawGrip();
        lightButton({view.x+8,view.y+7,91,41});
        if (exteriorView(app.modelView)) {
            bool street=app.modelView==StreetView;
            tile({right(view)-127,view.y+7,119,41},ShowStreet,0,street ? "Orbit view" : "Street view",false,street ? CubeIcon : RoadIcon);
        }
        if (page==StreetsPage || page==IdeasPage) {
            double w=exteriorView(app.modelView) ? fmin(119,view.w-238) : 119;
            double x=right(view)-(exteriorView(app.modelView) ? 133 : 8)-w;
            tile({x,view.y+7,w,41},ShowExterior,0,exteriorView(app.modelView) ? "Floor" : "Exterior",false,w<101 ? NoIcon : exteriorView(app.modelView) ? PlotIcon : HomeIcon);
        } else if (design().spaces.count) {
            bool outside=exteriorView(app.modelView);
            double w=outside ? fmin(119,view.w-238) : 119;
            tile({right(view)-(outside ? 133 : 8)-w,view.y+7,w,41},BrowseFloors,ChooseInterior,"Interiors",false,w>=101 ? SpacesIcon : NoIcon);
        }
    } else {
        drawPlan();
        if (page==InspectPage && app.concern>=0) markDoors(&app.review.concerns[app.concern]);
        if (app.anchored) {
            Point spot=screen(app.anchor);
            circle(spot.x,spot.y,15,pine);ring(spot.x,spot.y,15,paper,2);
            icon(AddIcon,spot.x,spot.y,paper,19);
        }
    }
    header({side,0,width-side,49});
    if (page==FilesPage) {
        fill({side,49,width-side,45},paper);
        tile({side+6,51,121,41},BrowsePlans,showingHistory ? 0 : 2,showingHistory ? "My plans" : "History",false,UndoIcon);
        tile({width-158,51,151,41},OpenPlan,0,"Import .house",false,FileIcon,true);
    } else if (page==ConfirmPage || page==InspectPage) {
        fill({side,49,width-side,45},paper);
        label(app.plan.name,side+14,71,15,ink,true,0,width-side-102);
        button({width-80,51,74,41},TouchBack,0,CloseIcon,"Back");
    } else viewStrip({side,49,width-side,45},page);
    fill(r,paper);
    Rect panel=inset(r,12);
    switch (page) {
        case LandPage:
            if (flat(design().plot)) flatTools(panel);
            else landTools(panel);
            break;
        case MarginsPage: marginTools(panel);break;
        case StreetsPage: drawSiteTools(panel,design());break;
        case IdeasPage: ideaTools(panel);break;
        case RoomsPage: roomsTools(panel);break;
        case ReadyPage:
            toolName(panel,flat(app.plan.plot) ? "Ready-made flats" : "Ready-made floors",true);
            readyFloors({panel.x,panel.y+42,panel.w,panel.h-42});
            break;
        case LayoutsPage: layoutTools(panel);break;
        case AddPage: case ChangePage: case SplitPage: roomChoices(panel,page);break;
        case DetailPage: roomTools(panel);break;
        case MorePage: moreTools(panel);break;
        case FloorsPage: floorsTools(panel);break;
        case DesignPage: modelTools(panel);break;
        case FilesPage: plansTools(panel);break;
        case InspectPage: inspectTools(panel);break;
        case ConfirmPage: confirmationTools(panel);break;
        default: break;
    }
    if (footer) navigation({r.x,bottom(r),r.w,footer},page);
    if (landscape) line(side-.5,0,side-.5,height,edge);
    else line(0,r.y,width,r.y,edge);
    if (app.field) keypad({0,0,width,height});
    drawRefusal();
    if (app.messageUntil>now()) drawMessage(app.message,{midX(view),view.y+26},view.w-14,app.error);
    else if (page==RoomsPage && !app.model && !app.field && !app.confirmation && app.drag==NoDrag && app.plan.spaces.count)
        drawConcernStatus({view.x+7,bottom(view)-50,view.w-14,44});
}

void drawTouch(double width,double height) {
    drawPhoneWorkspace(width,height);
    if (app.floorPicker) drawFloorPicker(width,height);
    retireTrace();
}

static void changePage(Page page) {
    bool trial=app.menu==HouseIdeas;
    phone.page=AutomaticPage;
    app.messageUntil=0;
    if (page==FloorsPage) {
        phone.firstFloor=level()/10*10;
        app.sitePanel=false;
        phone.page=FloorsPage;
        return;
    }
    if (page==ReadyPage || page==MorePage) {phone.page=page;return;}
    if (page==StreetsPage) {execute(EditRoads);return;}
    app.sitePanel=false;
    if (page==LayoutsPage) {
        app.selected=0;
        phone.page=page;
        return;
    }
    if (page==ChangePage || page==SplitPage) {
        app.replacing=app.dividing=false;
        execute(page==ChangePage ? ChangeKind : SplitRoom);
        phone.page=page;
        return;
    }
    if (app.model && page!=IdeasPage) execute(ShowPlan);
    if (page==AddPage) {
        if (trial) execute(AddSpace);
        else if (app.step!=Rooms) execute(SpacesTab);
        app.anchored=app.replacing=app.dividing=false;
        phone.page=page;
        return;
    }
    if (trial) {
        if (selection()) execute(CloseSelection);
        execute(EditTrialLand,page==LandPage || page==MarginsPage);
        if (page==LandPage) phone.page=LandPage;
        if (page==IdeasPage && app.model && !ideasInModel()) execute(ShowPlan);
    } else if (page==IdeasPage) execute(HouseIdeas);
    else if (page==LandPage) execute(PlotTab);
    else if (page==MarginsPage) execute(OpenSpaceTab);
    else if (page==RoomsPage) execute(SpacesTab);
}

static void editKey(int value) {
    if (!app.field) return;
    if (value=='=') {finishField();return;}
    if (value=='^') {phone.upper=!phone.upper;return;}
    if (value=='M' && lengthField(app.field)) {setInput("mm");return;}
    if (value=='<') {
        size_t count=app.replace ? 0 : strlen(app.input);
        if (count) {
            --count;
            while (count && (app.input[count]&0xc0)==0x80) --count;
        }
        app.input[count]=0;
        app.replace=false;
        return;
    }
    char text[2]={(char)value,0};
    setInput(text);
    phone.upper=false;
}

static void tap(Target control) {
    Action action=control.action;
    int value=control.value;
    if (action==None || action==DoorHandle || action==OpeningHandle) return;
    if (action==ItemHandle) {app.room.sizing=true;return;}
    if (action==TouchBack) {touchBack();return;}
    if (action==TouchKey) {editKey(value);return;}
    if (action==TouchPage) {changePage((Page)value);return;}
    if (action==TouchFloor) {phone.firstFloor+=value;return;}
    if (app.menu==PlanDetails || action==PlanDetails) {
        if (action!=Cancel && action!=PlanDetails && action!=DetailsTab && action!=DetailsFloor && action!=RoomPage && !app.floorPicker)
            phone.page=AutomaticPage;
        execute(action,value);
        return;
    }
    if (action==BrowsePlans) {
        if (app.menu==CheckPlan) execute(Cancel);
        phone.page=AutomaticPage;
        execute(BrowsePlans,value);
        return;
    }
    if (action==TouchView) {
        phone.page=AutomaticPage;
        if (value && !app.sitePanel && !design().spaces.count && app.menu!=HouseIdeas) {
            execute(EditRoads);
            if (hasSetbacks(app.plan.plot)) execute(SelectSiteTab,SetbacksTab);
        }
        if (!app.sitePanel && app.menu!=HouseIdeas && app.step!=Rooms) execute(SpacesTab);
        if (!value && app.model) execute(ShowPlan);
        if (value && !app.model) execute(ShowModel);
        else if (value && app.modelView!=FloorCutaway) execute(app.menu==HouseIdeas ? PreviewFloor : ChangeFloor,level());
        return;
    }
    if (action==ChooseTouchRoom) {
        bool trial=app.menu==HouseIdeas;
        Page page=tools();
        if (trial) execute(ChooseRoomType,value);
        else execute(app.anchored ? AddHere : QuickAdd,value);
        if (app.messageUntil && app.error) return;
        phone.page=AutomaticPage;
        if (page==AddPage && !trial && app.lastAdded) execute(PickSpace,app.lastAdded);
        return;
    }
    if (action==EditField) phone.upper=true;
    if (phone.page==MorePage && action!=SizeBasis) phone.page=AutomaticPage;
    if (action==EnterWalk) {
        if (!app.walk.active) phone.looking=phone.moving=false;
        execute(action,value);
        return;
    }
    if (action==PreviewFloor || action==ChangeFloor || action==NewFloor || action==CopyFloor || action==RoofTerrace || action==SetFloorCount ||
        action==UseHome || action==Cancel || action==SelectPlan || action==BlankPlan || action==BlankFlat || action==StartHome ||
        action==SelectBoundary || action==SelectStairs || action==HouseIdeas || action==CheckPlan || action==ApplyRepair) phone.page=AutomaticPage;
    execute(action,value);
}

bool touchBack() {
    app.dirty=true;
    if (app.ruler.active) {execute(CloseMeasure);return true;}
    if (app.floorPicker) {execute(CloseFloors);return true;}
    if (app.field) {app.field=NoField;return true;}
    if (app.balconyRoom) {app.balconyRoom=0;return true;}
    if (app.northOpen) {app.northOpen=false;return true;}
    if (app.walk.active) {execute(ExitWalk);return true;}
    if (app.room.id) {execute(Cancel);return true;}
    if (app.menu==ComparePlan) {execute(BrowsePlans);return true;}
    if (app.confirmation) {app.confirmation=None;return true;}
    if (app.menu==BrowsePlans || app.menu==BrowsePlaces || app.menu==CheckPlan || app.menu==PlanDetails || app.menu==ViewDrawings) {execute(Cancel);return true;}
    if (app.sitePanel) {execute(EditRoads);return true;}
    if (phone.page!=AutomaticPage) {
        Page page=phone.page;
        phone.page=AutomaticPage;
        if (page==LandPage && app.menu==HouseIdeas) execute(EditTrialLand,0);
        if (page==ChangePage || page==SplitPage || page==AddPage) {
            app.replacing=app.dividing=app.addingRoom=app.anchored=false;
        }
        return true;
    }
    if (app.model) {execute(ShowPlan);return true;}
    if (app.anchored || app.addingRoom) {app.addingRoom=app.anchored=false;return true;}
    if (selection()) {execute(CloseSelection);return true;}
    if (app.menu==HouseIdeas) {
        if (app.trialLand) execute(EditTrialLand,0);
        else execute(Cancel);
        return true;
    }
    if (app.step!=Land) {execute(PlotTab);return true;}
    return false;
}

static void joystick(Point p) {
    double dx=p.x-phone.stick.x,dy=p.y-phone.stick.y;
    double length=hypot(dx,dy);
    double divisor=fmax(39,length);
    phone.across=length>=6 ? dx/divisor : 0;
    phone.forward=length>=6 ? -dy/divisor : 0;
    app.dirty=true;
}

void touchStart(Point p) {
    app.dirty=true;
    app.mouse=phone.press=p;
    phone.pointer=true;
    phone.pressed=now();
    app.grip={};
    phone.control=hit(p);
    phone.drag=false;
    if (app.walk.active && !phone.control.action) {
        if (hypot(p.x-phone.stick.x,p.y-phone.stick.y)<72) {
            phone.moving=true;joystick(p);app.walk.approaching=false;
        } else pressWalk(p);
    }
}

static bool onUnselectedPlan(Point p) {
    bool trial=app.menu==HouseIdeas;
    if (app.model || app.sitePanel || app.room.id || app.ruler.active || app.placing!=kindCount || roofShown() ||
        (app.menu && !trial) || (trial ? !app.ideaValid || app.trialLand : app.step!=Rooms)) return false;
    int index=findSpace(design(),selection());
    return index<0 || !contains(inset(screenRect(design().spaces[index].bounds),-18),p);
}

void touchMove(Point p) {
    if (!phone.pointer) return;
    if (app.walk.active) {
        if (phone.moving) joystick(p);
        else if (app.walk.turning) lookAround(p);
        return;
    }
    if (!phone.drag && hypot(p.x-phone.press.x,p.y-phone.press.y)<6) return;
    if (app.menu==BrowsePlaces) {
        phone.drag=true;
        app.placeTop-=(p.y-app.mouse.y)/46;
        app.mouse=p;
        app.dirty=true;
        return;
    }
    if (app.field || app.confirmation || app.menu==BrowsePlans) return;
    if (phone.control.action==KeepRoom) phone.control={};
    Action selected=phone.control.action;
    if (selected!=None && selected!=NorthDial && selected!=SelectEdge && selected!=SelectBoundary && selected!=DoorHandle &&
        !(selected==EditField && phone.control.value==BendOffset) &&
        selected!=ItemHandle && selected!=OpeningHandle && selected!=PickWindow && selected!=PickEntrance) return;
    if (!contains(phone.canvas,phone.press)) return;
    if (!phone.drag) {
        phone.drag=true;
        if (selected==None && onUnselectedPlan(phone.press)) startPan(phone.press);
        else press(phone.press,1);
    }
    if (app.drag!=NoDrag) move(p);
}

void touchEnd(Point p) {
    if (!phone.pointer) return;
    phone.pointer=false;
    app.dirty=true;
    if (phone.moving) {
        phone.moving=phone.looking=false;phone.across=phone.forward=0;
    } else if (app.walk.active) {
        if (phone.control.action && contains(phone.control.r,p)) tap(phone.control);
        else releaseWalk(p);
    } else if (phone.drag) {
        if (app.menu!=BrowsePlaces) release(p);
        if (!app.ruler.active && selection()) phone.page=AutomaticPage;
    } else if (phone.control.action) {
        if (phone.control.action==NorthDial) {press(phone.press,1);release(p);}
        else if (contains(inset(phone.control.r,-3),p)) tap(phone.control);
    } else if (!app.field && !app.confirmation && app.menu!=BrowsePlans && contains(phone.canvas,phone.press)) {
        if (!app.ruler.active && phone.page!=AutomaticPage) phone.page=AutomaticPage;
        press(phone.press,1);
        release(phone.press);
        if (!app.ruler.active && app.activeEdge && app.step==Rooms && !app.menu) changePage(MarginsPage);
    }
    phone.drag=false;
    app.grip={};
    app.mouse={-100,-100};
    app.hoverSince=0;
}

void cancelTouch() {
    if (app.drag==MoveDoor || app.drag==MoveOpening || app.drag==PullWall) cancelEdit();
    if (app.drag==MoveFurniture) releaseFurniture(true);
    if (app.drag!=NoDrag) {
        if (app.drag==Move || app.drag==MoveRoofItem || app.drag==Resize || app.drag==PlotWidth || app.drag==PlotDepth ||
            app.drag==ChangeNotch || app.drag==SetGap) {
            if (app.menu==HouseIdeas) proposedHome=app.before;
            else app.plan=app.before;
        }
        app.drag=NoDrag;
        app.dropTarget=0;
        app.blocked=app.anchored=false;
    }
    app.grip={};
    phone.pointer=phone.drag=phone.moving=phone.looking=false;
    phone.forward=phone.across=0;
    app.walk.turning=app.walk.approaching=false;
    app.walk.held=0;
    app.mouse={-100,-100};app.dirty=true;
}

void touchPinch(Point p,double scale,Point movement) {
    if (app.walk.active || (app.room.inside && !app.ruler.active)) {
        zoomAt(p,scale);
        return;
    }
    if (app.field || app.confirmation || app.menu==BrowsePlans || !contains(phone.canvas,p)) return;
    zoomAt(p,scale);
    Point &pan=app.menu==ViewDrawings ? app.sheets.offset : app.ruler.active ? app.ruler.offset : app.model ? app.modelOffset : app.menu==HouseIdeas ? app.ideaOffset : app.offset;
    pan.x+=movement.x;pan.y+=movement.y;
    app.dirty=true;
}

void touchSecondFinger(Point p,bool down) {
    if (!down) {phone.looking=false;return;}
    if (!phone.moving) return;
    if (phone.looking) {
        app.walk.yaw+=(p.x-phone.look.x)*.009;
        if (app.walk.follow) app.walk.tilt=limit(app.walk.tilt+(p.y-phone.look.y)*.007,.28,1.35);
        else app.walk.pitch=limit(app.walk.pitch-(p.y-phone.look.y)*.007,-1.18,1.12);
        app.walk.approaching=false;
        app.walk.moved=true;app.dirty=true;
    }
    phone.look=p;phone.looking=true;
}

static bool holdWall() {
    if (!phone.pointer || phone.drag || app.grip.room || !app.model || phone.control.action) return false;
    if (now()-phone.pressed<230) return true;
    if (findGrip(phone.press,app.grip)) {
        app.sound=PlaceSound;
        app.dirty=true;
    }
    return false;
}

bool advanceTouch(double seconds) {
    if (holdWall()) return true;
    return app.walk.active && advanceWalk(seconds,phone.forward,phone.across,0);
}
