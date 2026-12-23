#include "desktop_input.h"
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

static void updateCursor() {
    static const SDL_SystemCursor shapes[]={
        SDL_SYSTEM_CURSOR_DEFAULT,SDL_SYSTEM_CURSOR_POINTER,SDL_SYSTEM_CURSOR_TEXT,
        SDL_SYSTEM_CURSOR_MOVE,SDL_SYSTEM_CURSOR_CROSSHAIR,SDL_SYSTEM_CURSOR_EW_RESIZE,
        SDL_SYSTEM_CURSOR_NS_RESIZE,SDL_SYSTEM_CURSOR_NESW_RESIZE,SDL_SYSTEM_CURSOR_NWSE_RESIZE
    };
    SDL_SystemCursor shape=shapes[pointerShape()];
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

static void playSound() {
    static SDL_AudioStream *stream;
    static bool opened;
    static float samples[soundRate];
    Sound sound=app.sound;
    app.sound=NoSound;
    if (!sound || app.silent) return;
    if (!opened) {
        opened=true;
        SDL_AudioSpec format={SDL_AUDIO_F32,1,soundRate};
        if (SDL_InitSubSystem(SDL_INIT_AUDIO)) stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&format,nullptr,nullptr);
        if (stream) SDL_ResumeAudioStreamDevice(stream);
    }
    if (!stream) return;
    SDL_ClearAudioStream(stream);
    SDL_PutAudioStreamData(stream,samples,soundSamples(sound,samples,soundRate)*sizeof(float));
    SDL_FlushAudioStream(stream);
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
    if (app.menu==HouseIdeas || app.confirmation || app.field || app.drag!=NoDrag || app.walk.active || app.room.id || app.ruler.active) {
        notify("Finish this edit before opening a plan.",true);
        return;
    }
    Plan loaded;
    if (!loadPlan(path,loaded)) {notify("Cannot open this plan. Your design has not changed.",true);return;}
    if (openDesign(loaded) && app.saved) notify("Plan opened. Undo goes back.");
}

static void showProgress(double share) {
    SDL_PumpEvents();
    if (!surface || !texture) return;
    cairo_t *previous=pen;
    pen=cairo_create(surface);
    cairo_scale(pen,(double)pixelsWide/width,(double)pixelsHigh/height);
    Rect card={width*.5-140,height*.5-38,280,76};
    fill(card,paper,8);border(card,muted,1,8);
    label("Preparing your picture",midX(card),card.y+27,14,ink,true,.5);
    fill({card.x+24,card.y+48,232,6},0xdde5e6,3);
    fill({card.x+24,card.y+48,fmax(6,232*share),6},pine,3);
    cairo_destroy(pen);
    pen=previous;
    cairo_surface_flush(surface);
    SDL_UpdateTexture(texture,nullptr,cairo_image_surface_get_data(surface),cairo_image_surface_get_stride(surface));
    SDL_RenderTexture(renderer,texture,nullptr,nullptr);
    SDL_RenderPresent(renderer);
}

static void exportFile(FileType type) {
    const char *folder=SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS);
    if (!folder) {notify("Could not find Downloads.",true);return;}
    char date[40],title[112],path[1400];
    exportName(title,sizeof(title),type);
    time_t stamp=time(nullptr);
    for (int i=0;i<60;++i) {
        strftime(date,sizeof(date),"%Y-%m-%d %H-%M-%S",localtime(&stamp));
        snprintf(path,sizeof(path),"%s/%s %s%s",folder,title,date,fileExtension(type));
        if (access(path,F_OK)==0) {++stamp;continue;}
        if (!exportDrawing(path,type)) notify("Could not write the file to Downloads.",true);
        else notify(type==ViewImage ? "Photo saved to Downloads." : type==ModelImage ? "3D image saved to Downloads." : type==CoverImage ? "Presentation saved to Downloads." : type==Picture ? "Floor image saved to Downloads." :
            type==Document ? "PDF drawings saved to Downloads." : type==CadDrawing ? "CAD file saved to Downloads." : "Editable plan saved to Downloads. Open it from My plans.");
        return;
    }
    notify("Please try saving again in a minute.",true);
}

static void keyboard(SDL_KeyboardEvent event) {
    SDL_Keycode code=event.key;
    bool command=event.mod & (SDL_KMOD_GUI|SDL_KMOD_CTRL);
    if (command && code==SDLK_Q) { running=false; return; }
    if (command && code==SDLK_V && app.field) {
        char *text=SDL_GetClipboardText();
        if (text) {setInput(text); SDL_free(text);}
        return;
    }
    int key=code;
    switch (code) {
        case SDLK_KP_ENTER: key=EnterKey;break;
        case SDLK_LEFT: key=LeftKey;break;
        case SDLK_RIGHT: key=RightKey;break;
        case SDLK_PAGEUP: key=PageUpKey;break;
        case SDLK_PAGEDOWN: key=PageDownKey;break;
    }
    keyPress(key,command,event.mod & SDL_KMOD_SHIFT,event.repeat);
}

static void handle(const SDL_Event &e) {
    if (e.type==fileChosen) {
        fileDialog=false;
        if (e.user.code) notify("The file dialog could not open.",true);
        if (e.user.data1) {openFile((const char *)e.user.data1);SDL_free(e.user.data1);}
        return;
    }
    switch(e.type) {
        case SDL_EVENT_QUIT: running=false;break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            running=app.walk.active && SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_W];break;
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
        case SDL_EVENT_MOUSE_WHEEL: scrollView({e.wheel.mouse_x,e.wheel.mouse_y},e.wheel.y);break;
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
    SDL_SetAppMetadata("House Planner","3.7","in.kubre.houseplanner");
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
    exportProgress=showProgress;
    startGraphics();
    initialize(true);
    app.interactive=true;
    if (resume) SDL_SetWindowPosition(window,atoi(argv[4]),atoi(argv[5]));
    if (app.saved) resumeSession();
    fileChosen=SDL_RegisterEvents(1);
    signal(SIGUSR1,signalReceived);
    signal(SIGUSR2,signalReceived);
    if (!inactive) SDL_RaiseWindow(window);
    bool typing=false;
    unsigned long long lastMotion=0;
    while (running) {
        bool walking=false;
        if (app.walk.active && (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)) {
            const bool *keys=SDL_GetKeyboardState(nullptr);
            unsigned long long time=now();
            double seconds=limit((time-lastMotion)*.001,.001,.065);
            lastMotion=time;
            if (SDL_GetModState()&SDL_KMOD_GUI) seconds=0;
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
        int timeout=updateHover();
        if (app.dirty || captureRequested) frame();
        if (app.sound) playSound();
        if (reloadRequested && !app.walk.active && !fileDialog && (!app.menu || app.menu==HouseIdeas) && !app.field &&
            app.drag==NoDrag && !app.confirmation && !app.anchored && !app.dividing && (!app.replacing || app.menu==HouseIdeas) &&
            !app.addingRoom && !app.linkSource && !app.swapSource) {
            if (saveSession()) break;
            reloadRequested=0;
            notify("Preview update paused because your session could not be saved.",true);
        }
        SDL_Event event;
        if (timeout<0 || timeout>300) timeout=300;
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
