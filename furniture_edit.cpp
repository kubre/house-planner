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

void editFurniture(Space &s,Action action,int value) {
    if (!movableRoom(s.kind)) return;
    RoomEditor &view=app.room;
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
    Fittings pieces=fittings(s.kind,s.decor,w,d);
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
        if (!placeFurniture(pieces,next,article,facing,center,w,d,true) &&
            (action==TurnFurniture || !placeFurniture(pieces,next,article,(facing+1)%4,center,w,d,true))) {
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
    Fittings set=roomFittings(*s);
    int index=itemAt(*s,set,point);
    if (index<0 || index>=set.count) return;
    Article fixture=set.pieces[index].article;
    app.room.item=index+1;
    app.room.proposal=Automatic;
    app.messageUntil=0;
    if (!hasFittings(s->kind)) {
        if (app.room.category==StyleTab) app.room.category=ArrangementTab;
        return;
    }
    app.room.category=fixture==Refrigerator || fixture==ShowerBase || fixture==Drain || fixture==BathBody ? EquipmentTab :
                      fixture==Basin || fixture==KitchenUnit ? FittingTab :
                      fixture==SideUnit || fixture==IslandUnit ? SurfaceTab : ArrangementTab;
}

bool selectFurniture(Point point) {
    Space *s=editingSpace();
    if (!s || s->kind==Stairs) return false;
    RoomEditor &view=app.room;
    Fittings set=roomFittings(*s);
    int selected=itemAt(*s,set,point);
    if (selected<0 || selected>=set.count) return false;
    if (hasFittings(s->kind) && !movableFixture(set.pieces[selected].article)) return false;
    app.messageUntil=0;
    app.drag=MoveFurniture;app.start=point;
    app.moved=app.blocked=false;
    view.item=selected+1;view.catalogue=false;
    if (view.category==StyleTab) view.category=ArrangementTab;
    view.original=s->decor;
    view.originalTurn=s->turns;
    view.center={midX(set.pieces[selected].bounds),midY(set.pieces[selected].bounds)};
    view.proposal=Automatic;
    return true;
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
    Point center={view.center.x+local.x,view.center.y+local.y};
    Fittings set=fittings(s->kind,view.original,w,d);
    int i=view.item-1;
    if (i<0 || i>=set.count) return;
    const Fitting &piece=set.pieces[i];
    if (hasFittings(s->kind)) {
        Decor revised=view.original;
        if (set.restored) revised.count=0;
        app.blocked=!positionFixture(revised,set,i,center,w,d);
        if (!app.blocked) s->decor=revised;
        return;
    }
    app.blocked=!placeFurniture(set,i,piece.article,piece.turn,center,w,d,false);
    if (app.blocked) return;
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
        if (blocked) notify("That spot is occupied. Kept the last clear spot.",true);
    }
}

