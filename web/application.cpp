#include "android/touch.h"
#include "desktop_input.h"
#include <cairo-ft.h>
#include <emscripten.h>
#include <unistd.h>

static cairo_surface_t *surface;
static cairo_font_face_t *fonts[2];
static int width,height;
static bool pointerChanged;
static unsigned long long previous;

unsigned long long now() {return (unsigned long long)emscripten_get_now();}

cairo_font_face_t *typeface(bool bold) {return fonts[bold];}

EM_JS(int,persistPlan,(const char *file,const char *temporary),{
    return Module.storeFile(UTF8ToString(file),UTF8ToString(temporary));
});

bool storeBrowserPlan(const char *file,const char *temporary) {
    return persistPlan(file,temporary)!=0;
}

EM_JS(void,present,(const unsigned *pixels,int w,int h),{
    Module.present(pixels,w,h);
});

EM_JS(void,requestPlan,(),{Module.openFile();});
EM_JS(void,restoreFiles,(),{Module.restoreFiles();});
EM_JS(void,playSamples,(const float *samples,int count,int rate),{
    Module.playSamples(HEAPF32.slice(samples>>2,(samples>>2)+count),rate);
});
EM_JS(void,startPlanner,(),{Module.startPlanner();});
EM_JS(void,showPointer,(int shape),{Module.pointer(shape);});
EM_JS(int,download,(const char *name,const char *suffix),{
    return Module.download(UTF8ToString(name),UTF8ToString(suffix));
});

static void draw() {
    int w=cairo_image_surface_get_width(surface),h=cairo_image_surface_get_height(surface);
    pen=cairo_create(surface);
    cairo_scale(pen,(double)w/width,(double)h/height);
    if (app.touch) drawTouch(width,height);
    else render(width,height);
    cairo_destroy(pen);
    pen=nullptr;
    cairo_surface_flush(surface);
    unsigned *pixels=(unsigned *)cairo_image_surface_get_data(surface);
    for (int i=0;i<w*h;++i) {
        unsigned c=pixels[i];
        pixels[i]=(c&0xff00ff00u)|((c>>16)&255)|((c&255)<<16);
    }
    present(pixels,w,h);
    app.dirty=false;
}

static void manageFiles() {
    if (app.openRequested) {
        app.openRequested=false;
        requestPlan();
    }
    if (!app.exporting) return;
    FileType type=app.exporting;
    const char *suffix=type==Document ? ".pdf" : type==Editable ? ".house" : ".png";
    char name[112];
    exportName(name,sizeof(name),type);
    FILE *file=fopen("/output","wb");
    bool ok=file && writeDrawing(file,type);
    if (file && fclose(file)!=0) ok=false;
    if (ok) ok=download(name,suffix);
    unlink("/output");
    app.exporting=NoFile;
    notify(ok ? "Download started." : "Could not download this file.",!ok);
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void resizeWorkspace(int logicalWidth,int logicalHeight,int pixelsWide,int pixelsHigh,int touch) {
    if (surface) {
        cancelTouch();
        cairo_surface_destroy(surface);
    }
    width=logicalWidth;
    height=logicalHeight;
    if (touch && app.menu==Export) app.menu=None;
    app.touch=touch;
    app.floorSample=app.homeSample={};
    app.sampleGround=-1;
    app.dirty=true;
    surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,pixelsWide,pixelsHigh);
}

EMSCRIPTEN_KEEPALIVE int updateWorkspace(int forward,int across,int turn) {
    unsigned long long time=now();
    double seconds=limit((time-previous)*.001,.001,.065);
    previous=time;
    bool moving=false;
    if (app.touch && !forward && !across && !turn) moving=advanceTouch(seconds);
    else if (app.walk.active) moving=advanceWalk(seconds,forward,across,turn);
    int delay=updateHover();
    bool cursor=!app.touch && (app.dirty || pointerChanged);
    if (app.dirty) draw();
    if (cursor) showPointer(pointerShape());
    if (app.sound && !app.silent) {
        static float samples[soundRate];
        playSamples(samples,soundSamples(app.sound,samples,soundRate),soundRate);
    }
    app.sound=NoSound;
    pointerChanged=false;
    if (moving) return 0;
    if (app.messageUntil) {
        int wait=app.messageUntil>time ? (int)(app.messageUntil-time) : 0;
        if (delay<0 || delay>wait) delay=wait;
    }
    return delay;
}

EMSCRIPTEN_KEEPALIVE void pointerInput(int event,double x,double y,int button) {
    Point p={x,y};
    pointerChanged=true;
    if (event==0) {
        if (app.touch) touchStart(p);
        else press(p,button);
    } else if (event==1) {
        if (app.touch) touchMove(p);
        else move(p);
    } else if (event==2) {
        if (app.touch) touchEnd(p);
        else release(p);
    } else cancelTouch();
    manageFiles();
}

EMSCRIPTEN_KEEPALIVE void scrollInput(double x,double y,double amount) {
    scrollView({x,y},amount);
}

EMSCRIPTEN_KEEPALIVE void pinchInput(double x,double y,double scale,double dx,double dy) {
    touchPinch({x,y},scale,{dx,dy});
}

EMSCRIPTEN_KEEPALIVE int secondContact(double x,double y,int active) {
    if (!app.touch || !app.walk.active || (app.walk.follow && app.walk.turning)) return 0;
    touchSecondFinger({x,y},active);
    return 1;
}

EMSCRIPTEN_KEEPALIVE int keyboardInput(int code,int command,int shift,int repeat) {
    if (app.field && (code>=32 && code<127) && !command) return 1;
    if (code==EscapeKey && app.touch) touchBack();
    else keyPress(code,command,shift,repeat);
    manageFiles();
    return 0;
}

EMSCRIPTEN_KEEPALIVE void enterText(const char *text) {setInput(text);}

EMSCRIPTEN_KEEPALIVE void receivePlan(int received) {
    Plan loaded;
    bool valid=received && loadPlan("/incoming",loaded);
    unlink("/incoming");
    if (!valid) {
        notify("Choose a valid .house file. Your design is unchanged.",true);
        return;
    }
    if (app.menu==HouseIdeas || app.confirmation || app.field || app.drag!=NoDrag || app.walk.active || app.room.id || app.ruler.active) {
        notify("Finish this edit before opening a plan.",true);
        return;
    }
    if (openDesign(loaded) && app.saved) notify("Plan opened. Undo goes back.");
}

EMSCRIPTEN_KEEPALIVE int preserveSession() {
    return saveSession();
}
}

int main() {
    FT_Library library;
    if (FT_Init_FreeType(&library)) return 1;
    for (int i=0;i<2;++i) {
        FT_Face face;
        if (FT_New_Face(library,i ? "/bold.ttf" : "/regular.ttf",0,&face)) return 1;
        fonts[i]=cairo_ft_font_face_create_for_ft_face(face,0);
        if (cairo_font_face_status(fonts[i])!=CAIRO_STATUS_SUCCESS) return 1;
    }
    strcpy(saveDirectory,"/plans/");
    restoreFiles();
    initialize(true);
    app.interactive=true;
    if (app.saved) resumeSession();
    startPlanner();
    return 0;
}
