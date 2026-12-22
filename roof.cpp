#include "planner.h"
#include "fittings.h"

constexpr int rooftopCount=4;
static constexpr Article rooftop[rooftopCount]={WaterTank,TankTower,SolarPanels,SolarHeater};
static constexpr double panelWidth=mm(1140);
static constexpr double panelKilowatts=.54;

static int panelCount(ItemSize size) {
    return (int)fmax(1,round(size.width/panelWidth));
}

static Space *roofRoom() {
    int index=app.roof.item ? findSpace(app.plan,app.roof.room) : -1;
    if (index<0 || app.plan.spaces[index].kind!=Terrace || app.plan.spaces[index].floor!=app.level) return nullptr;
    return &app.plan.spaces[index];
}

bool roofShown() {
    return app.level>0 && app.level==roofFloor(app.plan);
}

static Point localSize(const Space &room) {
    return roomTurn(room)%2 ? Point{room.bounds.h,room.bounds.w} : Point{room.bounds.w,room.bounds.h};
}

static bool selectedPiece(Fitting &piece,Rect &bounds) {
    const Space *room=roofShown() ? roofRoom() : nullptr;
    if (!room) return false;
    Fittings set=roomFittings(app.plan,*room);
    if (app.roof.item>set.count) return false;
    piece=set.pieces[app.roof.item-1];
    bounds=turnBounds(room->bounds,piece.bounds,roomTurn(*room));
    return true;
}

bool roofPieceSelected() {
    Fitting piece;
    Rect bounds;
    return selectedPiece(piece,bounds);
}

static bool pieceAt(Point p,int &room,int &item) {
    Point point=world(p,app.view);
    for (int i=0;i<app.plan.spaces.count;++i) {
        const Space &s=app.plan.spaces[i];
        if (s.floor!=app.level || s.kind!=Terrace || !contains(s.bounds,point)) continue;
        Fittings set=roomFittings(app.plan,s);
        Point local=localPoint(s.bounds,point,roomTurn(s));
        for (int j=set.count-1;j>=0;--j) {
            if (!contains(set.pieces[j].bounds,local)) continue;
            room=s.id;item=j+1;
            return true;
        }
    }
    return false;
}

static int southTurn() {
    const SunStudy &sun=app.plan.plot.sun;
    bool southern=sun.latitude<0 && !app.plan.plot.place;
    double angle=(southern ? 0 : pi)+sun.north*pi/180;
    double x=sin(angle),y=-cos(angle);
    return fabs(x)>fabs(y) ? (x<0 ? 1 : 3) : y<0 ? 2 : 0;
}

struct RoofSpot {
    int room=-1;
    Rect bounds={};
    double score=1e30;
};

static RoofSpot freeSpot(Rect size,double margin,double door,int edge) {
    const Plan &plan=app.plan;
    Rect roof={},stairs={};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=app.level) continue;
        if (s.kind==Stairs) stairs=s.bounds;
        if (s.kind!=Terrace) continue;
        if (!roof.w) roof=s.bounds;
        else {
            double x=fmin(roof.x,s.bounds.x),y=fmin(roof.y,s.bounds.y);
            roof={x,y,fmax(right(roof),right(s.bounds))-x,fmax(bottom(roof),bottom(s.bounds))-y};
        }
    }
    Point corner={midX(stairs)<midX(roof) ? right(roof) : roof.x,midY(stairs)<midY(roof) ? bottom(roof) : roof.y};
    if (edge%2) corner.x=edge==1 ? roof.x : right(roof);
    else corner.y=edge ? roof.y : bottom(roof);
    Rect landing=stairs.w ? inset(stairs,-door) : Rect{};
    RoofSpot best;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=app.level || s.kind!=Terrace) continue;
        Fittings set=roomFittings(plan,s);
        if (set.count>=pieceLimit) continue;
        int turn=roomTurn(s);
        Rect clear=inset(turnBounds(s.bounds,set.clear,turn),margin*.5);
        constexpr double step=.5;
        int columns=(int)floor((clear.w-size.w)/step+epsilon),rows=(int)floor((clear.h-size.h)/step+epsilon);
        if (clear.w<size.w-epsilon || clear.h<size.h-epsilon) continue;
        for (int row=0;row<=rows;++row) for (int column=0;column<=columns;++column) {
            Rect r={corner.x>midX(roof) ? right(clear)-size.w-column*step : clear.x+column*step,
                    corner.y>midY(roof) ? bottom(clear)-size.h-row*step : clear.y+row*step,size.w,size.h};
            double score=hypot(midX(r)-corner.x,midY(r)-corner.y);
            if (score>=best.score || overlaps(r,landing)) continue;
            bool open=true;
            for (int j=0;j<set.count && open;++j)
                open=!overlaps(inset(r,-margin),turnBounds(s.bounds,set.pieces[j].bounds,turn));
            if (open) best={i,r,score};
        }
    }
    return best;
}

static bool placeItem(Article article,ItemSize size,int turn,int colour) {
    Rect footprint=turn%2 ? Rect{0,0,size.depth,size.width} : Rect{0,0,size.width,size.depth};
    int edge=(southTurn()+(article>=SolarPanels ? 0 : 2))%4;
    RoofSpot spot=freeSpot(footprint,1.5,3,edge);
    if (spot.room<0) spot=freeSpot(footprint,.1,2.4,edge);
    if (spot.room<0) return false;
    Space &room=app.plan.spaces[spot.room];
    Fittings set=roomFittings(app.plan,room);
    int prior=roomTurn(room);
    Point span=localSize(room);
    Point center=localPoint(room.bounds,{midX(spot.bounds),midY(spot.bounds)},prior);
    if (!placeFurniture(set,set.count,article,(turn-prior+4)%4,center,span.x,span.y,true,nullptr,size)) return false;
    set.pieces[set.count-1].colour=(Palette)colour;
    room.turns=prior;
    storeFurniture(room.decor,set,span.x,span.y);
    app.roof.room=room.id;
    app.roof.item=set.count;
    return true;
}

static void noRoofSpace(Article article) {
    char text[120];
    snprintf(text,sizeof(text),"No free space on the roof for a %s. Move or remove something first.",
             article==SolarPanels ? "row of solar panels" : article==SolarHeater ? "solar water heater" : "water tank");
    notify(text,true);
}

static bool changePiece(Action action,int value) {
    Space *room=roofRoom();
    if (!room) return false;
    Fittings set=roomFittings(app.plan,*room);
    int index=app.roof.item-1;
    if (index>=set.count) return false;
    Fitting piece=set.pieces[index];
    Point span=localSize(*room);
    int turn=roomTurn(*room);
    if (action==CopyRoofItem) {
        if (placeItem(piece.article,itemSize(piece),(turn+piece.turn)%4,piece.colour)) return true;
        noRoofSpace(piece.article);
        return false;
    }
    if (action==RemoveRoofItem) {
        for (int i=index+1;i<set.count;++i) set.pieces[i-1]=set.pieces[i];
        --set.count;
        app.roof.item=0;
    } else {
        ItemSize size=itemSize(piece);
        if (action==ResizeRoofItem) {
            int count=panelCount(size)+value;
            SizeLimits range=sizeLimits(SolarPanels);
            size.width=count*panelWidth;
            if (size.width<range.minimum.width-epsilon || size.width>range.maximum.width+epsilon) return false;
        }
        int facing=action==TurnRoofItem ? (piece.turn+1)%4 : piece.turn;
        if (!placeFurniture(set,index,piece.article,facing,{midX(piece.bounds),midY(piece.bounds)},span.x,span.y,true,nullptr,size)) {
            notify("No free space for that here. Move it first.",true);
            return false;
        }
    }
    room->turns=turn;
    storeFurniture(room->decor,set,span.x,span.y);
    return true;
}

static Space *roofStairs() {
    for (int i=0;i<app.plan.spaces.count;++i)
        if (app.plan.spaces[i].floor==app.level && app.plan.spaces[i].kind==Stairs) return &app.plan.spaces[i];
    return nullptr;
}

bool editRoof(Action action,int value) {
    if (!roofShown()) return false;
    if (action==PlaceRoofItem) {
        Article article=(Article)value;
        if (article<WaterTank || article>SolarHeater) return false;
        app.selected=0;
        ItemSize size=standardSize(article);
        int turn=article>=SolarPanels ? southTurn() : 0;
        if (placeItem(article,size,turn,paletteCount)) return true;
        while (article==SolarPanels && panelCount(size)>1) {
            size.width-=panelWidth;
            if (placeItem(article,size,turn,paletteCount)) return true;
        }
        noRoofSpace(article);
        return false;
    }
    if (action==CoverStairs) {
        Space *stairs=roofStairs();
        if (!stairs) return false;
        stairs->wallFree=!stairs->wallFree;
        return true;
    }
    return changePiece(action,value);
}

bool pressRoofItem(Point p) {
    if (!roofShown() || !app.furniture) return false;
    int room=0,item=0;
    bool found=pieceAt(p,room,item);
    app.roof.room=room;
    app.roof.item=item;
    if (!found) return false;
    app.roof.heldRoom=room;
    app.roof.heldItem=item;
    return true;
}

void dragRoofItem(Point travel) {
    app.plan=app.before;
    app.roof.room=app.roof.heldRoom;
    app.roof.item=app.roof.heldItem;
    app.blocked=false;
    Fitting piece;
    Rect start;
    if (!selectedPiece(piece,start)) return;
    Space *source=roofRoom();
    Point center={midX(start)+travel.x/app.view.scale,midY(start)+travel.y/app.view.scale};
    Space *target=source;
    for (int i=0;i<app.plan.spaces.count;++i) {
        Space &s=app.plan.spaces[i];
        if (s.floor==app.level && s.kind==Terrace && contains(s.bounds,center)) {target=&s;break;}
    }
    Fittings set=roomFittings(app.plan,*target);
    int turn=roomTurn(*target);
    Point span=localSize(*target);
    int index=target==source ? app.roof.item-1 : set.count;
    int facing=(roomTurn(*source)+piece.turn-turn+4)%4;
    app.blocked=!placeFurniture(set,index,piece.article,facing,localPoint(target->bounds,center,turn),span.x,span.y,true,nullptr,itemSize(piece));
    if (app.blocked) {
        snprintf(app.refusal,sizeof(app.refusal),"%s has no free space there.",articleName(piece.article));
        return;
    }
    set.pieces[index].colour=piece.colour;
    if (target!=source) {
        Fittings rest=roomFittings(app.plan,*source);
        for (int i=app.roof.item;i<rest.count;++i) rest.pieces[i-1]=rest.pieces[i];
        --rest.count;
        Point size=localSize(*source);
        source->turns=roomTurn(*source);
        storeFurniture(source->decor,rest,size.x,size.y);
        app.roof.room=target->id;
        app.roof.item=index+1;
    }
    target->turns=turn;
    storeFurniture(target->decor,set,span.x,span.y);
}

void drawRoofSelection() {
    if (!roofShown() || !app.furniture || app.exporting || app.menu) return;
    Fitting piece;
    Rect bounds;
    if (app.drag==NoDrag && contains(app.view.canvas,app.mouse) && !hit(app.mouse).action) {
        int room=0,item=0;
        if (pieceAt(app.mouse,room,item)) {
            const Space &s=app.plan.spaces[findSpace(app.plan,room)];
            Fittings set=roomFittings(app.plan,s);
            border(screenRect(turnBounds(s.bounds,set.pieces[item-1].bounds,roomTurn(s))),pine,2,3);
        }
    }
    if (selectedPiece(piece,bounds)) border(inset(screenRect(bounds),-2),pine,3,4);
}

static void itemPicture(Rect r,Article article,ItemSize size) {
    double scale=fmin(r.w/size.width,r.h/size.depth);
    cairo_save(pen);
    cairo_translate(pen,midX(r)-size.width*scale*.5,midY(r)-size.depth*scale*.5);
    cairo_scale(pen,scale,scale);
    productPlan(article,materials[0],size);
    cairo_restore(pen);
}

static void solarText(char *text,int size,int panels) {
    snprintf(text,size,"%d %s · about %.1f kW",panels,panels==1 ? "panel" : "panels",panels*panelKilowatts);
}

void roofTiles(Rect r,int columns,double gap) {
    static const char *names[]={"Water tank","Water tower","Solar panels","Solar heater"};
    static const char *sizes[]={"1,000 L","1,000 L, raised","3 in a row","200 L hot water"};
    int counts[rooftopCount]={};
    for (int i=0;i<app.plan.spaces.count;++i) {
        const Space &s=app.plan.spaces[i];
        if (s.floor!=app.level || s.kind!=Terrace) continue;
        Fittings set=roomFittings(app.plan,s);
        for (int j=0;j<set.count;++j)
            if (set.pieces[j].article>=WaterTank) ++counts[set.pieces[j].article-WaterTank];
    }
    int rows=rooftopCount/columns;
    double w=(r.w+gap)/columns-gap,h=(r.h+gap)/rows-gap;
    for (int i=0;i<rooftopCount;++i) {
        Rect tile={r.x+i%columns*(w+gap),r.y+i/columns*(h+gap),w,h};
        bool over=contains(tile,app.mouse);
        bool detail=h>105;
        fill(tile,over ? mint : paper,5);
        border(tile,over ? pine : edge,over ? 1.8 : 1.2,5);
        itemPicture({tile.x+6,tile.y+7,w-12,h-(detail ? 49 : 32)},rooftop[i],standardSize(rooftop[i]));
        label(names[i],midX(tile),bottom(tile)-(detail ? 29 : 13),w<90 ? 11 : 13,over ? pine : ink,true,.5,w-4);
        if (detail) label(sizes[i],midX(tile),bottom(tile)-12,12,muted,false,.5,w-6);
        if (counts[i]) {
            char amount[8];
            snprintf(amount,sizeof(amount),"%d",counts[i]);
            circle(right(tile)-13,tile.y+13,9,pine);
            label(amount,right(tile)-13,tile.y+13,12,paper,true,.5);
        }
        target(tile,PlaceRoofItem,rooftop[i],"Click to add it, then drag it into place");
    }
}

double roofItemControls(double x,double y,double w,double height) {
    Fitting piece;
    Rect bounds;
    if (!selectedPiece(piece,bounds)) return y;
    bool solar=piece.article==SolarPanels;
    ItemSize size=itemSize(piece);
    char text[80],width[24],depth[24];
    if (solar) solarText(text,sizeof(text),panelCount(size));
    else {
        shortDistance(width,sizeof(width),size.width,app.plan.metric);
        shortDistance(depth,sizeof(depth),size.depth,app.plan.metric);
        snprintf(text,sizeof(text),"%s × %s",width,depth);
    }
    double side=solar ? 82 : 0;
    label(articleName(piece.article),x,y+9,15,ink,true,0,w-side);
    label(text,x,y+28,13,muted,false,0,w-side);
    if (solar) {
        button({x+w-78,y,37,36},ResizeRoofItem,-1,MinusIcon,nullptr,false,false,true,"One panel less");
        button({x+w-37,y,37,36},ResizeRoofItem,1,AddIcon,nullptr,false,false,true,"One panel more");
    }
    y+=43;
    double third=(w-12)/3;
    button({x,y,third,height},TurnRoofItem,0,NoIcon,"Turn",false,false,true);
    button({x+third+6,y,third,height},CopyRoofItem,0,NoIcon,"Copy",false,false,true);
    button({x+2*(third+6),y,third,height},RemoveRoofItem,0,NoIcon,"Remove",false,false,true);
    return y+height;
}

bool roofStairsCovered() {
    const Space *stairs=roofShown() ? roofStairs() : nullptr;
    return stairs && !stairs->wallFree;
}

int largestTerrace() {
    int largest=-1;
    for (int i=0;i<app.plan.spaces.count;++i) {
        const Space &s=app.plan.spaces[i];
        if (s.floor==app.level && s.kind==Terrace && (largest<0 || area(s.bounds)>area(app.plan.spaces[largest].bounds))) largest=i;
    }
    return largest<0 ? 0 : app.plan.spaces[largest].id;
}
