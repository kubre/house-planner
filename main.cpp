#include "planner.h"
#include <SDL3/SDL.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static cairo_surface_t *surface;
static volatile sig_atomic_t reloadRequested, captureRequested;
static int width=1370,height=888,pixelsWide,pixelsHigh;
static bool running=true;
static SDL_Cursor *cursors[SDL_SYSTEM_CURSOR_COUNT];

static SDL_SystemCursor cursorType() {
    if (app.walk.active) {
        if (app.walk.turning) return SDL_SYSTEM_CURSOR_MOVE;
        if (hit(app.mouse).action || (app.walk.map && contains(app.walk.mapBounds,app.mouse))) return SDL_SYSTEM_CURSOR_POINTER;
        return SDL_SYSTEM_CURSOR_CROSSHAIR;
    }
    auto openingCursor=[]() {
        bool vertical=app.room.flat ? app.room.windowSide%2!=0 : fabs(app.opening.axis.y)>fabs(app.opening.axis.x);
        return vertical ? SDL_SYSTEM_CURSOR_NS_RESIZE : SDL_SYSTEM_CURSOR_EW_RESIZE;
    };
    if (app.drag==MoveOpening && app.opening.edge) return openingCursor();
    if (app.drag==MoveFurniture && app.handle) return app.handle==1 || app.handle==4 ? SDL_SYSTEM_CURSOR_NWSE_RESIZE : SDL_SYSTEM_CURSOR_NESW_RESIZE;
    if (app.drag==Pan || app.drag==Move || app.drag==Orbit || app.drag==PickOnLand || app.drag==MoveRoad || app.drag==MoveDoor || app.drag==MoveFurniture || app.drag==MoveOpening) return SDL_SYSTEM_CURSOR_MOVE;
    if (app.drag==PlotDepth) return SDL_SYSTEM_CURSOR_NS_RESIZE;
    if (app.drag==PlotWidth) return SDL_SYSTEM_CURSOR_EW_RESIZE;
    if (app.drag==SetGap) return app.handle==Left || app.handle==Right ? SDL_SYSTEM_CURSOR_EW_RESIZE : SDL_SYSTEM_CURSOR_NS_RESIZE;
    Target t=hit(app.mouse);
    if (app.drag==MoveBend || (t.action==EditField && t.value==BendOffset && contains(app.view.canvas,app.mouse)))
        return app.siteSide%2 ? SDL_SYSTEM_CURSOR_NS_RESIZE : SDL_SYSTEM_CURSOR_EW_RESIZE;
    if (t.action==SelectEdge && t.value>=Front && t.value<=Right &&
        (app.menu==HouseIdeas || app.step==Rooms) && contains(app.view.canvas,app.mouse))
        return t.value==Left || t.value==Right ? SDL_SYSTEM_CURSOR_EW_RESIZE : SDL_SYSTEM_CURSOR_NS_RESIZE;
    if (t.action==EditField) return SDL_SYSTEM_CURSOR_TEXT;
    if (t.action==OpeningHandle) return openingCursor();
    if (t.action==ItemHandle) return t.value==1 || t.value==4 ? SDL_SYSTEM_CURSOR_NWSE_RESIZE : SDL_SYSTEM_CURSOR_NESW_RESIZE;
    if (t.action==DoorHandle && app.wall.start.x==app.wall.end.x) return SDL_SYSTEM_CURSOR_NS_RESIZE;
    if (t.action==DoorHandle || t.action==AdjustProportions || app.drag==Proportions) return SDL_SYSTEM_CURSOR_EW_RESIZE;
    if (t.action) return SDL_SYSTEM_CURSOR_POINTER;
    if (app.ruler.active) return app.ruler.pan ? SDL_SYSTEM_CURSOR_MOVE : SDL_SYSTEM_CURSOR_CROSSHAIR;
    if (app.menu==CheckPlan && contains(app.view.canvas,app.mouse) && spaceAt(app.mouse)) return SDL_SYSTEM_CURSOR_POINTER;
    if (app.model && contains(app.view.canvas,app.mouse) && (!app.menu || app.menu==HouseIdeas))
        return modelSpace(app.mouse) || modelOpening(app.mouse).room ? SDL_SYSTEM_CURSOR_POINTER : SDL_SYSTEM_CURSOR_MOVE;
    if (app.menu==HouseIdeas && app.ideaValid && contains(app.view.canvas,app.mouse)) {
        Wall wall=sharedWall(app.mouse);
        if (wall.first) return wall.edge<4 ? SDL_SYSTEM_CURSOR_EW_RESIZE : SDL_SYSTEM_CURSOR_NS_RESIZE;
        if (app.drag==Resize) return app.handle<4 ? SDL_SYSTEM_CURSOR_EW_RESIZE : SDL_SYSTEM_CURSOR_NS_RESIZE;
        if (app.ideaSwap) return SDL_SYSTEM_CURSOR_CROSSHAIR;
        if (spaceAt(app.mouse)) return SDL_SYSTEM_CURSOR_POINTER;
    }
    if (app.menu || app.confirmation || !contains(app.view.canvas,app.mouse)) return SDL_SYSTEM_CURSOR_DEFAULT;
    if (app.hand) return SDL_SYSTEM_CURSOR_MOVE;
    if (app.placing!=kindCount || app.linkSource || app.swapSource) return SDL_SYSTEM_CURSOR_CROSSHAIR;
    if (app.sharedWalls) {
        Wall wall=sharedWall(app.mouse);
        if (wall.first) return wall.edge<4 ? SDL_SYSTEM_CURSOR_EW_RESIZE : SDL_SYSTEM_CURSOR_NS_RESIZE;
    }
    int index=findSpace(app.plan,app.selected);
    if (index>=0) {
        int handle=app.drag==Resize ? app.handle : resizeHandle(screenRect(app.plan.spaces[index].bounds),app.mouse);
        if (handle==1 || handle==2) return SDL_SYSTEM_CURSOR_EW_RESIZE;
        if (handle==4 || handle==8) return SDL_SYSTEM_CURSOR_NS_RESIZE;
        if (handle==5 || handle==10) return SDL_SYSTEM_CURSOR_NWSE_RESIZE;
        if (handle==6 || handle==9) return SDL_SYSTEM_CURSOR_NESW_RESIZE;
    }
    if (app.step!=Rooms) {
        int edge=landHandle(app.mouse);
        if (edge==Left || edge==Right) return SDL_SYSTEM_CURSOR_EW_RESIZE;
        if (edge==Front || edge==Back) return SDL_SYSTEM_CURSOR_NS_RESIZE;
        if (edge==CutWidth) return SDL_SYSTEM_CURSOR_MOVE;
        if (onPlot(app.plan.plot,world(app.mouse,app.view),false)) return SDL_SYSTEM_CURSOR_POINTER;
    }
    return SDL_SYSTEM_CURSOR_DEFAULT;
}

static void updateCursor() {
    SDL_SystemCursor shape=cursorType();
    if (!cursors[shape]) cursors[shape]=SDL_CreateSystemCursor(shape);
    if (cursors[shape] && SDL_GetCursor()!=cursors[shape]) SDL_SetCursor(cursors[shape]);
}

unsigned long long now() { return SDL_GetTicks(); }

static void signalReceived(int value) {
    if (value==SIGUSR1) reloadRequested=1;
    if (value==SIGUSR2) captureRequested=1;
}

static void capture() {
    char path[1200];
    snprintf(path,sizeof(path),"%sPreview.png",saveDirectory);
    cairo_surface_write_to_png(surface,path);
    captureRequested=0;
}

static void frame() {
    int w,h;
    SDL_GetWindowSize(window,&width,&height);
    SDL_GetWindowSizeInPixels(window,&w,&h);
    if (w<1 || h<1 || width<1 || height<1) return;
    if (!texture || w!=pixelsWide || h!=pixelsHigh) {
        pixelsWide=w; pixelsHigh=h;
        if (texture) SDL_DestroyTexture(texture);
        if (surface) cairo_surface_destroy(surface);
        surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h);
        texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
        if (!texture || cairo_surface_status(surface)!=CAIRO_STATUS_SUCCESS) {
            fprintf(stderr,"Could not create drawing surface: %s\n",SDL_GetError());
            running=false; return;
        }
    }
    pen=cairo_create(surface);
    cairo_scale(pen,(double)w/width,(double)h/height);
    render(width,height);
    updateCursor();
    cairo_destroy(pen);
    cairo_surface_flush(surface);
    SDL_UpdateTexture(texture,nullptr,cairo_image_surface_get_data(surface),cairo_image_surface_get_stride(surface));
    SDL_RenderTexture(renderer,texture,nullptr,nullptr);
    SDL_RenderPresent(renderer);
    app.dirty=false;
    if (captureRequested) capture();
}

static bool fileDialog;
static Uint32 fileChosen;

static void SDLCALL fileSelected(void *, const char *const *files, int) {
    SDL_Event event={};
    event.type=fileChosen;
    event.user.code=files ? 0 : 1;
    if (files && files[0]) event.user.data1=SDL_strdup(files[0]);
    if (!SDL_PushEvent(&event)) SDL_free(event.user.data1);
}

static void openFile(const char *path) {
    Plan loaded;
    if (!loadPlan(path,loaded)) {notify("Cannot open this plan. Your design has not changed.",true);return;}
    openDesign(loaded);
    notify("Plan opened. Undo restores the previous design.");
}

static void exportFile(FileType type) {
    const char *folder=SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS);
    if (!folder) {notify("Could not find Downloads.",true);return;}
    const char *extension=type==Document ? "pdf" : type==Editable ? "house" : "png";
    char date[40],path[1400];
    time_t stamp=time(nullptr);
    for (int i=0;i<60;++i) {
        strftime(date,sizeof(date),"%Y-%m-%d %H-%M-%S",localtime(&stamp));
        const char *detail=type==ViewImage ? "photo" : type==ModelImage ? "3D" : type==Picture ? levelName(app.level) : "all floors";
        snprintf(path,sizeof(path),"%s/House plan %s %s.%s",folder,detail,date,extension);
        if (access(path,F_OK)==0) {++stamp;continue;}
        if (!exportDrawing(path,type)) notify("Could not write the file to Downloads.",true);
        else notify(type==ViewImage ? "Photo saved to Downloads." : type==ModelImage ? "3D image saved to Downloads." : type==Picture ? "Floor image saved to Downloads." :
            type==Document ? "PDF with all floors saved to Downloads." : "Editable plan saved to Downloads. Open it from My plans.");
        return;
    }
    notify("Please try saving again in a minute.",true);
}

static void keyboard(SDL_KeyboardEvent event) {
    SDL_Keycode code=event.key;
    bool command=event.mod & (SDL_KMOD_GUI|SDL_KMOD_CTRL);
    if (command && code==SDLK_Q) { running=false; return; }
    if (app.ruler.active) {
        if (code==SDLK_ESCAPE || code==SDLK_RETURN) execute(CloseMeasure);
        if (code==SDLK_R) execute(MeasureDistance);
        if (code==SDLK_F || code==SDLK_0) execute(Fit);
        if (code==SDLK_SPACE) execute(HandTool);
        return;
    }
    if (app.floorPicker) {
        if (code==SDLK_ESCAPE) execute(CloseFloors);
        if (code==SDLK_PAGEUP || code==SDLK_PAGEDOWN) execute(FloorPage,app.floorPage+(code==SDLK_PAGEUP ? 1 : -1));
        return;
    }
    if (code==SDLK_P && !event.repeat && !app.field && (app.walk.active || (app.room.id && !app.room.flat))) {
        execute(SaveView);
        return;
    }
    if (app.walk.active) {
        if (event.repeat) return;
        if (code==SDLK_ESCAPE) execute(ExitWalk);
        if (code==SDLK_I) execute(EditWalkRoom);
        if (code==SDLK_M) execute(WalkMap);
        if (code==SDLK_V) execute(WalkCamera);
        if (code==SDLK_R) execute(WalkStart);
        if (code==SDLK_RETURN || code==SDLK_KP_ENTER) execute(CrossDoor);
        if (code==SDLK_PAGEUP || code==SDLK_E) execute(TakeStairs,1);
        if (code==SDLK_PAGEDOWN || code==SDLK_Q) execute(TakeStairs,-1);
        return;
    }
    if (!app.field && (code==SDLK_BACKSPACE || code==SDLK_DELETE)) {
        if (event.repeat) return;
        if (app.wall.first) {
            if (app.drag==NoDrag && linked(walkPlan(),app.wall.first,app.wall.second)) execute(ToggleDoor);
            return;
        }
    }
    if (app.room.id && !app.field) {
        if (code==SDLK_ESCAPE) execute(Cancel);
        if (code==SDLK_RETURN) execute(LeaveRoom);
        if (code==SDLK_I) execute(RoomInside);
        if (code==SDLK_M) execute(app.room.flat ? RoomModel : RoomPlan);
        if (code==SDLK_W) execute(EnterWalk);
        if (code==SDLK_R) execute(app.room.item ? TurnFurniture : Rotate);
        if (code==SDLK_DELETE || code==SDLK_BACKSPACE) {
            if (app.room.entrance) execute(RemoveEntrance);
            else if (app.room.windowSide>=0) execute(ChooseWindow,SolidWall);
            else if (app.room.item) execute(RemoveFurniture);
        }
        if (code==SDLK_F || code==SDLK_0) execute(Fit);
        if (command && code==SDLK_Z) execute(event.mod & SDL_KMOD_SHIFT ? Redo : Undo);
        if (command && code==SDLK_Y) execute(Redo);
        if (code==SDLK_LEFT || code==SDLK_RIGHT) execute(TurnModel,code==SDLK_LEFT ? -1 : 1);
        return;
    }
    if (code==SDLK_ESCAPE) {
        if (app.drag==SetGap || app.drag==MoveRoad || app.drag==MoveBend || app.drag==MoveDoor || app.drag==MoveOpening) cancelEdit();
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
    if (app.model && code==SDLK_I && !command && !app.field && app.drag==NoDrag &&
        (!app.menu || app.menu==HouseIdeas) && walkPlan().spaces.count) {
        execute(BrowseFloors,ChooseInterior);
        return;
    }
    if (app.menu==HouseIdeas && !app.field && app.drag==NoDrag) {
        if (command && code==SDLK_Z) execute(event.mod & SDL_KMOD_SHIFT ? Redo : Undo);
        else if (command && code==SDLK_Y) execute(Redo);
        else if (code==SDLK_M && app.ideaValid) execute(app.model ? ShowPlan : ShowModel);
        else if ((code==SDLK_BACKSPACE || code==SDLK_DELETE) && app.ideaSelected && !command) execute(Remove);
        else if (code==SDLK_R && app.ideaSelected && !command) execute(Rotate);
        else if (code==SDLK_F || code==SDLK_0) execute(Fit);
        else if (code==SDLK_EQUALS || code==SDLK_PLUS) execute(ZoomIn);
        else if (code==SDLK_MINUS) execute(ZoomOut);
        return;
    }
    if (app.menu==CheckPlan && command && code==SDLK_Z) execute(event.mod & SDL_KMOD_SHIFT ? Redo : Undo);
    if (app.menu && !app.field) return;
    if (app.confirmation) {
        if (code==SDLK_RETURN) execute(Confirm);
        return;
    }
    if (app.field) {
        if (code==SDLK_RETURN || code==SDLK_KP_ENTER || code==SDLK_TAB) finishField();
        else if (code==SDLK_BACKSPACE || code==SDLK_DELETE) {
            size_t n=app.replace ? 0 : strlen(app.input);
            if (n) {
                --n;
                while (n && (app.input[n]&0xc0)==0x80) --n;
            }
            app.input[n]=0;
            app.replace=false;
        } else if (command && code==SDLK_A) app.replace=true;
        else if (command && code==SDLK_V) {
            char *text=SDL_GetClipboardText();
            if (text) {setInput(text); SDL_free(text);}
        }
        app.dirty=true;
        return;
    }
    if (app.drag!=NoDrag) return;
    if (code==SDLK_M && !command && app.step==Rooms) {execute(app.model ? ShowPlan : ShowModel);return;}
    if (app.model && !command) {
        if (code==SDLK_LEFT || code==SDLK_RIGHT) execute(TurnModel,code==SDLK_LEFT ? -1 : 1);
        if (code==SDLK_F || code==SDLK_0) execute(Fit);
        if (code==SDLK_EQUALS || code==SDLK_PLUS) execute(ZoomIn);
        if (code==SDLK_MINUS) execute(ZoomOut);
        return;
    }
    if (command && code==SDLK_Z) execute((event.mod & SDL_KMOD_SHIFT) ? Redo : Undo);
    else if (command && code==SDLK_Y) execute(Redo);
    else if (command && code==SDLK_O) execute(OpenPlan);
    else if (command && code==SDLK_S && (event.mod & SDL_KMOD_SHIFT)) execute(SaveCopy);
    else if (command && code==SDLK_S) { autosave(); if (app.saved) notify("Plan saved."); }
    else if (code==SDLK_BACKSPACE || code==SDLK_DELETE) execute(Remove);
    else if (code==SDLK_R) execute(Rotate);
    else if (code==SDLK_F || code==SDLK_0) execute(Fit);
    else if (code==SDLK_EQUALS || code==SDLK_PLUS) execute(ZoomIn);
    else if (code==SDLK_MINUS) execute(ZoomOut);
    else if (code==SDLK_H) execute(HandTool);
    else if (code==SDLK_V) execute(SelectTool);
    else if (code==SDLK_A) execute(SpacesTab);
    else if (code==SDLK_P) execute(PlotTab);
}

static void handle(const SDL_Event &e) {
    if (e.type==fileChosen) {
        fileDialog=false;
        if (e.user.code) notify("The file dialog could not open.",true);
        if (e.user.data1) {openFile((const char *)e.user.data1);SDL_free(e.user.data1);}
        return;
    }
    switch(e.type) {
        case SDL_EVENT_QUIT: case SDL_EVENT_WINDOW_CLOSE_REQUESTED: running=false;break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: case SDL_EVENT_WINDOW_RESIZED: case SDL_EVENT_WINDOW_EXPOSED:
            app.floorSample=app.homeSample={};app.sampleGround=-1;app.dirty=true;break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            if (app.drag==NoDrag) move({-10,-10});
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            app.walk.held=0;
            app.walk.approaching=app.walk.turning=false;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: press({e.button.x,e.button.y},e.button.button);break;
        case SDL_EVENT_MOUSE_BUTTON_UP: release({e.button.x,e.button.y});break;
        case SDL_EVENT_MOUSE_MOTION:
            move({e.motion.x,e.motion.y});
            if ((app.walk.active || app.model) && !app.dirty) updateCursor();
            break;
        case SDL_EVENT_PINCH_UPDATE:
            if (app.drag==NoDrag && !app.confirmation && (!app.menu || (app.menu==HouseIdeas && app.ideaValid)) &&
                contains(app.view.canvas,app.mouse)) zoomAt(app.mouse,e.pinch.scale);
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            if (app.walk.active) {
                if (app.walk.follow) {
                    app.walk.zoom=limit(app.walk.zoom*exp(e.wheel.y*.09),.38,1.72);
                    app.dirty=true;
                    break;
                }
                advanceWalk(fmin(.18,fabs(e.wheel.y)*.05),e.wheel.y>0 ? 1 : -1,0,0);
                break;
            }
            if (app.drag!=NoDrag || (app.menu && !(app.menu==HouseIdeas && app.ideaValid)) || app.confirmation) break;
            Point p={e.wheel.mouse_x,e.wheel.mouse_y};
            if (contains(app.view.canvas,p)) zoomAt(p,exp(e.wheel.y*.09));
            else if (p.x<app.view.canvas.x && !app.menu && !app.model) {
                app.floorSample={};app.hoverSince=0;
                app.scroll=limit(app.scroll-e.wheel.y*38,0,app.panelScrollLimit);
                app.dirty=true;
            }
            break;
        }
        case SDL_EVENT_DROP_FILE:
            if (!app.field && app.drag==NoDrag && e.drop.data) openFile(e.drop.data);
            break;
        case SDL_EVENT_KEY_DOWN: keyboard(e.key);break;
        case SDL_EVENT_TEXT_INPUT: setInput(e.text.text);break;
        default: break;
    }
}

int main(int argc, char **argv) {
    if (argc>=3 && !strcmp(argv[1],"--frame")) {
        initialize(false);
        if (argc>=5) {width=atoi(argv[3]); height=atoi(argv[4]);}
        if (argc>=6 && !strcmp(argv[5],"--example")) {
            if (argc<7) return 1;
            execute(BrowsePlans,1);
            int index=0;
            while (index<designCount && strcmp(argv[6],designs[index].plan.name)) ++index;
            if (index==designCount) return 1;
            execute(SelectPlan,index);
            app.messageUntil=0;
            if (argc>=8) {
                if (!strcmp(argv[7],"site")) execute(EditRoads);
                else if (!strcmp(argv[7],"street")) {execute(ShowModel);execute(ShowStreet);}
                else if (!strcmp(argv[7],"3d")) execute(ShowModel);
                else if (!strcmp(argv[7],"walk")) startAtEntrance();
                else return 1;
            }
        } else if (argc>=6) {
            starterPlan(app.plan);app.step=Rooms;app.level=(int)limit(atoi(argv[5]),0,1);
            if (argc>=7) execute(ShapeChoice,(int)limit(atoi(argv[6]),0,2));
        }
        surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,width,height);
        pen=cairo_create(surface);
        render(width,height);
        cairo_destroy(pen);
        bool ok=cairo_surface_write_to_png(surface,argv[2])==CAIRO_STATUS_SUCCESS;
        cairo_surface_destroy(surface);
        return ok ? 0 : 1;
    }
    SDL_SetAppMetadata("House Planner","1.2","in.kubre.houseplanner");
    if (!SDL_Init(SDL_INIT_VIDEO)) {fprintf(stderr,"%s\n",SDL_GetError());return 1;}
    SDL_Rect display;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(),&display)) {
        width=(int)fmin(width,display.w-46);
        height=(int)fmin(height,display.h-65);
    }
    bool inactive=argc==6 && !strcmp(argv[1],"--resume-inactive");
    bool resume=inactive || (argc==6 && !strcmp(argv[1],"--resume"));
    if (inactive) SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN,"0");
    if (resume) {
        width=(int)limit(atoi(argv[2]),900,10000);
        height=(int)limit(atoi(argv[3]),640,10000);
    }
    window=SDL_CreateWindow("House Planner",width,height,SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {fprintf(stderr,"%s\n",SDL_GetError());return 1;}
#ifndef __APPLE__
    SDL_Surface *mark=SDL_CreateSurface(256,256,SDL_PIXELFORMAT_ARGB8888);
    if (mark) {
        cairo_surface_t *icon=cairo_image_surface_create_for_data((unsigned char *)mark->pixels,CAIRO_FORMAT_ARGB32,256,256,mark->pitch);
        pen=cairo_create(icon);
        drawMark(0,0,256);
        cairo_destroy(pen);
        cairo_surface_destroy(icon);
        SDL_SetWindowIcon(window,mark);
        SDL_DestroySurface(mark);
    }
#endif
    SDL_SetWindowMinimumSize(window,900,640);
    renderer=SDL_CreateRenderer(window,nullptr);
    if (!renderer) {fprintf(stderr,"%s\n",SDL_GetError());return 1;}
    SDL_SetRenderVSync(renderer,1);
    char *folder=SDL_GetPrefPath("","House Planner");
    if (folder) {
        snprintf(saveDirectory,sizeof(saveDirectory),"%s",folder);
        SDL_free(folder);
    }
    initialize(saveDirectory[0]);
    if (resume) SDL_SetWindowPosition(window,atoi(argv[4]),atoi(argv[5]));
    if (saveDirectory[0]) resumeSession();
    fileChosen=SDL_RegisterEvents(1);
    signal(SIGUSR1,signalReceived);
    signal(SIGUSR2,signalReceived);
    if (!inactive) SDL_RaiseWindow(window);
    bool typing=false;
    unsigned long long lastHover=0,lastSample=0,lastMotion=0;
    while (running) {
        bool walking=false;
        if (app.walk.active && (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)) {
            const bool *keys=SDL_GetKeyboardState(nullptr);
            unsigned long long time=now();
            double seconds=limit((time-lastMotion)*.001,.001,.065);
            lastMotion=time;
            walking=advanceWalk(seconds,(keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])-(keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]),
                keys[SDL_SCANCODE_D]-keys[SDL_SCANCODE_A],keys[SDL_SCANCODE_RIGHT]-keys[SDL_SCANCODE_LEFT]);
        }
        if (app.exporting) {exportFile(app.exporting);app.exporting=NoFile;}
        if (app.openRequested) {
            app.openRequested=false;fileDialog=true;
            static const SDL_DialogFileFilter filter={"House Planner","house"};
            SDL_ShowOpenFileDialog(fileSelected,nullptr,window,&filter,1,SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS),false);
        }
        if (typing!=(app.field!=NoField)) {
            typing=app.field!=NoField;
            if (typing) SDL_StartTextInput(window);
            else SDL_StopTextInput(window);
        }
        if (app.messageUntil && now()>=app.messageUntil) {app.messageUntil=0;app.dirty=true;}
        if (app.hoverSince && app.hoverSince!=lastSample && now()-app.hoverSince>=150) {
            lastSample=app.hoverSince;
            previewFloorEdit();
        }
        if (app.hoverSince!=lastHover && now()-app.hoverSince>=450) {
            lastHover=app.hoverSince;
            if (hit(app.mouse).tip) app.dirty=true;
        }
        if (app.dirty || captureRequested) frame();
        if (reloadRequested && !app.walk.active && !fileDialog && (!app.menu || app.menu==HouseIdeas) && !app.field &&
            app.drag==NoDrag && !app.confirmation && !app.anchored && !app.dividing && (!app.replacing || app.menu==HouseIdeas) &&
            !app.addingRoom && !app.linkSource && !app.swapSource) {
            if (saveSession()) break;
            reloadRequested=0;
            notify("Preview update paused because your session could not be saved.",true);
        }
        SDL_Event event;
        bool canPreview=app.menu==HouseIdeas || (app.step==Rooms && !app.menu && !app.model);
        int timeout=app.hoverSince && app.hoverSince!=lastSample && canPreview ? 150 : 300;
        if (walking) timeout=4;
        if (SDL_WaitEventTimeout(&event,timeout)) {
            handle(event);
            while (SDL_PollEvent(&event)) handle(event);
        }
    }
    if (app.field) finishField();
    if (!running && app.menu==HouseIdeas && app.drag!=NoDrag) cancelEdit();
    if (!running) saveSession();
    int x=0,y=0;
    bool focused=SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS;
    SDL_GetWindowPosition(window,&x,&y);
    for (SDL_Cursor *cursor : cursors) if (cursor) SDL_DestroyCursor(cursor);
    SDL_DestroyTexture(texture);
    releaseModel();
    cairo_surface_destroy(surface);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    if (reloadRequested && running) {
        char w[20],h[20],left[20],top[20];
        snprintf(w,sizeof(w),"%d",width); snprintf(h,sizeof(h),"%d",height);
        snprintf(left,sizeof(left),"%d",x); snprintf(top,sizeof(top),"%d",y);
        execl(argv[0],argv[0],focused ? "--resume" : "--resume-inactive",w,h,left,top,(char *)nullptr);
    }
    return 0;
}
