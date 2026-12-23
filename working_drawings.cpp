#include "drafting.h"

static constexpr double parapet=.895,railHeight=3.51;

static double floorHeight(int floor) {return storeyHeight*floor+.2;}

static Point placed(Rect room,double x,double y,int turn) {
    Rect r=turnBounds(room,{x,y,0,0},turn);
    return {r.x,r.y};
}

static bool slidingDoor(const Space &a,const Space &b) {
    auto closed=[](Kind k) {return k==Bedroom || k==Bath || k==Office;};
    return closed(a.kind) || closed(b.kind);
}

static int typeIndex(Records<OpeningType> &types,const OpeningType &item) {
    for (int i=0;i<types.count;++i) {
        const OpeningType &t=types[i];
        if (t.window==item.window && t.sliding==item.sliding && t.entrance==item.entrance && t.outside==item.outside && t.form==item.form &&
            t.width==item.width && t.height==item.height && t.sill==item.sill) return i;
    }
    types.append()=item;
    return types.count-1;
}

static int millimetres(double feet) {return (int)round(feet*304.8);}

static OpeningType windowType(const WindowOpening &w) {
    return {true,false,false,false,WoodFrame,millimetres(w.width),millimetres(w.head-w.sill),millimetres(w.sill),0};
}

static OpeningType doorType(const Plan &plan,const Link &link,const Opening &door) {
    const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
    bool outside=door.type==WoodFrame && !(enclosed(a) && enclosed(b));
    return {false,door.type==WoodFrame && !outside && slidingDoor(a,b),false,outside,door.type,millimetres(door.width),millimetres(doorHead),0,0};
}

static Opening planDoor(const Plan &plan,const Link &link,int level) {
    const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
    if (a.floor!=b.floor || (level>=0 && a.floor!=level) || (!enclosed(a) && !enclosed(b))) return {};
    Opening door=opening(plan,a,b,link.door);
    return door.type==NoPartition ? Opening{} : door;
}

void openingTypes(const Plan &plan,Records<OpeningType> &types) {
    types.count=0;
    Opening entry={};
    int entrance=frontEntry(plan,entry);
    if (entrance && enclosed(plan.spaces[findSpace(plan,entrance)])) {
        OpeningType front={false,false,true,true,WoodFrame,millimetres(entry.width),millimetres(doorHead),0,0};
        ++types[typeIndex(types,front)].count;
    }
    for (int i=0;i<plan.links.count;++i) {
        Opening door=planDoor(plan,plan.links[i],-1);
        if (door.width) ++types[typeIndex(types,doorType(plan,plan.links[i],door))].count;
    }
    for (int i=0;i<plan.spaces.count;++i) {
        if (!enclosed(plan.spaces[i])) continue;
        RoomWall walls[4];
        roomWindows(plan,plan.spaces[i],walls);
        for (const RoomWall &wall:walls)
            if (wall.window.width) ++types[typeIndex(types,windowType(wall.window))].count;
    }
}

void openingTag(char (&text)[14],const Records<OpeningType> &types,int index) {
    int position=1;
    for (int i=0;i<index;++i) if (types[i].window==types[index].window) ++position;
    snprintf(text,sizeof(text),"%c%d",types[index].window ? 'W' : 'D',position);
}

static void tag(Draft &d,Point at,const Records<OpeningType> &types,const OpeningType &item) {
    for (int i=0;i<types.count;++i) {
        const OpeningType &t=types[i];
        if (t.window!=item.window || t.sliding!=item.sliding || t.entrance!=item.entrance || t.outside!=item.outside || t.form!=item.form ||
            t.width!=item.width || t.height!=item.height || t.sill!=item.sill) continue;
        char text[14];
        openingTag(text,types,i);
        roundMark(d,at,onPaper(d,2.5),DimensionLayer);
        note(d,at,text,2,.5,true);
        return;
    }
}

static void wallPieces(Records<Rect> &solid,const Space &room,const RoomWall *walls) {
    for (int side=0;side<4;++side) {
        const RoomWall &wall=walls[side];
        Records<Span,3> parts;
        parts.append()={0,side%2 ? room.bounds.h : room.bounds.w};
        for (int i=0;i<wall.doors.count;++i) excludeSpan(parts,wall.doors[i].start,wall.doors[i].end);
        if (wall.window.width) excludeSpan(parts,wall.window.start,wall.window.start+wall.window.width);
        for (int i=0;i<parts.count;++i) wallSections(wall,parts[i].start,parts[i].end,[&](double a,double b,double depth) {
            solid.append()=turnBounds(room.bounds,{a,0,b-a,depth},side);
        });
    }
}

static void drawWindow(Draft &d,const Space &room,const RoomWall &wall,int side,const Records<OpeningType> &types) {
    const WindowOpening &w=wall.window;
    auto at=[&](double x,double y) {return placed(room.bounds,x,y,side);};
    double middle=wall.depth*.5;
    for (double y=0;y<=wall.depth+epsilon;y+=wall.depth) stroke(d,at(w.start,y),at(w.start+w.width,y),WindowLayer);
    for (int i=-1;i<=1;i+=2) stroke(d,at(w.start,middle+i*.045),at(w.start+w.width,middle+i*.045),WindowLayer);
    for (int i=1;i<w.panes;++i) {
        double x=w.start+w.width*i/w.panes;
        stroke(d,at(x,middle-.12),at(x,middle+.12),WindowLayer);
    }
    tag(d,at(w.start+w.width*.5,-onPaper(d,3.4)),types,windowType(w));
}

static void hingedDoor(Draft &d,const Space &room,const Opening &entry,double depth,const Records<OpeningType> &types,const OpeningType &type) {
    double center=localPoint(room.bounds,entry.center,entry.side).x,half=entry.width*.5;
    auto at=[&](double x,double y) {return placed(room.bounds,x,y,entry.side);};
    Point hinge=at(center-half,depth),leaf=at(center-half,depth+entry.width),shut=at(center+half,depth);
    stroke(d,hinge,leaf,DoorLayer);
    stroke(d,at(center-half+.13,depth),at(center-half+.13,depth+entry.width),DoorLayer);
    stroke(d,leaf,at(center-half+.13,depth+entry.width),DoorLayer);
    arc(d,hinge,leaf,shut,DetailLayer);
    stroke(d,at(center-half,0),at(center+half,0),DetailLayer);
    tag(d,at(center,-onPaper(d,3.4)),types,type);
}

static void entryArrow(Draft &d,const Space &room,const Opening &entry) {
    double center=localPoint(room.bounds,entry.center,entry.side).x,size=onPaper(d,1.6);
    auto at=[&](double x,double y) {return placed(room.bounds,center+x,y,entry.side);};
    stroke(d,at(0,0),at(0,size*3.5),SectionLayer);
    for (int i=-1;i<=1;i+=2) stroke(d,at(0,size*3.5),at(i*size*.6,size*2.5),SectionLayer);
    note(d,at(0,size*5),"ENTRY",2,.5,true,false,true);
}

static void drawDoor(Draft &d,const Plan &plan,const Link &link,const Opening &door,const Records<OpeningType> &types) {
    double half=door.width*.5,depth=mm(plan.appearance.partitionMM*.5);
    auto at=[&](double along,double across) {
        return door.vertical ? Point{door.center.x+across,door.center.y+along} : Point{door.center.x+along,door.center.y+across};
    };
    OpeningType type=doorType(plan,link,door);
    if (type.outside) {
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)],&room=enclosed(a) ? a : b;
        Span shared;
        Opening placed=door;
        placed.side=(Side)sharedWallSide(room.bounds,(enclosed(a) ? b : a).bounds,shared);
        hingedDoor(d,room,placed,mm(plan.appearance.exteriorMM),types,type);
        return;
    }
    if (type.sliding) for (int i=-1;i<=1;i+=2) {
        double first=i<0 ? -half : -half*.12,last=i<0 ? half*.12 : half,y=i*depth*.42;
        stroke(d,at(first,y-.05),at(last,y-.05),DoorLayer);
        stroke(d,at(first,y+.05),at(last,y+.05),DoorLayer);
        stroke(d,at(first,y-.05),at(first,y+.05),DoorLayer);
        stroke(d,at(last,y-.05),at(last,y+.05),DoorLayer);
    } else if (door.type==PocketDoor) {
        for (int i=-1;i<=1;i+=2) {
            stroke(d,at(i*half*.45,-.05),at(i*half*1.7,-.05),HiddenLayer);
            stroke(d,at(i*half*.45,.05),at(i*half*1.7,.05),HiddenLayer);
        }
    } else for (int i=-1;i<=1;i+=2) stroke(d,at(-half,i*depth),at(half,i*depth),door.type==WoodFrame ? DetailLayer : HiddenLayer);
    tag(d,at(0,onPaper(d,3)+depth),types,type);
}

static void drawStairs(Draft &d,const Plan &plan,const Space &s) {
    StairRun run=stairRun(plan,s);
    int turn=roomTurn(s);
    auto at=[&](double x,double y) {return placed(s.bounds,x,y,turn);};
    bool up=linkedFlight(plan,s,1)>=0,down=linkedFlight(plan,s,-1)>=0;
    double middles[2]={};
    for (int k=0;k<(run.folded ? 2 : 1);++k) {
        bool onRight=run.folded && bool(k)!=run.rightFirst;
        double x=run.clear.x+(onRight ? run.flight+.055 : 0),width=run.flight-(run.folded ? .055 : 0);
        middles[k]=x+width*.5;
        for (int i=0;i<run.risers;++i) stroke(d,at(x,run.nearY-i*run.tread),at(x+width,run.nearY-i*run.tread),StairLayer);
    }
    if (run.folded) {
        double x=run.clear.x+run.flight;
        for (int i=-1;i<=1;i+=2) stroke(d,at(x+i*.05,run.farY),at(x+i*.05,run.nearY),StairLayer);
        stroke(d,at(x-.05,run.nearY),at(x+.05,run.nearY),StairLayer);
        stroke(d,at(x-.05,run.farY),at(x+.05,run.farY),StairLayer);
    }
    bool descending=down && !up;
    double head=onPaper(d,1.5),turnY=(run.clear.y+run.farY)*.5,start=run.nearY+onPaper(d,1.6);
    double firstX=middles[descending && run.folded],lastX=middles[run.folded && !descending];
    if (run.folded) {
        stroke(d,at(firstX,start),at(firstX,turnY),StairLayer);
        stroke(d,at(firstX,turnY),at(lastX,turnY),StairLayer);
        stroke(d,at(lastX,turnY),at(lastX,run.nearY),StairLayer);
    } else {
        if (descending) start=run.farY-onPaper(d,1.6);
        stroke(d,at(firstX,start),at(lastX,descending ? run.nearY : run.farY),StairLayer);
    }
    roundMark(d,at(firstX,start),onPaper(d,.6),StairLayer);
    double lastY=run.folded || descending ? run.nearY : run.farY,direction=run.folded || descending ? 1 : -1;
    for (int i=-1;i<=1;i+=2) stroke(d,at(lastX,lastY),at(lastX+i*head*.5,lastY-direction*head),StairLayer);
    note(d,at(firstX,start+(run.folded || !descending ? 1 : -1)*onPaper(d,2.6)),descending ? "DN" : "UP",2.2,.5,true,false,true);
}

static void drawFixture(Draft &d,const Space &room,const Fitting &piece,Configuration layout) {
    int turn=roomTurn(room),facing=(turn+piece.turn)%4;
    Rect r=turnBounds(room.bounds,piece.bounds,turn);
    double w=facing%2 ? r.h : r.w,h=facing%2 ? r.w : r.h;
    auto at=[&](double x,double y) {return placed(r,x,y,facing);};
    auto part=[&](double x,double y,double width,double depth) {box(d,turnBounds(r,{x,y,width,depth},facing),FixtureLayer);};
    Point center={midX(r),midY(r)};
    double radius=fmin(r.w,r.h)*.5;
    switch (piece.article) {
        case WovenRug: case ExerciseMat: return;
        case Houseplant: case LargePlant: case ShadeTree: case FruitTree: case Flowers: case Herbs:
            roundMark(d,center,radius,FixtureLayer);
            for (int i=0;i<4;++i) {
                double angle=i*pi*.25;
                stroke(d,{center.x-radius*cos(angle),center.y-radius*sin(angle)},{center.x+radius*cos(angle),center.y+radius*sin(angle)},FixtureLayer);
            }
            return;
        case Drain: case FloorLamp: case PedestalTable: case WaterBowl: case WaterTank: case Brazier:
            roundMark(d,center,radius,FixtureLayer);
            return;
        default: box(d,r,FixtureLayer);
    }
    switch (piece.article) {
        case SingleFrame: case DoubleFrame: case QueenFrame: case KingFrame: {
            int pillows=w>4 ? 2 : 1;
            double width=w/pillows;
            for (int i=0;i<pillows;++i) part(i*width+width*.1,.25,width*.8,1.2);
            stroke(d,at(0,1.9),at(w,1.9),FixtureLayer);
            break;
        }
        case SmallSofa: case LargeSofa: case Armchair: case Chaise: {
            double back=fmin(.75,h*.28);
            stroke(d,at(0,back),at(w,back),FixtureLayer);
            stroke(d,at(back*.7,back),at(back*.7,h),FixtureLayer);
            stroke(d,at(w-back*.7,back),at(w-back*.7,h),FixtureLayer);
            break;
        }
        case ToiletBowl:
            part(w*.05,0,w*.9,h*.28);
            roundMark(d,at(w*.5,h*.62),fmin(w*.42,h*.34),FixtureLayer);
            break;
        case Basin: roundMark(d,center,radius*.68,FixtureLayer);break;
        case BathBody: part(w*.08,h*.08,w*.84,h*.84);break;
        case ShowerBase:
            stroke(d,at(0,0),at(w,h),FixtureLayer);
            stroke(d,at(w,0),at(0,h),FixtureLayer);
            break;
        case KitchenUnit: {
            Worktop top=appliances(layout,piece.bounds.w,room.decor);
            const Rect cut[]={top.sink,top.hob};
            for (Rect item:cut) if (item.w>0) box(d,turnBounds(room.bounds,{piece.bounds.x+item.x,piece.bounds.y+item.y,item.w,item.h},turn),FixtureLayer);
            break;
        }
        case Wardrobe: stroke(d,at(0,h*.5),at(w,h*.5),FixtureLayer);break;
        case Refrigerator: case Washer: case Dryer: stroke(d,at(0,h*.85),at(w,h*.85),FixtureLayer);break;
        case Car:
            part(w*.12,h*.24,w*.76,h*.14);
            part(w*.12,h*.72,w*.76,h*.1);
            break;
        case SolarPanels: case SolarHeater: stroke(d,at(0,0),at(w,h),FixtureLayer);break;
        default: break;
    }
}

static double overlap(Rect a,Rect b) {
    return fmax(0,fmin(right(a),right(b))-fmax(a.x,b.x))*fmax(0,fmin(bottom(a),bottom(b))-fmax(a.y,b.y));
}

static double covered(const Records<Rect> &taken,Rect r) {
    double total=0;
    for (int i=0;i<taken.count;++i) total+=overlap(taken[i],r);
    return total;
}

static Rect noteBounds(const Draft &d,const DraftNote &n) {
    double w=noteWidth(d,n.text,n.size,n.bold)+onPaper(d,1.6),h=onPaper(d,n.size+1.2);
    return n.vertical ? Rect{n.at.x-h*.5,n.at.y-w*.5,h,w} : Rect{n.at.x-w*n.align,n.at.y-h*.5,w,h};
}

static void roomLabel(Draft &d,const Plan &plan,const Space &s,const Records<Rect> &taken) {
    Fittings set=roomFittings(plan,s);
    char size[72]="",amount[40],name[72];
    Rect inside=enclosed(s) || deck(s.kind) ? clearInside(plan,s) : s.bounds;
    if (plan.metric) snprintf(size,sizeof(size),"%.0f × %.0f",inside.w*304.8,inside.h*304.8);
    else {
        char w[24],h[24];
        shortDistance(w,sizeof(w),inside.w,false);
        shortDistance(h,sizeof(h),inside.h,false);
        snprintf(size,sizeof(size),"%s × %s",w,h);
    }
    double square=plan.metric ? metresPerFoot*metresPerFoot : 1;
    snprintf(amount,sizeof(amount),"%.2f %s",area(inside)*square,plan.metric ? "m²" : "ft²");
    snprintf(name,sizeof(name),"%s",spaceName(s));
    capitals(name);
    double nameSize=2.7,textSize=2.2;
    double width=fmax(noteWidth(d,name,nameSize,true),noteWidth(d,size,textSize,false))+onPaper(d,1);
    double room=inside.w-onPaper(d,1);
    if (width>room) {
        double shrink=fmax(.72,room/width);
        nameSize*=shrink;textSize*=shrink;width*=shrink;
    }
    double line=onPaper(d,textSize*1.45),height=onPaper(d,nameSize)+2*line;
    int lines=height<inside.h-onPaper(d,1) ? 3 : height-line<inside.h ? 2 : 1;
    int turn=roomTurn(s);
    Point best;
    double hidden=0;
    for (;;--lines) {
        height=onPaper(d,nameSize)+(lines-1)*line;
        best={midX(inside),midY(inside)};
        double lowest=1e9;
        for (int j=0;j<=8;++j) for (int i=0;i<=8;++i) {
            double spareX=fmax(0,inside.w-width-onPaper(d,3)),spareY=fmax(0,inside.h-height-onPaper(d,1.5));
            Rect r={midX(inside)-width*.5+(i/8.-.5)*spareX,midY(inside)-height*.5+(j/8.-.5)*spareY,width,height};
            double over=covered(taken,r),cost=.05*hypot(midX(r)-midX(inside),midY(r)-midY(inside))+4*over;
            for (int k=0;k<set.count;++k) {
                if (set.pieces[k].article==WovenRug) continue;
                Rect b=turnBounds(s.bounds,set.pieces[k].bounds,turn);
                cost+=overlap(r,b);
            }
            if (cost<lowest-epsilon) {lowest=cost;hidden=over;best={midX(r),midY(r)};}
        }
        if (lines<3 || hidden<epsilon) break;
    }
    double y=best.y-height*.5+onPaper(d,nameSize)*.5;
    note(d,{best.x,y},name,nameSize,.5,true,false,true);
    y+=onPaper(d,nameSize)*.5+line*.5;
    if (lines>1) note(d,{best.x,y},size,textSize,.5,false,false,true);
    if (lines>2) note(d,{best.x,y+line},amount,textSize,.5,false,false,true);
}

struct CutLine {
    bool vertical;
    double at;
    Side seen=LeftSide;
};

static void lookAtMost(const Plan &plan,CutLine &cut) {
    double before=0,after=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!enclosed(s)) continue;
        double low=cut.vertical ? s.bounds.x : s.bounds.y,high=cut.vertical ? right(s.bounds) : bottom(s.bounds),width=high-low;
        before+=area(s.bounds)*limit((cut.at-low)/width,0,1);
        after+=area(s.bounds)*limit((high-cut.at)/width,0,1);
    }
    cut.seen=cut.vertical ? (after>=before ? LeftSide : RightSide) : (before>=after ? FrontSide : BackSide);
}

static CutLine cutLine(const Plan &plan,int index) {
    const Space *stairs=nullptr,*largest=nullptr;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Stairs && !stairs && linkedFlight(plan,s,1)>=0) stairs=&s;
        if (enclosed(s) && (!largest || area(s.bounds)>area(largest->bounds))) largest=&s;
    }
    CutLine first={true,0};
    if (stairs) {
        StairRun run=stairRun(plan,*stairs);
        int turn=roomTurn(*stairs);
        double x=run.clear.x+run.flight*(run.folded && run.rightFirst ? 1.5 : .5);
        Point p=placed(stairs->bounds,x,run.depth*.5,turn);
        first.vertical=turn%2==0;
        first.at=first.vertical ? p.x : p.y;
    } else if (largest) first.at=midX(largest->bounds);
    if (!index) {lookAtMost(plan,first);return first;}
    CutLine second={!first.vertical,0};
    double best=-1e9;
    for (int i=0;i<plan.spaces.count;++i) for (int part=1;part<4;++part) {
        const Rect &r=plan.spaces[i].bounds;
        double at=second.vertical ? r.x+r.w*part*.25 : r.y+r.h*part*.25,score=part==2 ? .2 : 0;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &s=plan.spaces[j];
            double low=second.vertical ? s.bounds.x : s.bounds.y,high=second.vertical ? right(s.bounds) : bottom(s.bounds);
            if (fabs(at-low)<.6 || fabs(at-high)<.6) score-=5;
            if (at<=low || at>=high) continue;
            score+=s.kind==Stairs ? -1.5 : enclosed(s) ? 1 : .1;
        }
        if (score>best) {best=score;second.at=at;}
    }
    lookAtMost(plan,second);
    return second;
}

static void include(Rect &all,Rect r) {
    if (!all.w) {all=r;return;}
    double x=fmin(all.x,r.x),y=fmin(all.y,r.y);
    all={x,y,fmax(right(all),right(r))-x,fmax(bottom(all),bottom(r))-y};
}

static Rect floorBounds(const Plan &plan,int level) {
    Rect all={};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if ((level>=0 && s.floor!=level) || s.kind==Garden || s.kind==Cutout) continue;
        include(all,s.bounds);
    }
    return all;
}

void drawingTitle(Draft &d,const char *name) {
    Rect extent=draftExtent(d);
    char text[72],scale[24];
    snprintf(text,sizeof(text),"%s",name);
    capitals(text);
    double x=midX(extent),y=bottom(extent)+onPaper(d,6),half=noteWidth(d,text,3.2,true)*.5+onPaper(d,2);
    note(d,{x,y},text,3.2,.5,true);
    stroke(d,{x-half,y+onPaper(d,2.6)},{x+half,y+onPaper(d,2.6)},OutlineLayer);
    snprintf(scale,sizeof(scale),"SCALE 1:%.0f",d.ratio);
    note(d,{x,y+onPaper(d,5)},scale,2.4,.5);
}

static void levelText(char *text,int size,double height,bool metric) {
    if (metric) {snprintf(text,size,"%s%.3f",height<-epsilon ? "-" : height>epsilon ? "+" : "±",fabs(height)*metresPerFoot);return;}
    char value[28];
    shortDistance(value,sizeof(value),fabs(height),false);
    snprintf(text,size,"%s%s",height<-epsilon ? "-" : height>epsilon ? "+" : "±",value);
}

struct WallMark {int side;double line,along;};

static bool clearBeside(const Plan &plan,const Space &room,int side,double reach) {
    double length=side%2 ? room.bounds.h : room.bounds.w;
    Rect strip=turnBounds(room.bounds,{epsilon,-reach,length-2*epsilon,reach-epsilon},side);
    for (int i=0;i<plan.spaces.count;++i)
        if (plan.spaces[i].floor==room.floor && enclosed(plan.spaces[i]) && overlaps(plan.spaces[i].bounds,strip)) return false;
    return true;
}

static void wallDimensions(Draft &d,const Records<WallMark> &marks,bool metric) {
    for (int i=0;i<marks.count;++i) {
        auto same=[&](int j) {return marks[j].side==marks[i].side && fabs(marks[j].line-marks[i].line)<epsilon;};
        bool done=false;
        for (int j=0;j<i;++j) done|=same(j);
        if (done) continue;
        Records<double> points;
        for (int j=i;j<marks.count;++j) if (same(j)) points.append()=marks[j].along;
        int side=marks[i].side;
        double line=marks[i].line,outward=side==RightSide || side==FrontSide ? 1 : -1;
        dimensions(d,points,side%2,line+outward*onPaper(d,11),line+outward*onPaper(d,1),metric);
    }
}

static void placeDoor(Draft &d,const Plan &plan,const Opening &door,const Records<Rect> &solid,Records<Rect> &taken) {
    bool vertical=door.vertical;
    double depth=mm(plan.appearance.partitionMM*.5),half=door.width*.5;
    double line=vertical ? door.center.x : door.center.y,middle=vertical ? door.center.y : door.center.x;
    double nearest=1e9,away=-1,along=1;
    for (int side=-1;side<=1;side+=2) {
        double beside=line+side*(depth+.04);
        for (int i=0;i<solid.count;++i) {
            const Rect &r=solid[i];
            if ((vertical ? r.x : r.y)>beside || (vertical ? right(r) : bottom(r))<beside) continue;
            double before=middle-half-(vertical ? bottom(r) : right(r)),after=(vertical ? r.y : r.x)-middle-half;
            if (before>-half && before<nearest-epsilon) {nearest=before;away=side;along=-1;}
            if (after>-half && after<nearest-epsilon) {nearest=after;away=side;along=1;}
        }
    }
    if (nearest<mm(100) || nearest>1e8) return;
    auto place=[&](double across,double from) {
        double x=line+away*(depth+across),y=middle+along*(half+nearest-from);
        return vertical ? Point{x,y} : Point{y,x};
    };
    double at=onPaper(d,2.6),tick=onPaper(d,.9),size=2.2;
    char text[32];
    if (plan.metric) snprintf(text,sizeof(text),"%.0f",nearest*304.8);
    else shortDistance(text,sizeof(text),nearest,false);
    double width=noteWidth(d,text,size,false);
    stroke(d,place(at,0),place(at,nearest),DimensionLayer);
    stroke(d,place(0,nearest),place(at+onPaper(d,1.2),nearest),DimensionLayer);
    for (int i=0;i<2;++i) {
        Point p=place(at,i*nearest);
        stroke(d,{p.x-tick,p.y+tick},{p.x+tick,p.y-tick},DimensionLayer);
    }
    note(d,place(at+onPaper(d,.6+size*.5),fmax(nearest,width+onPaper(d,1))*.5),text,size,.5,false,vertical,true);
    Point first=place(at-onPaper(d,1),0),last=place(at+onPaper(d,1),nearest);
    taken.append()={fmin(first.x,last.x),fmin(first.y,last.y),fabs(last.x-first.x),fabs(last.y-first.y)};
}

void floorDraft(Draft &d,const Plan &plan,int level,const Records<OpeningType> &types) {
    Records<WallMark> inner;
    Records<Rect> solid;
    Records<double> openings[4],rooms[4];
    Rect extent=floorBounds(plan,level),drawn={};
    Opening entry={};
    int entrance=level==0 ? frontEntry(plan,entry) : 0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        include(drawn,s.bounds);
        if (s.kind==Cutout) {
            box(d,s.bounds,OutlineLayer);
            stroke(d,{s.bounds.x,s.bounds.y},{right(s.bounds),bottom(s.bounds)},DetailLayer);
            stroke(d,{right(s.bounds),s.bounds.y},{s.bounds.x,bottom(s.bounds)},DetailLayer);
            continue;
        }
        RoomWall walls[4];
        roomWalls(plan,s,s.id==entrance ? &entry : nullptr,walls,true);
        for (int side=0;side<4;++side) {
            const RoomWall &wall=walls[side];
            auto along=[&](double t) {Point p=placed(s.bounds,t,0,side);return side%2 ? p.y : p.x;};
            if (s.kind!=Garden && fabs(wallLine(s.bounds,side)-wallLine(extent,side))<epsilon) {
                rooms[side].append()=along(0);
                rooms[side].append()=along(side%2 ? s.bounds.h : s.bounds.w);
            }
            for (int j=0;j<wall.exposed.count;++j) {
                Span span=wall.exposed[j];
                if (!enclosed(s) && !deck(s.kind)) continue;
                rooms[side].append()=along(0);
                rooms[side].append()=along(side%2 ? s.bounds.h : s.bounds.w);
                if (!enclosed(s)) continue;
                double line=wallLine(s.bounds,side),inward=fabs(line-wallLine(extent,side));
                bool own=inward>8 && clearBeside(plan,s,side,onPaper(d,24));
                auto add=[&](double t) {
                    if (own) inner.append()={side,line,along(t)};
                    else openings[side].append()=along(t);
                };
                add(span.start);
                add(span.end);
                const WindowOpening &w=wall.window;
                if (w.width && w.start>=span.start && w.start<span.end) {
                    add(w.start);
                    add(w.start+w.width);
                }
                for (int k=0;k<wall.doors.count;++k) if (wall.doors[k].start>=span.start-epsilon && wall.doors[k].start<span.end) {
                    add(wall.doors[k].start);
                    add(wall.doors[k].end);
                }
            }
            if (guarded(s)) for (int j=0;j<wall.exposed.count;++j) {
                Span span=wall.exposed[j];
                stroke(d,placed(s.bounds,span.start,0,side),placed(s.bounds,span.end,0,side),OutlineLayer);
                stroke(d,placed(s.bounds,span.start,.36,side),placed(s.bounds,span.end,.36,side),DetailLayer);
            }
        }
        if (!enclosed(s) && !guarded(s)) box(d,s.bounds,DetailLayer);
        if (enclosed(s)) {
            wallPieces(solid,s,walls);
            for (int side=0;side<4;++side) if (walls[side].window.width) drawWindow(d,s,walls[side],side,types);
        }
        if (s.id==entrance && enclosed(s)) {
            OpeningType front={false,false,true,true,WoodFrame,millimetres(entry.width),millimetres(doorHead),0,0};
            hingedDoor(d,s,entry,walls[entry.side].depth,types,front);
        } else if (s.id==entrance) entryArrow(d,s,entry);
        Fittings set=roomFittings(plan,s);
        if (s.kind==Stairs) drawStairs(d,plan,s);
        else for (int j=0;j<set.count;++j) drawFixture(d,s,set.pieces[j],set.layout);
    }
    for (int i=0;i<plan.links.count;++i) {
        Opening door=planDoor(plan,plan.links[i],level);
        if (door.width) drawDoor(d,plan,plan.links[i],door,types);
    }
    if (level+1<plan.floors) {
        ColumnLayout columns;
        supportColumns(plan,columns);
        for (int i=0;i<columns.columns.count;++i)
            if (level<columns.columns[i].top) solid.append()=columns.columns[i].bounds;
    }
    outlineAreas(d,solid,WallLayer,WallFill);
    wallDimensions(d,inner,plan.metric);
    Records<Rect> taken=solid;
    for (int i=0;i<plan.links.count;++i) {
        Opening door=planDoor(plan,plan.links[i],level);
        if (door.width && !doorType(plan,plan.links[i],door).outside) placeDoor(d,plan,door,solid,taken);
    }
    for (int i=0;i<d.notes.count;++i) taken.append()=noteBounds(d,d.notes[i]);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level+1 || s.kind!=Balcony) continue;
        include(drawn,s.bounds);
        box(d,s.bounds,HiddenLayer);
        const char *text="BALCONY ABOVE";
        double away=onPaper(d,1.8),wide=noteWidth(d,text,1.9,false),lowest=1e9,at=0;
        const double heights[]={bottom(s.bounds)+away,bottom(s.bounds)-away,s.bounds.y+away,s.bounds.y-away};
        for (double y:heights) {
            double cost=covered(taken,{midX(s.bounds)-wide*.5,y-away*.5,wide,away});
            if (cost<lowest-epsilon) {lowest=cost;at=y;}
        }
        note(d,{midX(s.bounds),at},text,1.9,.5,false,false,true);
        taken.append()=noteBounds(d,d.notes[d.notes.count-1]);
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==level && s.kind!=Stairs && s.kind!=Cutout) roomLabel(d,plan,s,taken);
    }
    if (flat(plan.plot)) {
        Point points[6];
        int count=outline(plan.plot,false,points);
        for (int i=0;i<count;++i) stroke(d,points[i],points[(i+1)%count],OutlineLayer);
        include(drawn,{0,0,plan.plot.width,depth(plan.plot)});
    }
    if (!extent.w) return;
    double first=onPaper(d,10.5),step=onPaper(d,6.5);
    for (int side=0;side<4;++side) {
        bool vertical=side%2;
        double edge=wallLine(drawn,side),direction=side==RightSide || side==FrontSide ? 1 : -1,at=edge+direction*first;
        sortPoints(openings[side]);
        sortPoints(rooms[side]);
        if (openings[side].count>rooms[side].count) {
            dimensions(d,openings[side],vertical,at,edge+direction*onPaper(d,4),plan.metric);
            at+=direction*step;
        }
        if (rooms[side].count>2) {
            dimensions(d,rooms[side],vertical,at,edge+direction*onPaper(d,4),plan.metric);
            at+=direction*step;
        }
        if (side==FrontSide || side==RightSide) continue;
        Records<double> whole;
        whole.append()=vertical ? extent.y : extent.x;
        whole.append()=vertical ? bottom(extent) : right(extent);
        dimensions(d,whole,vertical,at,edge+direction*onPaper(d,4),plan.metric);
    }
    if (flat(plan.plot)) return;
    Rect outer=draftExtent(d);
    for (int i=0;i<2;++i) {
        CutLine cut=cutLine(plan,i);
        char letter[2]={(char)('A'+i),0};
        double view=cut.seen==LeftSide || cut.seen==BackSide ? 1 : -1;
        for (int end=0;end<2;++end) {
            double direction=end ? 1 : -1,size=onPaper(d,5);
            double from=cut.vertical ? (end ? bottom(outer)+onPaper(d,1) : outer.y-onPaper(d,1)) : (end ? right(outer)+onPaper(d,1) : outer.x-onPaper(d,1));
            auto at=[&](double along,double across) {return cut.vertical ? Point{cut.at+view*across,along} : Point{along,cut.at+view*across};};
            stroke(d,at(from,0),at(from+direction*size,0),SectionLayer);
            stroke(d,at(from+direction*size,0),at(from+direction*size,onPaper(d,3)),SectionLayer);
            stroke(d,at(from+direction*size,onPaper(d,3)),at(from+direction*(size-onPaper(d,.8)),onPaper(d,2)),SectionLayer);
            stroke(d,at(from+direction*size,onPaper(d,3)),at(from+direction*(size+onPaper(d,.8)),onPaper(d,2)),SectionLayer);
            note(d,at(from+direction*size*.6,-onPaper(d,2.4)),letter,3,.5,true);
        }
    }
}

struct RoofShape {
    Rect frame;
    int top;
    double height;
    RoofForm form;
    int start;
};

static RoofShape roofShape(const Plan &plan) {
    RoofShape roof={{},0,0,plan.appearance.roof,0};
    for (int i=0;i<plan.spaces.count;++i) roof.top=fmax(roof.top,plan.spaces[i].floor);
    if (roof.form==FlatRoof) return roof;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=roof.top || !enclosed(s)) continue;
        include(roof.frame,s.bounds);
    }
    roof.height=fmin(6.2,fmin(roof.frame.w,roof.frame.h)*.19);
    roof.start=roof.form==SingleSlope ? (plan.plot.mainRoad+2)%4 : roof.frame.w<roof.frame.h ? 1 : 0;
    return roof;
}

static double roofRise(const RoofShape &roof,Point p) {
    int count=roof.form==SingleSlope ? 1 : roof.form==GableRoof ? 2 : 4;
    double lowest=1e9;
    for (int i=0;i<count;++i) {
        int turn=(roof.start+i*(count==2 ? 2 : 1))%4;
        double w=turn%2 ? roof.frame.h : roof.frame.w,depth=turn%2 ? roof.frame.w : roof.frame.h;
        double span=roof.form==SingleSlope ? depth : fmin(w,depth)*.5;
        lowest=fmin(lowest,.29+(localPoint(roof.frame,p,turn).y+.62)*roof.height/span);
    }
    return lowest;
}

static bool onRoof(const Plan &plan,const RoofShape &roof,Point p) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==roof.top && enclosed(s) && contains(projectionBounds(plan.plot,s.bounds,.62),p)) return true;
    }
    return false;
}

template<typename Rise>
static void roofLine(Draft &d,double start,double end,double base,Rise rise,Layer layer) {
    constexpr int steps=240;
    Point previous={};
    bool open=false;
    double slope=0;
    Point corner={};
    for (int i=0;i<=steps;++i) {
        double u=start+(end-start)*i/steps,h=rise(u);
        Point p={u,-(base+h)};
        if (h<=0) {
            if (open) {stroke(d,corner,previous,layer);stroke(d,previous,{previous.x,-base},layer);}
            open=false;
            continue;
        }
        if (!open) {
            stroke(d,{u,-base},p,layer);
            corner=previous=p;
            open=true;
            slope=1e9;
            continue;
        }
        double next=(p.y-previous.y)/(p.x-previous.x);
        if (slope>1e8) slope=next;
        if (fabs(next-slope)>.02) {
            stroke(d,corner,previous,layer);
            corner=previous;
            slope=next;
        }
        previous=p;
    }
    if (open) {stroke(d,corner,previous,layer);stroke(d,previous,{previous.x,-base},layer);}
}

static void levelMarks(Draft &d,const Plan &plan,double left,double last,const RoofShape &roof,double ridge) {
    Records<double> heights,whole;
    heights.append()=0;
    double at=last+onPaper(d,7),size=onPaper(d,1.6),above=onPaper(d,9);
    auto mark=[&](double height,const char *name) {
        char value[32],text[72];
        levelText(value,sizeof(value),height-floorHeight(0),plan.metric);
        snprintf(text,sizeof(text),"%s  %s",value,name);
        Point p={at,-height};
        double level=fmin(p.y,above-onPaper(d,3.4)),bend=at+onPaper(d,2);
        above=level;
        stroke(d,{last+onPaper(d,2),p.y},{bend,p.y},DimensionLayer);
        stroke(d,{bend,p.y},{bend+p.y-level,level},DimensionLayer);
        stroke(d,{bend+p.y-level,level},{at+onPaper(d,34),level},DimensionLayer);
        stroke(d,p,{p.x-size*.6,p.y-size},DimensionLayer);
        stroke(d,p,{p.x+size*.6,p.y-size},DimensionLayer);
        stroke(d,{p.x-size*.6,p.y-size},{p.x+size*.6,p.y-size},DimensionLayer);
        note(d,{bend+p.y-level+onPaper(d,.4),level-onPaper(d,1.6)},text,2.2,0);
    };
    mark(0,"GROUND LINE");
    for (int f=0;f<=roof.top;++f) {
        char name[48];
        if (f==0) snprintf(name,sizeof(name),"GROUND FLOOR");
        else floorTitle(name,sizeof(name),f,plan);
        capitals(name);
        double z=floorHeight(f);
        mark(z,name);
        if (f) heights.append()=z;
    }
    double top=floorHeight(roof.top+1);
    bool covered=false;
    for (int i=0;i<plan.spaces.count;++i) covered|=plan.spaces[i].floor==roof.top && enclosed(plan.spaces[i]);
    if (covered) {
        mark(top,"ROOF SLAB");
        heights.append()=top;
        double peak=roof.form==FlatRoof ? top+parapet : ridge;
        mark(peak,roof.form==FlatRoof ? "PARAPET" : "RIDGE");
        heights.append()=peak;
    }
    for (int i=0;i<heights.count;++i) heights[i]=-heights[i];
    dimensions(d,heights,true,left-onPaper(d,8),left-onPaper(d,2),plan.metric);
    whole.append()=heights[0];
    for (int i=1;i<heights.count;++i) if (heights[i]<whole[0]) whole[0]=heights[i];
    whole.append()=0;
    if (heights.count>2) dimensions(d,whole,true,left-onPaper(d,14.5),left-onPaper(d,2),plan.metric);
}

static void groundLine(Draft &d,double start,double end) {
    stroke(d,{start,0},{end,0},GroundLayer);
    double step=onPaper(d,3.2),length=onPaper(d,1.8);
    for (double x=start+length;x<end;x+=step) stroke(d,{x,0},{x-length,length},DetailLayer);
}

struct Face {
    Rect area;
    double depth;
};

struct FaceLine {
    Point a,b;
    double depth;
    Layer layer;
};

static Span facade(Draft &d,const Plan &plan,int side,double from,Records<Face> &faces,const RoofShape &roof,double &ridge) {
    Rect plot={0,0,plan.plot.width,depth(plan.plot)};
    double length=side%2 ? plot.h : plot.w;
    Records<FaceLine> lines;
    Layer outline=from>0 ? DetailLayer : OutlineLayer;
    Opening entry={};
    int entrance=frontEntry(plan,entry);
    double left=1e9,last=-1e9;
    auto across=[&](Point p) {return length-localPoint(plot,p,side).x;};
    auto away=[&](Point p) {return localPoint(plot,p,side).y;};
    auto frame=[&](Rect r,double depth,Layer layer) {
        Point p[]={{r.x,r.y},{right(r),r.y},{right(r),bottom(r)},{r.x,bottom(r)}};
        for (int i=0;i<4;++i) lines.append()={p[i],p[(i+1)%4],depth,layer};
    };
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!enclosed(s) && !guarded(s)) continue;
        RoomWall walls[4];
        roomWalls(plan,s,s.id==entrance ? &entry : nullptr,walls,false);
        const RoomWall &wall=walls[side];
        Records<Span,3> edge;
        if (s.floor<roof.top) lowerRoofEdge(plan,s,side,wall,edge);
        double z=floorHeight(s.floor),whole=side%2 ? s.bounds.h : s.bounds.w,distance=away(placed(s.bounds,0,0,side));
        if (distance<from) continue;
        auto span=[&](double a,double b,double low,double high) {
            double u=across(placed(s.bounds,a,0,side)),v=across(placed(s.bounds,b,0,side));
            left=fmin(left,fmin(u,v));last=fmax(last,fmax(u,v));
            return Rect{fmin(u,v),-high,fabs(v-u),high-low};
        };
        for (int j=0;j<edge.count;++j) faces.append()={span(edge[j].start,edge[j].end,z+storeyHeight,z+storeyHeight+roofGuard),distance};
        Records<Span,3> parts=wall.exposed;
        if (wall.adjoining) parts.append()={0,whole};
        for (int j=0;j<parts.count;++j) {
            Span part=parts[j];
            if (part.end-part.start<.05) continue;
            if (!enclosed(s)) {
                Rect r=span(part.start,part.end,z-slabDepth,z+railHeight);
                faces.append()={r,distance};
                frame(r,distance-.02,outline);
                const double rails[]={0,.58,railHeight-.24};
                for (double h:rails) lines.append()={{r.x,-(z+h)},{right(r),-(z+h)},distance-.02,DetailLayer};
                int bars=(int)limit(ceil(r.w/.42),1,200);
                for (int k=1;k<bars;++k) lines.append()={{r.x+r.w*k/bars,-(z+.58)},{r.x+r.w*k/bars,-(z+railHeight-.24)},distance-.02,FixtureLayer};
                continue;
            }
            double high=z+storeyHeight+(roof.form==FlatRoof && s.floor==roof.top ? parapet : 0);
            faces.append()={span(part.start,part.end,s.floor ? z-slabDepth : 0,high),distance};
            Rect band=span(part.start,part.end,z+storeyHeight-slabDepth,z+storeyHeight);
            lines.append()={{band.x,band.y},{right(band),band.y},distance-.01,DetailLayer};
            lines.append()={{band.x,bottom(band)},{right(band),bottom(band)},distance-.01,DetailLayer};
            const WindowOpening &w=wall.window;
            if (w.width && w.start>=part.start && w.start<part.end) {
                Rect r=span(w.start,w.start+w.width,z+w.sill,z+w.head);
                frame(r,distance-.01,WindowLayer);
                for (int k=0;k<w.panes;++k) frame(inset({r.x+r.w*k/w.panes,r.y,r.w/w.panes,r.h},.12),distance-.01,WindowLayer);
                lines.append()={{r.x-.2,bottom(r)+.12},{right(r)+.2,bottom(r)+.12},distance-.01,DetailLayer};
            }
            for (int k=0;k<wall.doors.count;++k) {
                DoorSpan door=wall.doors[k];
                if (door.start<part.start-epsilon || door.start>=part.end || door.type==NoPartition) continue;
                Rect r=span(door.start,door.end,z,z+doorHead);
                frame(r,distance-.01,DoorLayer);
                frame(inset(r,.18),distance-.01,DetailLayer);
                if (door.type==WoodFrame) lines.append()={{midX(r),r.y+.18},{midX(r),bottom(r)-.18},distance-.01,DetailLayer};
            }
        }
    }
    ColumnLayout columns;
    supportColumns(plan,columns);
    for (int i=0;i<columns.columns.count;++i) {
        const SupportColumn &c=columns.columns[i];
        double u=across({c.bounds.x,c.bounds.y}),v=across({right(c.bounds),bottom(c.bounds)});
        double distance=fmin(away({c.bounds.x,c.bounds.y}),away({right(c.bounds),bottom(c.bounds)}));
        bool hidden=true;
        for (int f=0;f<c.top && hidden;++f) for (int j=0;j<plan.spaces.count;++j) {
            const Space &s=plan.spaces[j];
            if (s.floor==f && !enclosed(s) && overlaps(s.bounds,c.bounds)) hidden=false;
        }
        if (hidden || distance<from) continue;
        Rect r={fmin(u,v),-floorHeight(c.top)+slabDepth,fabs(v-u),floorHeight(c.top)-slabDepth};
        faces.append()={r,distance+.03};
    }
    for (int i=0;i<faces.count;++i) {
        bool done=faces[i].depth<from;
        for (int j=0;j<i;++j) done|=fabs(faces[j].depth-faces[i].depth)<.02;
        if (done) continue;
        Records<Rect> level;
        for (int j=i;j<faces.count;++j) if (fabs(faces[j].depth-faces[i].depth)<.02) level.append()=faces[j].area;
        Draft edge;
        edge.ratio=d.ratio;
        outlineAreas(edge,level,OutlineLayer,SiteFill);
        for (int j=0;j<edge.lines.count;++j) lines.append()={edge.lines[j].a,edge.lines[j].b,faces[i].depth,outline};
    }
    for (int i=0;i<lines.count;++i) {
        const FaceLine &l=lines[i];
        bool level=fabs(l.a.y-l.b.y)<epsilon;
        double start=level ? fmin(l.a.x,l.b.x) : fmin(l.a.y,l.b.y),end=level ? fmax(l.a.x,l.b.x) : fmax(l.a.y,l.b.y);
        Records<Span,3> shown[2];
        for (int beside=0;beside<2;++beside) {
            Records<Span,3> &parts=shown[beside];
            parts.append()={start,end};
            double fixed=(level ? l.a.y : l.a.x)+(beside ? .001 : -.001);
            for (int j=0;j<faces.count && parts.count;++j) {
                const Face &f=faces[j];
                if (f.depth>l.depth-.025) continue;
                double low=level ? f.area.y : f.area.x,high=level ? bottom(f.area) : right(f.area);
                if (fixed>low && fixed<high) excludeSpan(parts,level ? f.area.x : f.area.y,level ? right(f.area) : bottom(f.area));
            }
        }
        for (int j=0;j<shown[0].count;++j) excludeSpan(shown[1],shown[0][j].start,shown[0][j].end);
        for (const Records<Span,3> &parts:shown) for (int j=0;j<parts.count;++j) {
            if (level) stroke(d,{parts[j].start,l.a.y},{parts[j].end,l.a.y},l.layer);
            else stroke(d,{l.a.x,parts[j].start},{l.a.x,parts[j].end},l.layer);
        }
    }
    if (roof.form!=FlatRoof && roof.frame.w) {
        double base=floorHeight(roof.top+1),reach=(side%2 ? plot.w : plot.h)-from;
        double a=across({roof.frame.x,roof.frame.y}),b=across({right(roof.frame),bottom(roof.frame)});
        roofLine(d,fmin(a,b)-1,fmax(a,b)+1,base,[&](double u) {
            double highest=0;
            for (int i=0;i<=80;++i) {
                Point p=placed(plot,length-u,from+reach*i/80,side);
                if (onRoof(plan,roof,p)) highest=fmax(highest,roofRise(roof,p));
            }
            ridge=fmax(ridge,base+highest);
            return highest;
        },outline);
    }
    return {left,last};
}

static bool beyond(const CutLine &cut,double at) {
    return cut.seen==LeftSide || cut.seen==BackSide ? at>cut.at : at<cut.at;
}

static void sectionStairs(Draft &d,Records<Rect> &solid,const Plan &plan,const Space &s,CutLine cut) {
    StairRun run=stairRun(plan,s);
    int turn=roomTurn(s);
    bool runs=(turn%2==0)==cut.vertical;
    auto along=[&](double x,double y) {Point p=placed(s.bounds,x,y,turn);return cut.vertical ? p.y : p.x;};
    Point center=cut.vertical ? Point{cut.at,midY(s.bounds)} : Point{midX(s.bounds),cut.at};
    Point local=localPoint(s.bounds,center,turn);
    double z=s.floor ? floorHeight(s.floor) : .2,half=run.risers*run.rise;
    constexpr double waist=.5;
    auto piece=[&](double a,double b,double low,double high) {solid.append()={fmin(a,b),-high,fabs(b-a),high-low};};
    if (run.folded) {
        if (runs) piece(along(local.x,run.clear.y),along(local.x,run.farY),z+half-slabDepth,z+half);
        else if (local.y<run.farY) piece(along(run.clear.x,local.y),along(right(run.clear),local.y),z+half-slabDepth,z+half);
    }
    for (int k=0;k<(run.folded ? 2 : 1);++k) {
        bool onRight=run.folded && bool(k)!=run.rightFirst;
        double x=run.clear.x+(onRight ? run.flight+.055 : 0),width=run.flight-(run.folded ? .055 : 0),base=z+(k ? half : 0);
        bool severed=runs && local.x>=x && local.x<=x+width;
        Point middle=placed(s.bounds,x+width*.5,(run.nearY+run.farY)*.5,turn);
        if (runs && !severed && !beyond(cut,cut.vertical ? middle.x : middle.y)) continue;
        for (int i=0;i<run.risers;++i) {
            double y=k ? run.farY+i*run.tread : run.nearY-i*run.tread,next=k ? y+run.tread : y-run.tread,top=base+(i+1)*run.rise;
            if (runs) {
                double a=along(x,y),b=along(x,next);
                Layer layer=severed ? OutlineLayer : DetailLayer;
                stroke(d,{a,-(top-run.rise)},{a,-top},layer);
                if (i+1==run.risers) continue;
                stroke(d,{a,-top},{b,-top},layer);
                Point low={a,-(top-run.rise-waist)},high={b,-(top-waist)};
                double buried=i || k ? 0 : fmin(1,waist/run.rise);
                stroke(d,{low.x+(high.x-low.x)*buried,low.y+(high.y-low.y)*buried},high,layer);
                if (i+2==run.risers) stroke(d,high,{b,-top},layer);
                if (severed) solidArea(d,{a,-top},{b,-top},high,low,WallFill);
            } else if (i+1<run.risers && fmin(y,next)<=local.y && fmax(y,next)>local.y)
                piece(along(x,local.y),along(x+width,local.y),top-.4,top);
        }
    }
}

void sectionDraft(Draft &d,const Plan &plan,int index) {
    CutLine cut=cutLine(plan,index);
    RoofShape roof=roofShape(plan);
    Records<Rect> solid;
    Opening entry={};
    int entrance=frontEntry(plan,entry);
    double left=1e9,last=-1e9,end=cut.vertical ? depth(plan.plot) : plan.plot.width;
    bool mirrored=cut.seen==RightSide || cut.seen==BackSide;
    Records<Face> hidden;
    auto lower=[&](const Rect &r) {return cut.vertical ? r.y : r.x;};
    auto upper=[&](const Rect &r) {return cut.vertical ? bottom(r) : right(r);};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        const Rect &r=s.bounds;
        double across=cut.vertical ? r.x : r.y,far=cut.vertical ? right(r) : bottom(r);
        if (cut.at<=across+epsilon || cut.at>=far-epsilon || s.kind==Garden) continue;
        double a=lower(r),b=upper(r),z=floorHeight(s.floor);
        char name[48];
        snprintf(name,sizeof(name),"%s",spaceName(s));
        capitals(name);
        if (enclosed(s)) hidden.append()={{a,-(z+storeyHeight),b-a,storeyHeight},-1};
        if (s.kind!=Parking || s.floor || plan.floors>1) {left=fmin(left,a);last=fmax(last,b);}
        bool below=s.kind==Stairs && linkedFlight(plan,s,-1)>=0,above=s.kind==Stairs && linkedFlight(plan,s,1)>=0;
        if (!s.floor) solid.append()={a,-.2,b-a,enclosed(s) ? .5 : .2};
        else if (!below) solid.append()={a,-z,b-a,slabDepth};
        else {
            StairRun run=stairRun(plan,s);
            int turn=roomTurn(s);
            Rect landing=turnBounds(r,{0,run.nearY,run.width,run.depth-run.nearY},turn);
            double low=cut.vertical ? landing.x : landing.y,high=cut.vertical ? right(landing) : bottom(landing);
            if (cut.at>low && cut.at<high) solid.append()={lower(landing),-z,upper(landing)-lower(landing),slabDepth};
        }
        if (above || (s.kind==Stairs && !below)) sectionStairs(d,solid,plan,s,cut);
        RoomWall walls[4];
        roomWalls(plan,s,s.id==entrance ? &entry : nullptr,walls,true);
        int ends[]={cut.vertical ? BackSide : LeftSide,cut.vertical ? FrontSide : RightSide};
        if (!enclosed(s)) {
            if (guarded(s)) for (int e=0;e<2;++e) {
                const RoomWall &wall=walls[ends[e]];
                Point p=cut.vertical ? Point{cut.at,e ? bottom(r) : r.y} : Point{e ? right(r) : r.x,cut.at};
                double position=localPoint(r,p,ends[e]).x;
                for (int j=0;j<wall.exposed.count;++j) if (position>wall.exposed[j].start && position<wall.exposed[j].end) {
                    double x=e ? b-.36 : a;
                    solid.append()={x,-z-.58,.36,.58};
                    box(d,{x+.1,-z-railHeight,.16,railHeight-.58},DetailLayer);
                }
            }
            if (plan.floors>1 && !s.floor) note(d,{(a+b)*.5,-4.5},name,2.4,.5,false,false,true);
            else if (s.floor) note(d,{(a+b)*.5,-z-1.9},name,2.2,.5,false,false,true);
            continue;
        }
        if (!above) solid.append()={a,-(z+storeyHeight),b-a,slabDepth};
        for (int e=0;e<2;++e) {
            int side=ends[e];
            const RoomWall &wall=walls[side];
            Point p=cut.vertical ? Point{cut.at,e ? bottom(r) : r.y} : Point{e ? right(r) : r.x,cut.at};
            double position=localPoint(r,p,side).x,thickness=wall.depth;
            wallSections(wall,position-.001,position+.001,[&](double,double,double depth) {thickness=depth;});
            double x=e ? b-thickness : a;
            auto part=[&](double low,double high) {if (high>low) solid.append()={x,-(z+high),thickness,high-low};};
            const WindowOpening &w=wall.window;
            int door=-1;
            for (int j=0;j<wall.doors.count;++j) if (position>wall.doors[j].start && position<wall.doors[j].end) door=j;
            if (door>=0) {
                bool removed=wall.doors[door].type==NoPartition;
                part(removed ? storeyHeight-slabDepth : doorHead,storeyHeight);
                if (!removed) box(d,{x,-(z+doorHead),thickness,doorHead},DetailLayer);
            } else if (w.width && position>w.start && position<w.start+w.width) {
                part(0,w.sill);
                part(w.head,storeyHeight);
                box(d,{x,-(z+w.head),thickness,w.head-w.sill},WindowLayer);
                stroke(d,{x+thickness*.5,-(z+w.head)},{x+thickness*.5,-(z+w.sill)},WindowLayer);
            } else part(0,storeyHeight);
            bool exposed=false;
            for (int j=0;j<wall.exposed.count;++j) exposed|=position>wall.exposed[j].start && position<wall.exposed[j].end;
            if (roof.form==FlatRoof && s.floor==roof.top && (exposed || wall.adjoining))
                solid.append()={e ? b-.36 : a,-(z+storeyHeight+parapet),.36,parapet};
            Records<Span,3> edge;
            if (s.floor<roof.top) lowerRoofEdge(plan,s,side,wall,edge);
            for (int j=0;j<edge.count;++j) if (position>edge[j].start && position<edge[j].end)
                solid.append()={e ? b-.36 : a,-(z+storeyHeight+roofGuard),.36,roofGuard};
        }
        int behind=(cut.seen+2)%4;
        const RoomWall &wall=walls[behind];
        auto along=[&](double t) {Point p=placed(r,t,0,behind);return cut.vertical ? p.y : p.x;};
        if (wall.window.width) {
            const WindowOpening &w=wall.window;
            double x=fmin(along(w.start),along(w.start+w.width));
            for (int j=0;j<w.panes;++j) box(d,{x+w.width*j/w.panes,-(z+w.head),w.width/w.panes,w.head-w.sill},DetailLayer);
        }
        for (int j=0;j<wall.doors.count;++j) if (wall.doors[j].type!=NoPartition) {
            double x=along(wall.doors[j].start),end=along(wall.doors[j].end);
            box(d,{fmin(x,end),-(z+doorHead),fabs(end-x),doorHead},DetailLayer);
        }
        if (s.kind!=Stairs) note(d,{(a+b)*.5,-(z+storeyHeight-1.6)},name,2.4,.5,false,false,true);
    }
    if (last<left) return;
    if (plan.plot.shape==Rectangle) for (int e=0;e<2;++e) {
        int side=cut.vertical ? (e ? FrontSide : BackSide) : e ? RightSide : LeftSide;
        YardLayout yard;
        yardLayout(plan,side,yard);
        double along=siteEdge(plan.plot,side).local(cut.vertical ? Point{cut.at,e ? end : 0} : Point{e ? end : 0,cut.at}).x;
        for (int i=0;i<yard.walls.count;++i)
            if (along>yard.walls[i].x && along<right(yard.walls[i]))
                solid.append()={e ? end-plotWallThickness : 0,-plotWallHeight,plotWallThickness,plotWallHeight};
    }
    outlineAreas(d,solid,WallLayer,WallFill);
    double ridge=0;
    if (roof.form!=FlatRoof && roof.frame.w) {
        double base=floorHeight(roof.top+1);
        auto rise=[&](double u) {
            Point p=cut.vertical ? Point{cut.at,u} : Point{u,cut.at};
            double h=onRoof(plan,roof,p) ? roofRise(roof,p) : 0;
            ridge=fmax(ridge,base+h);
            return h;
        };
        roofLine(d,left-1,last+1,base,rise,WallLayer);
        roofLine(d,left-1,last+1,base,[&](double u) {return rise(u)-.35;},DetailLayer);
    }
    for (int i=0;i<solid.count;++i) hidden.append()={solid[i],-1};
    if (mirrored) {
        mirrorDraft(d,end);
        for (int i=0;i<hidden.count;++i) hidden[i].area.x=end-right(hidden[i].area);
        double start=end-last;
        last=end-left;
        left=start;
    }
    double from=cut.seen==LeftSide || cut.seen==BackSide ? cut.at : (cut.vertical ? plan.plot.width : depth(plan.plot))-cut.at;
    facade(d,plan,cut.seen,from,hidden,roof,ridge);
    groundLine(d,fmin(0,left)-onPaper(d,3),fmax(end,last)+onPaper(d,3));
    for (int i=0;i<2;++i) {
        double x=i ? end : 0;
        stroke(d,{x,onPaper(d,3)},{x,-6},SetbackLayer);
        note(d,{x+(i ? 1 : -1)*onPaper(d,1.8),-3},"PLOT LINE",1.9,.5,false,true);
    }
    Records<double> gaps;
    gaps.append()=0;gaps.append()=left;gaps.append()=last;gaps.append()=end;
    dimensions(d,gaps,false,onPaper(d,8),onPaper(d,2.5),plan.metric);
    levelMarks(d,plan,fmin(0,left)-onPaper(d,4),fmax(end,last)+onPaper(d,3),roof,ridge);
    char title[32];
    snprintf(title,sizeof(title),"Section %c-%c",'A'+index,'A'+index);
    drawingTitle(d,title);
}

void elevationDraft(Draft &d,const Plan &plan,int side) {
    double length=side%2 ? depth(plan.plot) : plan.plot.width,ridge=0;
    RoofShape roof=roofShape(plan);
    Records<Face> faces;
    Span building=facade(d,plan,side,0,faces,roof,ridge);
    if (building.end<building.start) return;
    groundLine(d,fmin(0,building.start)-onPaper(d,2),fmax(length,building.end)+onPaper(d,2));
    levelMarks(d,plan,fmin(0,building.start)-onPaper(d,3),fmax(length,building.end)+onPaper(d,2),roof,ridge);
    char title[32];
    snprintf(title,sizeof(title),"%s elevation",sideNames[side]);
    drawingTitle(d,title);
}

static bool onSite(const Space &s) {
    return s.kind!=Garden && s.kind!=Balcony && s.kind!=Cutout && (enclosed(s) || s.floor);
}

Rect builtExtent(const Plan &plan) {
    Rect all={};
    for (int i=0;i<plan.spaces.count;++i) if (onSite(plan.spaces[i])) include(all,plan.spaces[i].bounds);
    return all;
}

void siteDraft(Draft &d,const Plan &plan) {
    const Plot &p=plan.plot;
    Point points[6];
    int count=outline(p,false,points);
    for (int i=0;i<count;++i) stroke(d,points[i],points[(i+1)%count],LandLayer);
    if (hasSetbacks(p)) {
        count=outline(p,true,points);
        for (int i=0;i<count;++i) stroke(d,points[i],points[(i+1)%count],SetbackLayer);
    }
    Records<Rect> building;
    Rect extent=builtExtent(plan);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Balcony && s.floor) {
            box(d,s.bounds,HiddenLayer);
            note(d,{midX(s.bounds),midY(s.bounds)},"BALCONY",1.9,.5,false,false,true);
        }
        if (onSite(s)) building.append()=s.bounds;
    }
    outlineAreas(d,building,WallLayer,SiteFill);
    double w=p.width,h=depth(p);
    if (extent.w) {
        Point center={midX(extent),midY(extent)};
        const Rect *largest=nullptr;
        bool covered=false;
        for (int i=0;i<building.count;++i) {
            covered|=contains(building[i],center);
            if (!largest || area(building[i])>area(*largest)) largest=&building[i];
        }
        if (!covered) center={midX(*largest),midY(*largest)};
        note(d,{center.x,center.y-onPaper(d,2)},"BUILDING",2.8,.5,true);
        char size[72];
        int roof=roofFloor(plan),above=(roof<0 ? plan.floors : roof)-1;
        if (above) snprintf(size,sizeof(size),"GROUND + %d",above);
        else snprintf(size,sizeof(size),"GROUND FLOOR ONLY");
        note(d,{center.x,center.y+onPaper(d,2)},size,2);
        double gaps[]={extent.y,w-right(extent),h-bottom(extent),extent.x};
        for (int side=0;side<4;++side) {
            if (gaps[side]<mm(50)) continue;
            Records<double> ends;
            double edge=side==BackSide || side==LeftSide ? 0 : side==FrontSide ? h : w,line=wallLine(extent,side);
            ends.append()=edge;ends.append()=line;
            double middle=side%2 ? extent.y+extent.h*.72 : extent.x+extent.w*.72;
            dimensions(d,ends,side%2==0,middle,middle,plan.metric);
        }
    }
    for (int side=0;side<4;++side) {
        double direction=side==BackSide || side==LeftSide ? -1 : 1,edge=side==BackSide || side==LeftSide ? 0 : side==FrontSide ? h : w;
        double length=side%2 ? h : w;
        auto at=[&](double along,double out) {return side%2 ? Point{edge+direction*out,along} : Point{along,edge+direction*out};};
        char text[72]="";
        double reach=onPaper(d,9);
        if (p.sides[side]==Road) {
            char width[36];
            siteLength(width,sizeof(width),p.surroundings[side].roadWidth);
            snprintf(text,sizeof(text),"%s   %s WIDE",side==p.mainRoad ? "MAIN ROAD" : "ROAD",width);
            double depth=fmin(p.surroundings[side].roadWidth,onPaper(d,14));
            stroke(d,at(-onPaper(d,6),onPaper(d,1)),at(length+onPaper(d,6),onPaper(d,1)),DetailLayer);
            stroke(d,at(-onPaper(d,6),depth+onPaper(d,1)),at(length+onPaper(d,6),depth+onPaper(d,1)),DetailLayer);
            stroke(d,at(-onPaper(d,6),depth*.5+onPaper(d,1)),at(length*.5-onPaper(d,26),depth*.5+onPaper(d,1)),HiddenLayer);
            stroke(d,at(length*.5+onPaper(d,26),depth*.5+onPaper(d,1)),at(length+onPaper(d,6),depth*.5+onPaper(d,1)),HiddenLayer);
            note(d,at(length*.5,depth*.5+onPaper(d,1)),text,2.8,.5,true,side%2);
            reach=depth+onPaper(d,8);
        } else {
            const Boundary &b=p.surroundings[side];
            const char *kind=p.sides[side]==Neighbour ? "NEIGHBOURING HOUSE" : p.sides[side]==Trees ? "TREES" : layoutBoundary(p,side) ? "LAYOUT BOUNDARY" : "ADJOINING LAND";
            if (b.plotNumber) snprintf(text,sizeof(text),"PLOT %d",b.plotNumber);
            else snprintf(text,sizeof(text),"%s",kind);
            note(d,at(length*.5,onPaper(d,3)),text,2.4,.5,false,side%2);
        }
        if (side!=BackSide && side!=LeftSide) continue;
        Records<double> whole;
        whole.append()=0;whole.append()=length;
        dimensions(d,whole,side%2,edge+direction*reach,edge+direction*onPaper(d,1),plan.metric);
    }
    for (int side=0;side<4;++side) {
        YardLayout yard;
        yardLayout(plan,side,yard);
        SiteEdge line=siteEdge(p,side);
        for (int i=0;i<yard.walls.count;++i) {
            Rect r=yard.walls[i];
            Point corners[]={line.at(r.x,r.y),line.at(right(r),r.y),line.at(right(r),bottom(r)),line.at(r.x,bottom(r))};
            solidArea(d,corners[0],corners[1],corners[2],corners[3],WallFill);
            for (int j=0;j<4;++j) stroke(d,corners[j],corners[(j+1)%4],OutlineLayer);
        }
        if (p.surroundings[side].fence!=EntryGate) continue;
        for (int i=0;i<yard.gates.count;++i) {
            Rect r=yard.gates[i];
            double leaf=r.w*.5;
            for (int end=0;end<2;++end) {
                Point hinge=line.at(end ? right(r) : r.x,bottom(r)),open=line.at(end ? right(r) : r.x,bottom(r)+leaf),shut=line.at(r.x+leaf,bottom(r));
                stroke(d,hinge,open,DoorLayer);
                if (end) arc(d,hinge,shut,open,DetailLayer);
                else arc(d,hinge,open,shut,DetailLayer);
            }
            char width[36],text[48];
            siteLength(width,sizeof(width),r.w);
            snprintf(text,sizeof(text),"GATE %s",width);
            note(d,line.at(r.x+leaf,bottom(r)+onPaper(d,2.4)),text,1.9,.5,false,side%2,true);
        }
    }
    drawingTitle(d,"Site plan");
}
