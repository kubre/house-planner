#include "model.h"

static constexpr Color slate=0x596865;
static constexpr Color frame=0x33484a;
static constexpr Color wood=0xb27a51;

static constexpr double recess=.06;
static constexpr double sillDepth=.58;

static double facadeScale(double clearance) {
    return clearance<sillDepth ? (fmax(0,clearance)+recess)/(sillDepth+recess) : 1;
}

static auto facadeBlocks(double clearance) {
    double factor=facadeScale(clearance);
    return [factor](double x,double y,double z,double w,double d,double h,Color color,double radius=0.) {
        if (factor<1 && y<0) {
            double back=y+d;
            y=recess+(y-recess)*factor;
            d=(back<recess ? recess+(back-recess)*factor : back)-y;
        }
        block(x,y,z,w,d,h,color,radius);
    };
}

static void porchLamp(double x,double z,bool primary,double clearance) {
    auto trim=facadeBlocks(clearance);
    if (primary) entranceLight(x,-fmin(.62,clearance),z+.51);
    trim(x-.13,-.245,z,.26,.26,1.02,frame,.018);
    surfaceFinish(LightSurface);
    trim(x-.102,-.268,z+.16,.204,.12,.7,0xffe7bf,.035);
    surfaceFinish(PlainSurface);
    for (int i=0;i<2;++i) trim(x-.147,-.289,z+i*.88,.294,.25,.14,frame);
}

void entranceLeaf(double x,double width,double height,EntranceStyle style,bool inside,bool clear,double clearance) {
    auto trim=facadeBlocks(clearance);
    double top=fmin(7.35,height);
    double face=inside ? .127 : -.26;
    auto panel=[&](double at,double z,double span,double h,double raised,double thickness,Color color) {
        if (z>=top) return;
        trim(x+at,inside ? face+raised-thickness : face-raised,z,span,thickness,fmin(top-z,h),color);
    };
    if (style==TimberEntrance) {
        surfaceFinish(TimberSurface);
        panel(0,0,width,top,0,.122,wood);
        surfaceFinish(PlainSurface);
        for (int i=1;i<9;++i) panel(0,i*.815,width,.027,.009,.018,0x825538);
    } else if (style==PaintedEntrance) {
        panel(0,0,width,top,0,.122,0x395353);
        for (int i=0;i<2;++i) {
            double z=i ? 3.77 : .59;
            panel(.4,z,width-.8,i ? 3.21 : 2.73,.045,.05,0x52736f);
            panel(.48,z+.08,width-.96,i ? 3.05 : 2.57,.07,.05,0x395353);
        }
    } else {
        for (int i=0;i<2;++i) panel(i ? width-.4 : 0,0,.4,top,0,.122,0x395353);
        double base=0;
        for (int i=0;i<3;++i) {
            double z=.747+i*2.13;
            panel(.4,base,width-.8,z-base,0,.122,0x395353);
            panel(.34,z-.057,width-.68,.057,.021,.042,0x203c3d);
            panel(.34,z+1.876,width-.68,.057,.021,.042,0x203c3d);
            for (int j=0;j<2;++j) panel(j ? width-.4 : .34,z,.06,1.876,.021,.042,0x203c3d);
            if (!clear) {
                surfaceFinish(inside ? GlassSurface : WindowSurface);
                panel(.4,z,width-.8,1.876,-.04,.025,0xaed0d7);
                surfaceFinish(PlainSurface);
            }
            base=z+1.876;
        }
        panel(.4,base,width-.8,top-base,0,.122,0x395353);
    }
    if (top<=2.7) return;
    double handle=width-(style==TimberEntrance ? .35 : .23);
    surfaceFinish(SteelSurface);
    if (inside) {
        panel(handle-.086,2.77,.172,.73,.096,.056,0xb19a70);
        panel(handle-.043,3.137,.086,.086,.2,.12,0xd9bc85);
        panel(handle-.49,3.135,.55,.09,.26,.086,0xf0d09a);
        panel(handle-.036,2.89,.072,.109,.12,.04,0x443b32);
        for (int i=0;i<3;++i) panel(.023,.71+i*2.83,.056,.28,.062,.08,0xc59254);
    } else {
        for (int i=0;i<2;++i) panel(handle,2.94+i*1.58,.089,.076,.186,.192,0x916d45);
        panel(handle-.018,2.83,.125,1.87,.242,.113,0xe6d6b2);
    }
    surfaceFinish(PlainSurface);
}

static void entranceTrim(double x,double width,Span span,double clearance) {
    auto trim=facadeBlocks(clearance);
    trim(x-.13,-.23,.04,.13,.26,7.58,frame);
    trim(x+width,-.23,.04,.13,.26,7.58,frame);
    trim(x,-.23,7.35,width,.26,.27,frame);
    double a=fmax(span.start,x-.32),b=fmin(span.end,x+width+.32);
    trim(a,-sillDepth,.015,b-a,sillDepth+.02,.11,0xd6cfbd);
    if (clearance>sillDepth) {
        a=fmax(span.start,x-.48);
        b=fmin(span.end,x+width+.48);
        double shade=fmin(1.33,clearance);
        block(a,-shade,mm(2400),b-a,shade+.04,.18,slate);
    }
}

static void glazing(const WindowOpening &window,bool open,double clearance) {
    auto trim=facadeBlocks(clearance);
    double x=window.start,width=window.width,sill=window.sill,height=window.head-sill;
    double top=sill+height;
    if (!open) {
        trim(x-.142,-.194,sill-.123,width+.284,.23,height+.25,0x283438);
        trim(x-.084,-.244,sill-.065,width+.168,.056,height+.135,frame);
    }
    int count=window.panes;
    double pane=width/count;
    for (int i=0;!open && i<count;++i) {
        double a=x+pane*i+.043,w=pane-.086;
        bool covered=window.cover==RollerShade || window.frosted;
        surfaceFinish(covered ? FrostedSurface : WindowSurface);
        trim(a,-.251,sill,w,.035,height,covered ? 0xd0d8d4 : 0x40555c);
        surfaceFinish(PlainSurface);
        trim(a-.043,-.304,sill,.045,.067,height,0x435151);
        trim(a+w,-.304,sill,.043,.067,height,0x293737);
        trim(a,-.282,sill,w,.041,.033,0x94a29c);
        if (!covered && window.cover==Drapes) {
            double band=fmin(.54,w*.2);
            surfaceFinish(FabricSurface);
            if (!i) trim(a,-.266,sill,band,.02,height,0xcac9be);
            if (i==count-1) trim(a+w-band,-.266,sill,band,.02,height,0xcac9be);
        }
        surfaceFinish(PlainSurface);
        if (!covered && window.cover==SlattedBlind) {
            for (double z=sill+.1;z<top;z+=.18) trim(a,-.265,z,w,.04,.057,0xaf9979);
        }
    }
    if (!open && height>3.4) {
        trim(x,-.313,top-1.31,width,.077,.087,frame);
        trim(x,-.318,top-1.232,width,.023,.016,0x879190);
    }
    trim(x-.23,-.37,sill-.17,width+.46,.4,.15,0xc3bfae);
    if (sill<=5 && clearance>sillDepth) {
        double shade=fmin(.8,clearance);
        block(x-.4,.01-shade,top+.16,width+.8,shade+.03,.22,slate);
        block(x-.36,-shade,top+.13,width+.72,shade,.066,wood);
    }
}

void exteriorOpeningTrim(const RoomWall &wall,double clearance) {
    if (wall.window.width) glazing(wall.window,true,clearance);
    for (int i=0;i<wall.doors.count;++i) {
        const DoorSpan &door=wall.doors[i];
        for (int j=0;j<wall.exposed.count;++j) {
            Span span=wall.exposed[j];
            if (door.start<span.start-epsilon || door.end>span.end+epsilon) continue;
            entranceTrim(door.start,door.end-door.start,span,clearance);
            break;
        }
    }
}

static void flowerBox(double x, double width, double z) {
    block(x,-.89,z,width,.86,.62,0xcfc7b4);
    block(x-.035,-.929,z+.52,width+.07,.929,.115,0xe5dfd0,.027);
    block(x+.05,-.85,z+.61,width-.1,.76,.04,0x463e33);
    block(x+.05,-.84,z+.61,width-.1,.74,.07,0x73583c);
    plantingBed(x+.05,-.84,z+.68,width-.1,.74,true);
}

static void outsideWall(Kind kind,Span span,const RoomWall &wall,bool roof,bool front,Appearance style,double entry,bool open,EntranceStyle finish,double clearance) {
    double start=span.start,end=span.end;
    auto trim=facadeBlocks(clearance);
    Color plaster=wallColors[style.finish];
    double length=end-start;
    if (length<.12) return;
    if (deck(kind)) {
        block(start,0,0,length,.36,.51,plaster);
        block(start,0,.51,length,.38,.07,slate);
        int n=(int)limit(ceil(length/.42),1,170);
        for (int i=0;i<=n;++i) {
            double size=i%8 && i<n ? .045 : .103;
            double x=limit(start+i*length/n-size*.5,start,end-size);
            block(x,.17-size*.5,.58,size,size,2.85,frame);
        }
        block(start,.1,.69,length,.14,.07,frame);
        block(start,.1,3.27,length,.14,.12,frame);
        block(start,.04,3.39,length,.26,.12,wood,.045);
        return;
    }
    const WindowOpening &window=wall.window;
    bool stone=front && (style.cladding==FiredBrick || style.cladding==LimestoneCladding);
    bool timber=front && style.cladding==WoodCladding && window.width>3 && window.sill<=5;
    auto outsidePanel=[&](double a,double b,double z,double h) {
        if (!stone && !open) return;
        bool brick=style.cladding==FiredBrick;
        if (stone) surfaceFinish(brick ? BrickSurface : AshlarSurface);
        trim(a,-.069,z,b-a,.088,h,stone ? (brick ? 0xbc7256 : 0xc5b9a6) : plaster);
        surfaceFinish(PlainSurface);
    };
    double last=start;
    for (int i=0;i<=wall.doors.count;++i) {
        bool door=open && i<wall.doors.count;
        double stop=door ? wall.doors[i].start : end;
        if (door && wall.doors[i].end<=start) continue;
        stop=fmin(stop,end);
        trim(last,-.075,0,stop-last,.12,.36,slate);
        if (open && window.width && window.start>=last && window.start+window.width<=stop) {
            outsidePanel(last,window.start,.36,9.07);
            outsidePanel(window.start,window.start+window.width,.36,window.sill-.36);
            outsidePanel(window.start,window.start+window.width,window.head,9.43-window.head);
            outsidePanel(window.start+window.width,stop,.36,9.07);
        } else outsidePanel(last,stop,.36,9.07);
        if (stop>=end) break;
        last=wall.doors[i].end;
        outsidePanel(stop,last,7.41,2.02);
    }
    trim(start,-.21,9.43,length,.27,.15,0x847665);
    trim(start,-.28,9.58,length,.36,.42,plaster);
    if (roof) {
        trim(start,-.15,10,length,.46,.79,plaster);
        trim(start,-.22,10.78,length,.59,.115,roofColor(style));
    }
    for (int i=0;i<wall.doors.count;++i) {
        DoorSpan door=wall.doors[i];
        if (door.start<start-epsilon || door.end>end+epsilon) continue;
        bool primary=fabs(entry-(door.start+door.end)*.5)<epsilon;
        entranceTrim(door.start,door.end-door.start,span,clearance);
        if (!open) entranceLeaf(door.start,door.end-door.start,7.35,primary ? finish : TimberEntrance,false,false,clearance);
        double lamp=door.end+.65;
        if (lamp>end-.19) lamp=door.start-.65;
        if (lamp>start+.19 && lamp<end-.19 && (!wall.window.width || lamp<wall.window.start-.47 ||
            lamp>wall.window.start+wall.window.width+.47)) porchLamp(lamp,5.7,primary,clearance);
    }
    if (!window.width || window.start<start || window.start+window.width>end) return;
    double x=window.start,width=window.width,sill=window.sill;
    bool small=sill>5;
    if (timber) {
        surfaceFinish(TimberSurface);
        if (open) {
            trim(x-.39,-.082,.36,width+.78,.12,sill-.36,wood);
            trim(x-.39,-.082,window.head,width+.78,.12,9.44-window.head,wood);
            trim(x-.39,-.082,sill,.39,.12,window.head-sill,wood);
            trim(x+width,-.082,sill,.39,.12,window.head-sill,wood);
        } else trim(x-.39,-.082,.36,width+.78,.12,9.08,wood);
        surfaceFinish(PlainSurface);
        int count=(int)limit(ceil(width/.42),4,24);
        for (int i=1;i<count;++i) {
            double a=x-.39+i*(width+.78)/count;
            trim(a,-.105,.36,.035,.03,open ? sill-.36 : 9.07,0x936343);
            if (open) trim(a,-.105,window.head,.035,.03,9.43-window.head,0x936343);
        }
    }
    glazing(window,open,clearance);
    if (!small && front && sill>=2 && width>3 && clearance>=1.2) flowerBox(x+.05,width-.1,sill-1.12);
}

static void supports(const Plan &plan, const Space &room) {
    Rect r=room.bounds;
    Color plaster=wallColors[plan.appearance.finish];
    for (int i=0;i<4;++i) {
        double x=i&1 ? r.w-.39 : .39,y=i&2 ? r.h-.39 : .39;
        Point p={r.x+x,r.y+y};
        bool clear=true;
        for (int j=0;j<plan.spaces.count && clear;++j) {
            const Space &other=plan.spaces[j];
            if (other.floor==room.floor-1 && contains(other.bounds,p)) {
                if (other.kind==Parking) clear=!contains(inset(other.bounds,.55),p);
                else clear=other.kind==Garden || deck(other.kind) || (other.wallFree && other.kind!=Stairs);
            } else if (other.floor==room.floor && other.id<room.id && contains(inset(other.bounds,-.65),p))
                clear=false;
        }
        if (!clear) continue;
        block(x-.27,y-.27,-storeyHeight,.54,.54,storeyHeight,plaster);
        block(x-.3,y-.3,-storeyHeight,.6,.6,.74,slate);
    }
}

static void outsideEdges(const Plan &plan,const Space &room,Rect limits,double z,int highest,const Opening *entry,bool open=false) {
    Rect r=room.bounds;
    RoomWall walls[4];
    roomWalls(plan,room,entry,walls,false);
    for (int side=0;side<4;++side) {
        modelOrigin(r,side,z);
        const RoomWall &wall=walls[side];
        double clearance=wallClearance(r,limits,side);
        openingPlanes(room,side,wall,entry,10,true,recess-(.26+recess)*facadeScale(clearance));
        if (wall.adjoining && (guarded(room) || (room.floor==highest && plan.appearance.roof==FlatRoof))) {
            double length=side%2 ? r.h : r.w;
            double base=guarded(room) ? 0 : 10;
            double height=guarded(room) ? 3.4 : .79;
            block(0,0,base,length,.31,height,wallColors[plan.appearance.finish]);
            block(0,0,base+height,length,.37,.115,roofColor(plan.appearance));
        }
        for (int i=0;i<wall.exposed.count;++i) {
            Span span=wall.exposed[i];
            outsideWall(room.wallFree ? Terrace : room.kind,span,wall,room.floor==highest && plan.appearance.roof==FlatRoof,
                        side==plan.plot.mainRoad || plan.plot.sides[side]==Road,plan.appearance,
                        entry && side==entry->side ? localPoint(r,entry->center,side).x : -1,open,plan.entrance.style,clearance);
        }
    }
}

void terraceRail(const Plan &plan,const Space &room,double height) {
    outsideEdges(plan,room,room.bounds,height,room.floor,nullptr);
}

void exteriorRoom(const Plan &plan,const Space &room,int highest,const Opening *entry,bool open) {
    Rect r=room.bounds;
    Color plaster=wallColors[plan.appearance.finish];
    double z=storeyHeight*room.floor+.2;
    modelOrigin(r,0,z);
    if (room.floor) supports(plan,room);
    Rect limits=projectionBounds(plan.plot,r,1.33);
    if (!guarded(room)) {
        Color wall=room.kind==Stairs || room.kind==Passage ? slate : plaster;
        if (!open) {
            surfaceFinish(PlasterSurface);
            auto insetAt=[&](int side) {
                return wallClearance(r,limits,side)<sillDepth && !adjoiningWall(plan.plot,room,side) ? recess : 0.;
            };
            double x=insetAt(LeftSide),y=insetAt(BackSide);
            block(x,y,-.2,r.w-x-insetAt(RightSide),r.h-y-insetAt(FrontSide),10.2,wall);
            surfaceFinish(PlainSurface);
        }
        Rect slab=projectionBounds(plan.plot,r,.08);
        block(slab.x-r.x,slab.y-r.y,9.58,slab.w,slab.h,.42,0xe7e3d6);
        const Appearance &style=plan.appearance;
        if (style.roof==FlatRoof && room.floor==highest && style.cover!=MatchingRoof) {
            Color roof=roofColor(style);
            surfaceFinish(StoneSurface);
            block(0,0,10,r.w,r.h,.022,roof);
            surfaceFinish(PlainSurface);
        }
    }
    outsideEdges(plan,room,limits,z,highest,entry,open);
}
