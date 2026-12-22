#include "desktop_input.h"

PointerShape pointerShape() {
    if (app.menu==ViewDrawings) return hit(app.mouse).action ? LinkPointer : app.drag==Pan && app.moved ? MovePointer : contains(app.view.canvas,app.mouse) ? CrossPointer : DefaultPointer;
    if (app.walk.active) {
        if (app.walk.turning) return MovePointer;
        if (hit(app.mouse).action || (app.walk.map && contains(app.walk.mapBounds,app.mouse))) return LinkPointer;
        return CrossPointer;
    }
    auto openingCursor=[]() {
        bool vertical=app.room.flat ? app.room.windowSide%2!=0 : fabs(app.opening.axis.y)>fabs(app.opening.axis.x);
        return vertical ? VerticalResize : HorizontalResize;
    };
    if (app.drag==MoveOpening && app.opening.edge) return openingCursor();
    if (app.drag==PullWall) return MovePointer;
    if (app.drag==MoveFurniture && app.handle) return app.handle==1 || app.handle==4 ? FallingResize : RisingResize;
    if (app.drag==TurnNorth || app.drag==ScalePerson) return CrossPointer;
    if (app.drag==Pan || app.drag==Move || app.drag==MoveRoofItem || app.drag==Orbit || app.drag==PickOnLand || app.drag==MoveRoad || app.drag==MoveDoor || app.drag==MoveFurniture || app.drag==MoveOpening) return MovePointer;
    if (app.drag==PlotDepth) return VerticalResize;
    if (app.drag==PlotWidth) return HorizontalResize;
    if (app.drag==SetGap) return app.handle==Left || app.handle==Right ? HorizontalResize : VerticalResize;
    Target t=hit(app.mouse);
    if (app.drag==MoveBend || (t.action==EditField && t.value==BendOffset && contains(app.view.canvas,app.mouse)))
        return app.siteSide%2 ? VerticalResize : HorizontalResize;
    if (t.action==SelectEdge && t.value>=Front && t.value<=Right && app.menu==HouseIdeas && contains(app.view.canvas,app.mouse))
        return t.value==Left || t.value==Right ? HorizontalResize : VerticalResize;
    if (t.action==EditField) return TextPointer;
    if (t.action==OpeningHandle) return openingCursor();
    if (t.action==ItemHandle) return t.value==1 || t.value==4 ? FallingResize : RisingResize;
    if (t.action==DoorHandle && app.wall.start.x==app.wall.end.x) return VerticalResize;
    if (t.action==DoorHandle || t.action==AdjustProportions || app.drag==Proportions) return HorizontalResize;
    if (t.action) return LinkPointer;
    if (app.ruler.active) return app.ruler.pan ? MovePointer : CrossPointer;
    if (app.menu==CheckPlan && contains(app.view.canvas,app.mouse) && spaceAt(app.mouse)) return LinkPointer;
    if (app.model && app.grip.edge) return app.grip.travel==UpWall ? VerticalResize : HorizontalResize;
    if (app.model && app.grip.room) return MovePointer;
    if (app.model && contains(app.view.canvas,app.mouse) && (!app.menu || app.menu==HouseIdeas))
        return modelSpace(app.mouse) || modelOpening(app.mouse).room ? LinkPointer : MovePointer;
    if (app.menu==HouseIdeas && app.ideaValid && contains(app.view.canvas,app.mouse)) {
        Wall wall=wallAt(app.mouse);
        if (wall.first) return wall.edge<4 ? HorizontalResize : VerticalResize;
        if (app.drag==Resize) return app.handle<4 ? HorizontalResize : VerticalResize;
        if (app.ideaSwap) return CrossPointer;
        if (spaceAt(app.mouse) || yardSide(app.mouse)>=0) return LinkPointer;
    }
    if (app.menu || app.confirmation || !contains(app.view.canvas,app.mouse)) return DefaultPointer;
    if (app.hand) return MovePointer;
    if (app.placing!=kindCount || app.linkSource || app.swapSource) return CrossPointer;
    Wall wall=wallAt(app.mouse);
    if (wall.first) return wall.second && !app.sharedWalls ? LinkPointer : wall.edge<4 ? HorizontalResize : VerticalResize;
    int index=findSpace(app.plan,app.selected);
    if (index>=0) {
        int handle=app.drag==Resize ? app.handle : resizeHandle(screenRect(app.plan.spaces[index].bounds),app.mouse);
        if (handle==1 || handle==2) return HorizontalResize;
        if (handle==4 || handle==8) return VerticalResize;
        if (handle==5 || handle==10) return FallingResize;
        if (handle==6 || handle==9) return RisingResize;
    }
    if (yardSide(app.mouse)>=0) return LinkPointer;
    if (app.step!=Rooms) {
        int edge=landHandle(app.mouse);
        if (edge==Left || edge==Right) return HorizontalResize;
        if (edge==Front || edge==Back) return VerticalResize;
        if (edge==CutWidth) return MovePointer;
        if (onPlot(app.plan.plot,world(app.mouse,app.view),false)) return LinkPointer;
    }
    return DefaultPointer;
}

void keyPress(int code,bool command,bool shift,bool repeat) {
    if (command && code=='s') {
        if (!repeat) saveVersion();
        return;
    }
    if (app.ruler.active) {
        if (code==EscapeKey || code==EnterKey) execute(CloseMeasure);
        if (code=='r') execute(MeasureDistance);
        if (code=='f' || code=='0') execute(Fit);
        if (code==' ') execute(HandTool);
        return;
    }
    if (app.floorPicker) {
        if (code==EscapeKey) execute(CloseFloors);
        if (code==PageUpKey || code==PageDownKey) execute(FloorPage,app.floorPage+(code==PageUpKey ? 1 : -1));
        return;
    }
    if (app.menu==PlanDetails) {
        if (code==EscapeKey) execute(Cancel);
        if (code==PageUpKey || code==PageDownKey) execute(DetailsFloor,app.detailsFloor+(code==PageUpKey ? 1 : -1));
        return;
    }
    if (app.menu==ViewDrawings) {
        if (code==EscapeKey) execute(Cancel);
        if (code==LeftKey || code==PageUpKey) execute(ShowSheet,app.sheets.page-1);
        if (code==RightKey || code==PageDownKey) execute(ShowSheet,app.sheets.page+1);
        if (code=='=' || code=='+') execute(ZoomIn);
        if (code=='-') execute(ZoomOut);
        if (code=='f' || code=='0') execute(Fit);
        return;
    }
    if (code=='p' && !repeat && !app.field && (app.walk.active || (app.room.id && !app.room.flat))) {
        execute(SaveView);
        return;
    }
    if (app.walk.active) {
        if (repeat) return;
        if (code==EscapeKey) execute(ExitWalk);
        if (code=='i') execute(EditWalkRoom);
        if (code=='m') execute(WalkMap);
        if (code=='v') execute(WalkCamera);
        if (code=='r') execute(WalkStart);
        if (code==EnterKey) execute(CrossDoor);
        if (code==PageUpKey || code=='e') execute(TakeStairs,1);
        if (code==PageDownKey || code=='q') execute(TakeStairs,-1);
        return;
    }
    if (!app.field && (code==BackspaceKey || code==DeleteKey)) {
        if (repeat) return;
        if (app.wall.first) {
            if (app.drag==NoDrag && linked(walkPlan(),app.wall.first,app.wall.second)) execute(ToggleDoor);
            return;
        }
    }
    if (app.room.id && !app.field) {
        if (code==EscapeKey) execute(Cancel);
        if (code==EnterKey) execute(LeaveRoom);
        if (code=='i') execute(RoomInside);
        if (code=='m') execute(app.room.flat ? RoomModel : RoomPlan);
        if (code=='w') execute(EnterWalk);
        if (code=='r') execute(app.room.item ? TurnFurniture : Rotate);
        if (code==DeleteKey || code==BackspaceKey) {
            if (app.room.entrance) execute(RemoveEntrance);
            else if (app.room.windowSide>=0) execute(ChooseWindow,SolidWall);
            else if (app.room.item) execute(RemoveFurniture);
        }
        if (code=='f' || code=='0') execute(Fit);
        if (command && code=='z') execute(shift ? Redo : Undo);
        if (command && code=='y') execute(Redo);
        if (code==LeftKey || code==RightKey) execute(TurnModel,code==LeftKey ? -1 : 1);
        return;
    }
    if (app.menu==BrowsePlaces && code==EnterKey) {
        const Locality *match;
        if (app.input[0] && app.field && searchPlaces(app.input,&match,1)) execute(SelectPlace,match->code);
        return;
    }
    if (code==EscapeKey) {
        if (app.menu==BrowsePlaces) {cancelEdit();return;}
        if (app.northOpen || app.drag==TurnNorth) {
            app.field=NoField;app.northOpen=false;
            if (app.drag==TurnNorth) app.drag=NoDrag;
            app.dirty=true;
            return;
        }
        if (app.drag==SetGap || app.drag==MoveRoad || app.drag==MoveBend || app.drag==MoveDoor || app.drag==MoveOpening || app.drag==PullWall) cancelEdit();
        else if (app.field) {app.field=NoField;app.dirty=true;}
        else if (app.sitePanel) execute(EditRoads);
        else if (app.menu==ComparePlan) execute(BrowsePlans);
        else if (app.menu==HouseIdeas && app.floorOptions) execute(FloorOptions);
        else if (app.model && (!app.menu || app.menu==HouseIdeas) && app.drag==NoDrag) execute(ShowPlan);
        else if (app.menu==HouseIdeas && (app.replacing || app.dividing || app.addingRoom || app.wall.first || app.activeEdge)) execute(Dismiss);
        else if (app.menu==HouseIdeas && app.trialLand) execute(EditTrialLand,0);
        else if (app.menu==HouseIdeas && app.drag==NoDrag && app.ideaSelected) execute(CloseSelection);
        else cancelEdit();
        return;
    }
    if (app.model && code=='i' && !command && !app.field && app.drag==NoDrag &&
        (!app.menu || app.menu==HouseIdeas) && walkPlan().spaces.count) {
        execute(BrowseFloors,ChooseInterior);
        return;
    }
    if (app.menu==HouseIdeas && !app.field && app.drag==NoDrag) {
        if (command && code=='z') execute(shift ? Redo : Undo);
        else if (command && code=='y') execute(Redo);
        else if (code=='m' && app.ideaValid) execute(app.model ? ShowPlan : ShowModel);
        else if ((code==BackspaceKey || code==DeleteKey) && app.ideaSelected && !command) execute(Remove);
        else if (code=='r' && app.ideaSelected && !command) execute(Rotate);
        else if (code=='f' || code=='0') execute(Fit);
        else if (code=='=' || code=='+') execute(ZoomIn);
        else if (code=='-') execute(ZoomOut);
        return;
    }
    if (app.menu==CheckPlan && command && code=='z') execute(shift ? Redo : Undo);
    if (app.menu && !app.field) return;
    if (app.confirmation) {
        if (code==EnterKey) execute(Confirm);
        return;
    }
    if (app.field) {
        if (code==EnterKey || code==TabKey) finishField();
        else if (code==BackspaceKey || code==DeleteKey) {
            size_t n=app.replace ? 0 : strlen(app.input);
            if (n) {
                --n;
                while (n && (app.input[n]&0xc0)==0x80) --n;
            }
            app.input[n]=0;
            app.replace=false;
        } else if (command && code=='a') app.replace=true;
        app.dirty=true;
        return;
    }
    if (app.drag!=NoDrag) return;
    if (code=='m' && !command && app.step==Rooms) {execute(app.model ? ShowPlan : ShowModel);return;}
    if (app.model && !command) {
        if (code==LeftKey || code==RightKey) execute(TurnModel,code==LeftKey ? -1 : 1);
        if (code=='f' || code=='0') execute(Fit);
        if (code=='=' || code=='+') execute(ZoomIn);
        if (code=='-') execute(ZoomOut);
        return;
    }
    if (command && code=='z') execute(shift ? Redo : Undo);
    else if (command && code=='y') execute(Redo);
    else if (command && code=='o') execute(OpenPlan);
    else if (code==BackspaceKey || code==DeleteKey) execute(roofPieceSelected() ? RemoveRoofItem : Remove);
    else if (code=='r') execute(roofPieceSelected() ? TurnRoofItem : Rotate);
    else if (code=='f' || code=='0') execute(Fit);
    else if (code=='=' || code=='+') execute(ZoomIn);
    else if (code=='-') execute(ZoomOut);
    else if (code=='h') execute(HandTool);
    else if (code=='v') execute(SelectTool);
    else if (code=='a') execute(SpacesTab);
    else if (code=='p') execute(PlotTab);
}

void scrollView(Point p,double amount) {
    if (app.walk.active) {
        if (app.walk.follow) {
            app.walk.zoom=limit(app.walk.zoom*exp(amount*.09),.38,1.72);
            app.dirty=true;
            return;
        }
        advanceWalk(fmin(.18,fabs(amount)*.05),amount>0 ? 1 : -1,0,0);
        return;
    }
    if (app.menu==ViewDrawings) {
        if (contains(app.view.canvas,p)) zoomAt(p,exp(amount*.09));
        else app.sheets.scroll-=amount;
        app.dirty=true;
        return;
    }
    if (app.menu==BrowsePlaces) {app.placeTop-=amount;app.dirty=true;return;}
    if (app.drag!=NoDrag || (app.menu && !(app.menu==HouseIdeas && app.ideaValid)) || app.confirmation) return;
    if (contains(app.view.canvas,p)) zoomAt(p,exp(amount*.09));
    else if (p.x<app.view.canvas.x && !app.menu && !app.model) {
        app.floorSample={};app.hoverSince=0;
        app.scroll=limit(app.scroll-amount*38,0,app.panelScrollLimit);
        app.dirty=true;
    }
}

static int hoverTimeout() {
    static unsigned long long lastHover;
    unsigned long long time=now();
    if (roomsMoving() || floorPictureFading() || exteriorPicturesWaiting()) app.dirty=true;
    if (app.messageUntil && time>=app.messageUntil) {app.messageUntil=0;app.dirty=true;}
    int delay=app.messageUntil ? (int)(app.messageUntil-time) : -1;
    if (roomsMoving()) return 1;
    if (floorPictureFading() || exteriorPicturesWaiting()) return 8;
    if (!app.hoverSince) return delay;
    int elapsed=(int)(time-app.hoverSince);
    if (app.hoverSince!=lastHover && elapsed>=450) {
        lastHover=app.hoverSince;
        previewFloorEdit();
        if (hit(app.mouse).tip) app.dirty=true;
    }
    if (app.hoverSince==lastHover) return delay;
    int hoverDelay=450-elapsed;
    return delay<0 || hoverDelay<delay ? hoverDelay : delay;
}

int updateHover() {
    int delay=hoverTimeout();
    bool waiting=floorPictureWaiting();
    return (tracing() || waiting) && (delay<0 || delay>40) ? 40 : delay;
}
