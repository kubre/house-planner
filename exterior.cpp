#include "model.h"

static constexpr Color slate=0x596865;
static constexpr Color frame=0x33484a;
static constexpr Color wood=0xb27a51;

static void porchLamp(double x,double z,bool primary) {
    if (primary) entranceLight(x,-.62,z+.51);
    block(x-.13,-.245,z,.26,.26,1.02,frame,.018);
    surfaceFinish(LightSurface);
    block(x-.102,-.268,z+.16,.204,.12,.7,0xffe7bf,.035);
    surfaceFinish(PlainSurface);
    for (int i=0;i<2;++i) block(x-.147,-.289,z+i*.88,.294,.25,.14,frame);
}

static void frontDoor(double x,double width,bool open,EntranceStyle style) {
    if (open) {
        block(x-.13,-.23,.04,.13,.26,7.58,frame);
        block(x+width,-.23,.04,.13,.26,7.58,frame);
        block(x,-.23,7.41,width,.26,.21,frame);
    } else {
        block(x-.13,-.23,.04,width+.26,.26,7.58,frame);
        if (style==TimberEntrance) {
            surfaceFinish(TimberSurface);
            block(x,-.26,.12,width,.1,7.29,wood);
            surfaceFinish(PlainSurface);
            for (int i=1;i<9;++i) block(x,-.275,i*.795,width,.04,.035,0x8b5f44);
        } else {
            block(x,-.26,.12,width,.1,7.29,0x395353);
            if (style==GlazedEntrance) {
                for (int i=0;i<3;++i) {
                    double z=.69+i*2.13;
                    block(x+.34,-.281,z,width-.68,.035,1.99,0x203c3d);
                    surfaceFinish(FrostedSurface);
                    block(x+.398,-.295,z+.057,width-.796,.027,1.876,0xb5cdd0);
                    surfaceFinish(PlainSurface);
                }
            } else {
                for (int i=0;i<2;++i) {
                    double z=i ? 3.77 : .59;
                    block(x+.4,-.305,z,width-.8,.05,i ? 3.21 : 2.73,0x52736f);
                    block(x+.48,-.33,z+.08,width-.96,.05,i ? 3.05 : 2.57,0x395353);
                }
            }
        }
        double handle=x+width-(style==TimberEntrance ? .35 : .21);
        for (int i=0;i<2;++i) block(handle,-.446,2.94+i*1.58,.089,.192,.076,0x916d45);
        block(handle-.018,-.502,2.83,.125,.113,1.87,0xe6d6b2,.027);
    }
    block(x-.32,-.58,.015,width+.64,.6,.11,0xd6cfbd);
    block(x-.48,-1.33,7.72,width+.96,1.37,.18,slate);
}

static void glazing(const WindowOpening &window,bool shade,bool open) {
    double x=window.start,width=window.width,sill=window.sill,height=window.head-sill;
    double top=sill+height;
    if (!open) {
        block(x-.142,-.194,sill-.123,width+.284,.23,height+.25,0x283438);
        block(x-.084,-.244,sill-.065,width+.168,.056,height+.135,frame);
    }
    int count=window.panes;
    double pane=width/count;
    for (int i=0;!open && i<count;++i) {
        double a=x+pane*i+.043,w=pane-.086;
        bool covered=window.cover==RollerShade || window.frosted;
        surfaceFinish(covered ? FrostedSurface : WindowSurface);
        block(a,-.251,sill,w,.035,height,covered ? 0xd0d8d4 : 0x40555c);
        surfaceFinish(PlainSurface);
        block(a-.043,-.304,sill,.045,.067,height,0x435151);
        block(a+w,-.304,sill,.043,.067,height,0x293737);
        block(a,-.282,sill,w,.041,.033,0x94a29c);
        if (!covered && window.cover==Drapes) {
            double band=fmin(.54,w*.2);
            surfaceFinish(FabricSurface);
            if (!i) block(a,-.266,sill,band,.02,height,0xcac9be);
            if (i==count-1) block(a+w-band,-.266,sill,band,.02,height,0xcac9be);
        }
        surfaceFinish(PlainSurface);
        if (!covered && window.cover==SlattedBlind) {
            for (double z=sill+.1;z<top;z+=.18) block(a,-.265,z,w,.04,.057,0xaf9979);
        }
    }
    if (!open && height>3.4) {
        block(x,-.313,top-1.31,width,.077,.087,frame);
        block(x,-.318,top-1.232,width,.023,.016,0x879190);
    }
    block(x-.23,-.37,sill-.17,width+.46,.4,.15,0xc3bfae);
    if (shade) {
        block(x-.4,-.79,top+.16,width+.8,.83,.22,slate);
        block(x-.36,-.8,top+.13,width+.72,.8,.066,wood);
    }
}

static void flowerBox(double x, double width, double z) {
    block(x,-.89,z,width,.86,.62,0xcfc7b4);
    block(x+.05,-.84,z+.61,width-.1,.74,.07,0x73583c);
    int count=(int)limit(ceil(width/.58),2,17);
    for (int i=0;i<count;++i) {
        double h=.81+.16*sin(i*2.4);
        ellipsoid(x+(i+.5)*width/count,-.52,z+h,.45,.39,h-.34,
                  i%3==0 ? 0x527953 : i%3==1 ? 0x759754 : 0x9aae63,7);
    }
}

static void outsideWall(Kind kind,double start,double end,const RoomWall &wall,bool roof,bool front,Appearance style,double entry,bool open,EntranceStyle finish) {
    Color plaster=wallColors[style.finish];
    double length=end-start;
    if (length<.12) return;
    if (deck(kind)) {
        block(start,0,0,length,.36,.51,plaster);
        block(start,-.02,.51,length,.4,.07,slate);
        int n=(int)limit(ceil(length/.42),1,170);
        for (int i=0;i<=n;++i) {
            double size=i%8 && i<n ? .045 : .103;
            block(start+i*length/n-size*.5,.17-size*.5,.58,size,size,2.85,frame);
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
        block(a,-.069,z,b-a,.088,h,stone ? (brick ? 0xbc7256 : 0xc5b9a6) : plaster);
        surfaceFinish(PlainSurface);
    };
    double last=start;
    for (int i=0;i<=wall.doors.count;++i) {
        bool door=open && i<wall.doors.count;
        double stop=door ? wall.doors[i].start : end;
        if (door && wall.doors[i].end<=start) continue;
        stop=fmin(stop,end);
        block(last,-.075,0,stop-last,.12,.36,slate);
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
    block(start,-.21,9.43,length,.27,.15,0x847665);
    block(start,-.28,9.58,length,.36,.42,plaster);
    if (roof) {
        block(start,-.15,10,length,.46,.79,plaster);
        block(start,-.22,10.78,length,.59,.115,roofColor(style));
    }
    for (int i=0;i<wall.doors.count;++i) {
        DoorSpan door=wall.doors[i];
        if (door.start<start-epsilon || door.end>end+epsilon) continue;
        bool primary=fabs(entry-(door.start+door.end)*.5)<epsilon;
        frontDoor(door.start,door.end-door.start,open,primary ? finish : TimberEntrance);
        double lamp=door.end+.65;
        if (lamp>end-.19) lamp=door.start-.65;
        if (lamp>start+.19 && lamp<end-.19 && (!wall.window.width || lamp<wall.window.start-.47 ||
            lamp>wall.window.start+wall.window.width+.47)) porchLamp(lamp,5.7,primary);
    }
    if (!window.width || window.start<start || window.start+window.width>end) return;
    double x=window.start,width=window.width,sill=window.sill;
    bool small=sill>5;
    if (timber) {
        surfaceFinish(TimberSurface);
        if (open) {
            block(x-.39,-.082,.36,width+.78,.12,sill-.36,wood);
            block(x-.39,-.082,window.head,width+.78,.12,9.44-window.head,wood);
            block(x-.39,-.082,sill,.39,.12,window.head-sill,wood);
            block(x+width,-.082,sill,.39,.12,window.head-sill,wood);
        } else block(x-.39,-.082,.36,width+.78,.12,9.08,wood);
        surfaceFinish(PlainSurface);
        int count=(int)limit(ceil(width/.42),4,24);
        for (int i=1;i<count;++i) {
            double a=x-.39+i*(width+.78)/count;
            block(a,-.105,.36,.035,.03,open ? sill-.36 : 9.07,0x936343);
            if (open) block(a,-.105,window.head,.035,.03,9.43-window.head,0x936343);
        }
    }
    glazing(window,!small,open);
    if (!small && front && sill>=2 && width>3) flowerBox(x+.05,width-.1,sill-1.12);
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
                else clear=other.kind==Garden || deck(other.kind);
            } else if (other.floor==room.floor && other.id<room.id && contains(inset(other.bounds,-.65),p))
                clear=false;
        }
        if (!clear) continue;
        block(x-.27,y-.27,-storeyHeight,.54,.54,storeyHeight,plaster);
        block(x-.3,y-.3,-storeyHeight,.6,.6,.74,slate);
    }
}

static void outsideEdges(const Plan &plan,const Space &room,double z,int highest,const Opening *entry,bool open=false) {
    Rect r=room.bounds;
    RoomWall walls[4];
    roomWalls(plan,room,entry,walls,false);
    for (int side=0;side<4;++side) {
        modelOrigin(r,side,z);
        const RoomWall &wall=walls[side];
        openingPlanes(room,side,wall,entry,10,true);
        for (int i=0;i<wall.exposed.count;++i) {
            Span span=wall.exposed[i];
            outsideWall(room.kind,span.start,span.end,wall,room.floor==highest && plan.appearance.roof==FlatRoof,
                        side==plan.plot.mainRoad || plan.plot.sides[side]==Road,plan.appearance,
                        entry && side==entry->side ? localPoint(r,entry->center,side).x : -1,open,plan.entrance.style);
        }
    }
}

void terraceRail(const Plan &plan,const Space &room,double height) {
    outsideEdges(plan,room,height,room.floor,nullptr);
}

void exteriorRoom(const Plan &plan,const Space &room,int highest,const Opening *entry,bool open) {
    Rect r=room.bounds;
    Color plaster=wallColors[plan.appearance.finish];
    double z=storeyHeight*room.floor+.2;
    modelOrigin(r,0,z);
    if (room.floor) supports(plan,room);
    if (!deck(room.kind)) {
        Color wall=room.kind==Stairs || room.kind==Passage ? slate : plaster;
        if (!open) {
            surfaceFinish(PlasterSurface);
            block(0,0,-.2,r.w,r.h,10.2,wall);
            surfaceFinish(PlainSurface);
        }
        block(-.08,-.08,9.58,r.w+.16,r.h+.16,.42,0xe7e3d6);
        const Appearance &style=plan.appearance;
        if (style.roof==FlatRoof && room.floor==highest && style.cover!=MatchingRoof) {
            Color roof=roofColor(style);
            surfaceFinish(StoneSurface);
            block(0,0,10,r.w,r.h,.022,roof);
            surfaceFinish(PlainSurface);
        }
    }
    outsideEdges(plan,room,z,highest,entry,open);
}
