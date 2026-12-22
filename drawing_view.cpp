#include "drafting.h"

struct Sheet {cairo_surface_t *drawing,*picture;char title[64],detail[40];};
static Records<Sheet> sheets;
static bool collecting;
static cairo_surface_t *magnified;
static int magnifiedPage;
constexpr Rect sheetArea={0,0,1500,1060};
constexpr double pictureScale=.16,rowHeight=68,barHeight=50;

bool collectingSheets() {return collecting;}

static void startPage() {
    pen=cairo_create(sheets[sheets.count-1].drawing);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_ROUND);
}

static void addPage() {
    const cairo_rectangle_t extent={0,0,sheetArea.w,sheetArea.h};
    Sheet page={};
    page.drawing=cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA,&extent);
    sheets[sheets.count++]=page;
    startPage();
}

void namePage(const char *title,const char *detail) {
    if (!collecting) return;
    Sheet &page=sheets[sheets.count-1];
    snprintf(page.title,sizeof(page.title),"%s",title);
    snprintf(page.detail,sizeof(page.detail),"%s",detail);
}

void finishPage() {
    if (!collecting) {cairo_show_page(pen);return;}
    cairo_destroy(pen);
    addPage();
}

static void closeSheets() {
    for (int i=0;i<sheets.count;++i) {
        cairo_surface_destroy(sheets[i].drawing);
        if (sheets[i].picture) cairo_surface_destroy(sheets[i].picture);
    }
    sheets.count=0;
    if (magnified) cairo_surface_destroy(magnified);
    magnified=nullptr;
}

static void openSheets() {
    closeSheets();
    cairo_t *previous=pen;
    collecting=true;
    addPage();
    printDocument();
    cairo_destroy(pen);
    cairo_surface_destroy(sheets[--sheets.count].drawing);
    collecting=false;
    for (int i=0;i<sheets.count;++i) {
        Sheet &page=sheets[i];
        page.picture=cairo_image_surface_create(CAIRO_FORMAT_RGB24,(int)(sheetArea.w*pictureScale),(int)(sheetArea.h*pictureScale));
        pen=cairo_create(page.picture);
        cairo_set_source_rgb(pen,1,1,1);
        cairo_paint(pen);
        cairo_scale(pen,pictureScale,pictureScale);
        cairo_set_source_surface(pen,page.drawing,0,0);
        cairo_paint(pen);
        cairo_destroy(pen);
    }
    pen=previous;
}

static void showSheet(int page) {
    SheetView &view=app.sheets;
    view.page=(int)limit(page,0,sheets.count-1);
    view.zoom=1;
    view.offset={};
    double visible=app.view.canvas.h/rowHeight;
    view.scroll=limit(view.scroll,view.page+1.5-visible,view.page-.5);
}

void sheetAction(Action action,int value) {
    app.dirty=true;
    Point center={midX(app.view.canvas),midY(app.view.canvas)};
    if (action==ViewDrawings) {
        if (app.field && !finishField()) return;
        openSheets();
        app.sheets={};
        app.floorSample=app.homeSample={};
        app.messageUntil=0;
        app.menu=ViewDrawings;
    } else if (action==ShowSheet) showSheet(value);
    else if (action==ExportFile) app.exporting=(FileType)value;
    else if (action==ZoomIn || action==ZoomOut) zoomAt(center,action==ZoomIn ? 1.4 : 1/1.4);
    else if (action==Fit) showSheet(app.sheets.page);
    else if (action==Cancel) {
        closeSheets();
        app.menu=None;
    }
}

static Rect fittedSheet() {
    Rect area=inset(app.view.canvas,app.touch ? 6 : 18);
    double scale=fmin(area.w/sheetArea.w,area.h/sheetArea.h);
    double w=sheetArea.w*scale,h=sheetArea.h*scale;
    return {midX(area)-w*.5,midY(area)-h*.5,w,h};
}

static Rect placedSheet() {
    SheetView &view=app.sheets;
    Rect r=fittedSheet();
    double w=r.w*view.zoom,h=r.h*view.zoom;
    double across=fmax(0,(w-app.view.canvas.w)*.5+18),down=fmax(0,(h-app.view.canvas.h)*.5+18);
    if (view.zoom<=1) across=down=0;
    view.offset={limit(view.offset.x,-across,across),limit(view.offset.y,-down,down)};
    return {midX(r)-w*.5+view.offset.x,midY(r)-h*.5+view.offset.y,w,h};
}

void moveSheet(Point p) {
    if (app.drag==Pan) {
        app.moved|=hypot(p.x-app.start.x,p.y-app.start.y)>5;
        if (app.moved) app.sheets.offset={app.initialOffset.x+p.x-app.start.x,app.initialOffset.y+p.y-app.start.y};
    }
    app.mouse=p;
    app.dirty=true;
}

void releaseSheet(Point p) {
    if (app.drag!=Pan) return;
    app.drag=NoDrag;
    app.dirty=true;
    double across=p.x-app.start.x;
    if (!app.moved) {
        if (app.sheets.zoom>1) showSheet(app.sheets.page);
        else zoomAt(p,app.touch ? 3.2 : 2.2);
    } else if (app.sheets.zoom<=1 && fabs(across)>50) showSheet(app.sheets.page+(across<0 ? 1 : -1));
}

static void paintSheet(Rect r) {
    constexpr double largest=14e6;
    double across=1,down=1;
    cairo_user_to_device_distance(pen,&across,&down);
    int w=(int)ceil(r.w*across),h=(int)ceil(r.h*down);
    cairo_surface_t *drawing=sheets[app.sheets.page].drawing;
    cairo_translate(pen,r.x,r.y);
    bool ready=magnified && magnifiedPage==app.sheets.page && cairo_image_surface_get_width(magnified)==w;
    if (!ready && (app.drag!=Pan || (double)w*h>largest)) {
        cairo_scale(pen,r.w/sheetArea.w,r.h/sheetArea.h);
        cairo_set_source_surface(pen,drawing,0,0);
        cairo_paint(pen);
        return;
    }
    if (!ready) {
        if (magnified) cairo_surface_destroy(magnified);
        magnified=cairo_image_surface_create(CAIRO_FORMAT_RGB24,w,h);
        magnifiedPage=app.sheets.page;
        cairo_t *image=cairo_create(magnified);
        cairo_set_source_rgb(image,1,1,1);
        cairo_paint(image);
        cairo_scale(image,w/sheetArea.w,h/sheetArea.h);
        cairo_set_source_surface(image,drawing,0,0);
        cairo_paint(image);
        cairo_destroy(image);
    }
    cairo_scale(pen,1/across,1/down);
    cairo_set_source_surface(pen,magnified,0,0);
    cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_NEAREST);
    cairo_paint(pen);
}

static void sheetList(Rect r) {
    double visible=r.h/rowHeight;
    double &scroll=app.sheets.scroll;
    scroll=limit(scroll,0,fmax(0,sheets.count-visible));
    fill(r,paper);
    line(right(r)-.5,r.y,right(r)-.5,bottom(r),edge);
    cairo_save(pen);
    clip(r);
    for (int i=(int)scroll;i<sheets.count && i<scroll+visible;++i) {
        Rect row={r.x+6,r.y+(i-scroll)*rowHeight+4,r.w-12,rowHeight-6};
        bool active=i==app.sheets.page;
        if (active || contains(row,app.mouse)) fill(row,mint,6);
        Rect picture={row.x+6,row.y+5,75,53};
        cairo_save(pen);
        cairo_translate(pen,picture.x,picture.y);
        cairo_scale(pen,picture.w/cairo_image_surface_get_width(sheets[i].picture),picture.h/cairo_image_surface_get_height(sheets[i].picture));
        cairo_set_source_surface(pen,sheets[i].picture,0,0);
        cairo_paint(pen);
        cairo_restore(pen);
        border(picture,active ? pine : edge,active ? 2 : 1);
        double left=right(picture)+12,w=right(row)-left-6;
        label(sheets[i].title,left,row.y+23,13.5,active ? pine : ink,true,0,w);
        label(sheets[i].detail,left,row.y+41,12.5,muted,false,0,w);
        double top=fmax(row.y,r.y),base=fmin(bottom(row),bottom(r));
        target({row.x,top,row.w,base-top},ShowSheet,i);
    }
    cairo_restore(pen);
}

void drawSheets(double width,double height) {
    app.targetCount=0;
    fill({0,0,width,height},canvas);
    if (!sheets.count) openSheets();
    bool list=width>=850 && height>=500;
    double left=list ? 282 : 0,foot=list ? 0 : 54;
    app.view.canvas={left,barHeight,width-left,height-barHeight-foot};
    int page=app.sheets.page;
    Rect r=placedSheet();
    cairo_save(pen);
    clip(app.view.canvas);
    fill({r.x+3,r.y+4,r.w,r.h},ink,2,.12);
    paintSheet(r);
    cairo_restore(pen);
    border(r,edge);
    fill({0,0,width,barHeight},graphite);
    commandButton({4,4,44,42},Cancel,CloseIcon,nullptr,false,false,"Close the drawings");
    bool named=width>=430;
    if (named) label("Drawing set",56,25,16,paper,true,0,width-300);
    commandButton({width-114,4,108,42},ExportFile,SaveIcon,"Save PDF",false,true);
    app.targets[app.targetCount-1].value=Document;
    commandButton({width-216,4,96,42},ExportFile,ExportIcon,"Save CAD",false,false,"DXF file for AutoCAD");
    app.targets[app.targetCount-1].value=CadDrawing;
    if (list) {
        sheetList({0,barHeight,left,height-barHeight});
        Rect tools={width-146,height-52,128,38};
        card(tools,8);
        button({tools.x+3,tools.y+3,40,32},ZoomOut,0,MinusIcon,nullptr);
        button({tools.x+44,tools.y+3,40,32},ZoomIn,0,AddIcon,nullptr);
        button({tools.x+85,tools.y+3,40,32},Fit,0,FitIcon,nullptr);
    } else {
        Rect bar={0,height-foot,width,foot};
        fill(bar,paper);
        line(0,bar.y,width,bar.y,edge);
        if (page) button({6,bar.y+5,62,44},ShowSheet,page-1,NoIcon,"Back",false,false,true);
        if (page+1<sheets.count) button({width-68,bar.y+5,62,44},ShowSheet,page+1,NoIcon,"Next",false,false,true);
        char text[24];
        snprintf(text,sizeof(text),"%d of %d",page+1,sheets.count);
        label(sheets[page].title,width*.5,bar.y+20,15,ink,true,.5,width-130);
        label(text,width*.5,bar.y+38,12,muted,false,.5);
    }
    double space=bottom(app.view.canvas)-bottom(r);
    if (!list && app.sheets.zoom<=1 && space>60) label("Tap the sheet to look closer",width*.5,bottom(r)+34,14,muted,false,.5,width-30);
    if (app.messageUntil>now()) drawMessage(app.message,{midX(app.view.canvas),bottom(app.view.canvas)-30},app.view.canvas.w-30,app.error);
}
