#include "planner.h"
#include "fittings.h"

static Collection usualCollection(Kind kind) {
    switch (kind) {
        case Bedroom: return Sleeping;
        case Dining: return DiningRoom;
        case Office: return Work;
        case Gym: return Fitness;
        case Utility: return Appliances;
        case Garden: return Plants;
        case Balcony: case Terrace: return Patio;
        case Parking: return Vehicles;
        default: return Seating;
    }
}

static Space *editingSpace() {
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    int index=findSpace(plan,app.room.id);
    return index>=0 ? &plan.spaces[index] : nullptr;
}

void checkClearance() {
    Space *room=editingSpace();
    if (!room) return;
    app.room.obstruction=blockingPiece(walkPlan(),*room,app.room.obstructedDoor);
}

static void noSpace(Article item) {
    char text[132];
    const Plan &plan=walkPlan();
    const Product &p=product(item);
    snprintf(text,sizeof(text),"No space for %s  ·  %.2f × %.2f %s",p.name,p.width*unit(plan),p.depth*unit(plan),lengthUnit());
    notify(text,true);
}

bool resizeItem(Field field,double length,int step) {
    Space *room=editingSpace();
    if (!room || !movableRoom(room->kind)) return false;
    int index=app.room.item-1;
    Fittings set=roomFittings(walkPlan(),*room);
    if (index<0 || index>=set.count) return false;
    const Fitting &piece=set.pieces[index];
    SizeLimits bounds=sizeLimits(piece.article);
    if (!bounds.maximum.width) return false;
    ItemSize original=itemSize(piece);
    ItemSize size=original;
    if (field==NoField) size=standardSize(piece.article);
    else {
        bool width=field==ItemWidth;
        double &dimension=width ? size.width : size.depth;
        double low=width ? bounds.minimum.width : bounds.minimum.depth;
        double high=width ? bounds.maximum.width : bounds.maximum.depth;
        if (step) length=limit(dimension+step*(walkPlan().metric ? mm(50) : 2./12),low,high);
        if (length<low-epsilon || length>high+epsilon) {
            char message[105];
            snprintf(message,sizeof(message),"%s must be between %.0f and %.0f mm for this model.",
                     width ? "Width" : "Depth",low*304.8,high*304.8);
            notify(message,true);
            return false;
        }
        dimension=limit(round(length*304800)/304800,low,high);
    }
    int turn=roomTurn(*room);
    double w=turn%2 ? room->bounds.h : room->bounds.w,d=turn%2 ? room->bounds.w : room->bounds.h;
    Point center={midX(piece.bounds),midY(piece.bounds)};
    if (fabs(size.width-original.width)<epsilon && fabs(size.depth-original.depth)<epsilon) return true;
    if (!placeFurniture(set,index,piece.article,piece.turn,center,w,d,true,nullptr,size)) {
        notify("That size will not fit. Move another item or try a smaller size.",true);
        return false;
    }
    Decor next=room->decor;
    storeFurniture(next,set,w,d);
    setDecor(*room,next);
    checkClearance();
    if (app.room.inside) app.room.inside=positionInRoom(*room);
    return true;
}

void editFurniture(Space &s,Action action,int value) {
    if (!movableRoom(s.kind)) return;
    RoomEditor &view=app.room;
    if (action==ShowItemSize) {view.sizing=!view.sizing;return;}
    if (action==AdjustItemSize) {
        resizeItem(value==0 ? NoField : abs(value)==1 ? ItemWidth : ItemDepth,0,value<0 ? -1 : 1);
        return;
    }
    if (action==CloseCatalogue) {view.catalogue=false;return;}
    if (action==DeselectFurniture) {view.catalogue=false;view.item=0;return;}
    if (action==SelectCollection && value>=0 && value<collectionCount) {
        view.collection=value;view.collections=false;return;
    }
    if (action==ShowCollections) {view.collections=!view.collections;return;}
    if (action==ClearFurniture) {
        Decor decor=s.decor;
        decor.count=0;decor.layout=Unfurnished;
        view.catalogue=false;view.item=0;
        setDecor(s,decor);
        return;
    }
    int turn=roomTurn(s);
    double w=turn%2 ? s.bounds.h : s.bounds.w,d=turn%2 ? s.bounds.w : s.bounds.h;
    Fittings pieces=roomFittings(walkPlan(),s);
    int index=view.item-1;
    bool selected=index>=0 && index<pieces.count;
    if (action==AddFurniture || action==SwapFurniture) {
        view.catalogue=true;
        view.swap=selected && action==SwapFurniture;
        view.collection=selected ? product(pieces.pieces[index].article).group : usualCollection(s.kind);
        view.collections=false;
        return;
    }
    if (!selected && action!=PlaceFurniture) return;
    if (action==PlaceFurniture || action==CopyFurniture || action==TurnFurniture) {
        bool replace=selected && (action==TurnFurniture || (action==PlaceFurniture && view.swap));
        if (action==PlaceFurniture && (value<SingleFrame || value>=articleCount)) return;
        if (!replace && pieces.count>=pieceLimit) {notify("This room is full. Remove a piece to add another.",true);return;}
        int next=replace ? index : pieces.count;
        Article article=action==PlaceFurniture ? (Article)value : pieces.pieces[index].article;
        Point center={w*.5,d*.5};
        int facing=0;
        if (selected) {
            const Fitting &previous=pieces.pieces[index];
            center={midX(previous.bounds),midY(previous.bounds)};
            facing=(previous.turn+(action==TurnFurniture))%4;
            if (action==CopyFurniture) center.x+=previous.bounds.w+.23;
        }
        ItemSize size=action==PlaceFurniture ? standardSize(article) : itemSize(pieces.pieces[index]);
        if (!placeFurniture(pieces,next,article,facing,center,w,d,true,nullptr,size) &&
            (action==TurnFurniture || !placeFurniture(pieces,next,article,(facing+1)%4,center,w,d,true,nullptr,size))) {
            noSpace(article);return;
        }
        if (action==CopyFurniture) pieces.pieces[next].colour=pieces.pieces[index].colour;
        view.item=next+1;
        view.catalogue=false;
    } else if (action==RemoveFurniture) {
        for (int i=index+1;i<pieces.count;++i) pieces.pieces[i-1]=pieces.pieces[i];
        --pieces.count;
        view.item=0;
    } else if (action==FinishFurniture && value>=0 && value<=paletteCount) {
        if (pieces.pieces[index].colour==value) return;
        pieces.pieces[index].colour=(Palette)value;
    } else return;
    Decor decor=s.decor;
    storeFurniture(decor,pieces,w,d);
    setDecor(s,decor);
}

static int itemAt(const Space &room,const Fittings &set,Point point) {
    if (!app.room.flat) return -modelSpace(point)-1;
    Point local=localPoint(room.bounds,world(point,app.view),roomTurn(room));
    int selected=-1;
    for (int i=set.count-1;i>=0;--i) {
        const Fitting &piece=set.pieces[i];
        if (!contains(piece.bounds,local)) continue;
        selected=i;
        if (piece.article!=WovenRug) break;
    }
    return selected;
}

void pickFixture(Point point) {
    Space *s=editingSpace();
    if (!s || (!hasFittings(s->kind) && !app.room.inside)) return;
    Fittings set=roomFittings(walkPlan(),*s);
    int index=itemAt(*s,set,point);
    if (index<0 || index>=set.count) return;
    Article fixture=set.pieces[index].article;
    if (app.room.item!=index+1) app.room.sizing=false;
    app.room.item=index+1;
    app.room.proposal=Automatic;
    app.messageUntil=0;
    if (!hasFittings(s->kind)) {
        if (app.room.category==StyleTab || app.room.category==DecorTab) app.room.category=ArrangementTab;
        return;
    }
    app.room.category=fixture==Refrigerator || fixture==ShowerBase || fixture==Drain || fixture==BathBody ? EquipmentTab :
                      fixture==Basin || fixture==KitchenUnit ? FittingTab :
                      fixture==SideUnit || fixture==IslandUnit ? SurfaceTab : ArrangementTab;
}

bool selectFurniture(Point point,int handle) {
    Space *s=editingSpace();
    if (!s || s->kind==Stairs) return false;
    RoomEditor &view=app.room;
    Fittings set=roomFittings(walkPlan(),*s);
    int selected=handle ? view.item-1 : itemAt(*s,set,point);
    if (selected<0 || selected>=set.count) return false;
    if (hasFittings(s->kind) && !movableFixture(set.pieces[selected].article)) return false;
    app.messageUntil=0;
    app.drag=MoveFurniture;app.start=point;app.handle=handle;
    if (handle) view.sizing=true;
    app.moved=app.blocked=false;
    if (view.item!=selected+1) view.sizing=false;
    view.item=selected+1;view.catalogue=false;
    if (view.category==StyleTab || view.category==DecorTab) view.category=ArrangementTab;
    view.original=s->decor;
    view.originalTurn=s->turns;
    view.center={midX(set.pieces[selected].bounds),midY(set.pieces[selected].bounds)};
    view.proposal=Automatic;
    return true;
}

static bool dragCorner(Fittings &set,int index,Point delta,int turn,double w,double d) {
    Fitting &piece=set.pieces[index];
    SizeLimits bounds=sizeLimits(piece.article);
    if (!bounds.maximum.width) return false;
    int corner=app.handle-1;
    Point end=localPoint({0,0,1,1},{double(corner%2),double(corner/2)},turn);
    bool sideways=piece.turn%2;
    double step=walkPlan().metric ? mm(10) : 1./48;
    auto resize=[&](double start,double length,double movement,double low,double high,double first,double last,bool far) {
        if (fabs(movement)*app.view.scale<1) return length;
        double room=far ? last-start : start+length-first;
        return limit(round((length+(far ? movement : -movement))/step)*step,low,fmin(room,high));
    };
    Rect box=piece.bounds;
    ItemSize low=bounds.minimum,high=bounds.maximum;
    double width=resize(box.x,box.w,delta.x,sideways ? low.depth : low.width,sideways ? high.depth : high.width,set.clear.x,right(set.clear),end.x);
    double depth=resize(box.y,box.h,delta.y,sideways ? low.width : low.depth,sideways ? high.width : high.depth,set.clear.y,bottom(set.clear),end.y);
    Rect next={end.x ? box.x : right(box)-width,end.y ? box.y : bottom(box)-depth,width,depth};
    if (!fitsFurniture(set,index,next,w,d)) return false;
    piece.bounds=next;
    return true;
}

static void refuseFurniture(const Fittings &set,int index,Point center) {
    const Fitting &piece=set.pieces[index];
    Rect moved={center.x-piece.bounds.w*.5,center.y-piece.bounds.h*.5,piece.bounds.w,piece.bounds.h};
    Rect near=moved;
    near.x=limit(moved.x,set.clear.x,right(set.clear)-moved.w);
    near.y=limit(moved.y,set.clear.y,bottom(set.clear)-moved.h);
    int other=overlappedPiece(set,index,moved);
    if (other<0) other=overlappedPiece(set,index,near);
    const char *name=articleName(piece.article);
    if (other>=0) snprintf(app.refusal,sizeof(app.refusal),"%s would hit %s%s.",name,
                           strcmp(name,articleName(set.pieces[other].article)) ? "" : "another ",articleName(set.pieces[other].article));
    else if (hypot(moved.x-near.x,moved.y-near.y)>epsilon)
        snprintf(app.refusal,sizeof(app.refusal),"%s is against the wall. It cannot go further.",name);
    else snprintf(app.refusal,sizeof(app.refusal),"%s has no clear space there.",name);
}

void dragFurniture(Point point) {
    Space *s=editingSpace();
    if (!s) return;
    RoomEditor &view=app.room;
    Point change={point.x-app.start.x,point.y-app.start.y};
    if (view.flat) change={change.x/app.view.scale,change.y/app.view.scale};
    else change=modelDistance(change);
    int turn=roomTurn(*s);
    double w=turn%2 ? s->bounds.h : s->bounds.w,d=turn%2 ? s->bounds.w : s->bounds.h;
    Point local=localPoint({},change,turn);
    if (hypot(local.x,local.y)<.01) {
        s->decor=view.original;
        s->turns=view.originalTurn;
        app.blocked=false;
        return;
    }
    Point center={view.center.x+local.x,view.center.y+local.y};
    Fittings set=roomFittings(walkPlan(),*s,&view.original);
    int i=view.item-1;
    if (i<0 || i>=set.count) return;
    const Fitting &piece=set.pieces[i];
    if (hasFittings(s->kind)) {
        Decor revised=view.original;
        if (set.restored) revised.count=0;
        app.blocked=!positionFixture(revised,set,i,center,w,d);
        if (app.blocked) refuseFurniture(set,i,center);
        else s->decor=revised;
        return;
    }
    app.blocked=app.handle ? !dragCorner(set,i,local,turn,w,d) : !placeFurniture(set,i,piece.article,piece.turn,center,w,d,false);
    if (app.blocked) {refuseFurniture(set,i,app.handle ? Point{midX(piece.bounds),midY(piece.bounds)} : center);return;}
    s->turns=turn;
    storeFurniture(s->decor,set,w,d);
}

void releaseFurniture(bool cancel) {
    RoomEditor &view=app.room;
    Space *s=editingSpace();
    app.drag=NoDrag;app.dirty=true;
    bool blocked=app.blocked;
    app.blocked=false;
    if (!s) return;
    if (!app.moved) {
        if (!cancel && hasFittings(s->kind)) pickFixture(app.start);
        return;
    }
    Decor result=s->decor;
    s->decor=view.original;
    s->turns=view.originalTurn;
    if (!cancel) {
        setDecor(*s,result);
        checkClearance();
        if (blocked) notify(app.refusal,true);
    }
}

