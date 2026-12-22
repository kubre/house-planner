#include "planner.h"
#include "fittings.h"
#include "drafting.h"
#include <cairo-pdf.h>

static void pageTitle(const char *title, int page, bool pdf) {
    drawMark(46,35,44);
    label(app.plan.name,104,56,28,ink,true,0,670);
    label(title,104,88,18,muted,true);
    double u=squareUnit(app.plan);
    char text[208];
    const Plot &p=app.plan.plot;
    bool gaps=hasSetbacks(p);
    char land[44];
    number(land,sizeof(land),p.area*u,3);
    bool home=flat(p);
    if (home) snprintf(text,sizeof(text),"Flat area     %.2f m²     /     %.2f ft²",flatArea(app.plan)*metresPerFoot*metresPerFoot,flatArea(app.plan));
    else if (!gaps)
        snprintf(text,sizeof(text),"Land area     %.3f m²     /     %.2f ft²",p.area*metresPerFoot*metresPerFoot,p.area);
    else snprintf(text,sizeof(text),"Land  %s %s     /     Inside setbacks  %s%.2f %s",
                  land,areaUnit(),estimatedSetbacks(p) ? "≈ " : "",buildableArea(p)*u,areaUnit());
    label(text,1454,53,17,ink,true,1);
    char front[32],back[32],left[32],right[32];
    shortDistance(front,sizeof(front),p.front,app.plan.metric);
    shortDistance(back,sizeof(back),p.back,app.plan.metric);
    shortDistance(left,sizeof(left),p.left,app.plan.metric);
    shortDistance(right,sizeof(right),p.right,app.plan.metric);
    int shortSide=firstShortSetback(p);
    if (home) {
        siteLength(front,sizeof(front),p.width);
        siteLength(left,sizeof(left),depth(p));
        snprintf(text,sizeof(text),"%s wide     /     %s deep",front,left);
    } else if (!gaps && shortSide<0) snprintf(text,sizeof(text),"No setbacks entered");
    else snprintf(text,sizeof(text),"%sFront  %s     Back  %s     Left  %s     Right  %s",
                  shortSide>=0 ? "Below setback limit    /    " : "",front,back,left,right);
    label(text,1454,85,16,shortSide>=0 ? warning : muted,false,1,720);
    line(46,989,1454,989,edge,1.5);
    label(home ? "Concept only. Measure the flat and ask an engineer before you move a wall." : estimatedSetbacks(p) ? "Concept only. The dashed layout was measured to estimate setbacks. Confirm them with the planning authority." :
          "Concept only. Confirm boundaries, access, structure and local rules with an architect.",46,1021,15,muted);
    if (pdf) {
        snprintf(text,sizeof(text),"House Planner     /     %02d",page);
        label(text,1454,1021,15,pine,true,1);
    } else label("House Planner",1454,1021,15,pine,true,1);
}

static void scaleBar(bool rooms) {
    double length=app.plan.metric ? 1 : 5;
    double scale=app.view.scale/unit(app.plan);
    while (length*scale<86) length*=2;
    while (length*scale>200) length*=.5;
    double step=length*scale/4;
    char value[28],text[76];
    number(value,sizeof(value),length,4);
    snprintf(text,sizeof(text),"%s %s",value,lengthUnit());
    label("0",46,940,14,muted);
    label(text,46+step*4,940,14,muted,false,1);
    for (int i=0;i<4;++i) {
        Rect tick={46+i*step,955,step,7};
        fill(tick,i%2 ? paper : ink);
        border(tick,ink,1);
    }
    snprintf(text,sizeof(text),"1 : %.0f    /    A3 at 100%%",drawingUnitsPerFoot/app.view.scale);
    label(text,66+step*4,958,15,ink,true);
    if (rooms) label("Room numbers match the dimension table.",1454,958,15,muted,false,1);
}

static void sitePlan() {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    fill({0,0,1500,1060},paper);
    drawSiteDiagram({139,166,750,720});
    double x=1030;
    auto row=[&](double y,const char *name,const char *value) {
        label(name,x,y,16,muted);
        label(value,1454,y,17,ink,true,1,300);
        line(x,y+25,1454,y+25,edge);
    };
    label("Plot dimensions",x,190,21,pine,true);
    char text[100];
    siteLength(text,sizeof(text),p.width);
    row(240,"Width",text);
    siteLength(text,sizeof(text),depth(p));
    row(293,"Depth",text);
    siteLength(text,sizeof(text),2*(p.width+depth(p)));
    row(346,"Perimeter",text);
    label("Surroundings",x,437,21,pine,true);
    const Side order[]={FrontSide,BackSide,LeftSide,RightSide};
    bool estimated=false;
    bool bend=false;
    for (int j=0;j<4;++j) {
        Side side=order[j];
        const Boundary &b=p.surroundings[side];
        if (p.sides[side]==Road) {
            char width[42];
            siteLength(width,sizeof(width),b.roadWidth);
            snprintf(text,sizeof(text),"Road  ·  %s wide",width);
            if (b.approachWidth && approachSide(p,side)>=0) {
                bend=true;
                estimated|=b.estimatedApproach;
            }
        } else if (layoutBoundary(p,side)) snprintf(text,sizeof(text),"Layout boundary");
        else if (adjacentDepth(p,side)) {
            char value[42];
            siteLength(value,sizeof(value),b.plotDepth);
            snprintf(text,sizeof(text),"Plot %d  ·  %s %s",b.plotNumber,value,side%2 ? "wide" : "deep");
        }
        else {
            const char *type=p.sides[side]==Trees ? "Trees" : p.sides[side]==Neighbour ? "House" : "";
            if (b.plotNumber) snprintf(text,sizeof(text),"Plot %d%s%s",b.plotNumber,*type ? "  ·  " : "",type);
            else snprintf(text,sizeof(text),"%s",*type ? type : "Unspecified");
        }
        if (closedBoundary(p,side)) {
            size_t used=strlen(text);
            snprintf(text+used,sizeof(text)-used,"  ·  No openings");
        }
        row(487+53*j,sideNames[side],text);
    }
    label(p.sun.northSet ? "North is set on the drawing." : "North has not been set.",x,757,16,ink,true);
    label(estimated ? "The approach width and curve are estimates." :
          bend ? "The road curve is approximate." : "Road widths apply at the plot.",x,798,15,muted);
    label("Only parts of neighbouring plots are shown.",x,821,15,muted);
    if (hasSetbacks(p)) {
        Rect inner=envelope(p);
        char w[32],d[32];
        siteLength(w,sizeof(w),inner.w);
        siteLength(d,sizeof(d),inner.h);
        snprintf(text,sizeof(text),"%s × %s",w,d);
        row(868,"Inside setbacks",text);
    } else label("Confirm setbacks before you place the house.",x,862,15,muted);
    if (p.sun.northSet) drawCompass({0,8,1450,950},p);
}

static void tableSize(Rect r,double x,double y) {
    for (int i=0;i<2;++i) {
        bool metric=i ? !app.plan.metric : app.plan.metric;
        char w[34],d[34],value[80];
        shortDistance(w,sizeof(w),r.w,metric);
        shortDistance(d,sizeof(d),r.h,metric);
        snprintf(value,sizeof(value),"%s  ×  %s",w,d);
        label(value,x,y,i ? 14 : 17,i ? muted : ink,!i,1,265);
        double factor=metric ? metresPerFoot : 1;
        snprintf(value,sizeof(value),"%.2f %s",area(r)*factor*factor,metric ? "m²" : "ft²");
        label(value,x+181,y,i ? 14 : 17,i ? muted : ink,!i,1,161);
        y+=23;
    }
}

static void schedule(int page) {
    int row=0;
    for (int floor=0;floor<app.plan.floors;++floor) {
        for (int i=0;i<app.plan.spaces.count;++i) {
            const Space &s=app.plan.spaces[i];
            if (s.floor!=floor || s.kind==Cutout) continue;
            if (!row) {
                fill({0,0,1500,1060},paper);
                namePage("Room dimensions","Table");
                pageTitle("Room dimensions",++page,true);
                char note[220];
                const Appearance &a=app.plan.appearance;
                if (flat(app.plan.plot)) snprintf(note,sizeof(note),"Plan to outer face or partition centre. Inside to finished faces. Exterior %d mm   /   Partitions %d mm. Verify on site.",a.exteriorMM,a.partitionMM);
                else snprintf(note,sizeof(note),"Plan to outer face or partition centre. Inside to finished faces. Exterior %d mm   /   Partitions %d mm   /   Columns from %d mm. Verify on site.",a.exteriorMM,a.partitionMM,a.columnMM);
                label(note,46,137,15,muted);
                fill({46,165,1408,48},mint,4);
                if (!flat(app.plan.plot)) label("Floor",66,189,16,pine,true);
                label("No.",200,189,16,pine,true);
                label("Space",275,189,16,pine,true);
                label("Plan width × depth",790,189,16,pine,true,1);
                label("Plan area",971,189,16,pine,true,1);
                label("Inside width × depth",1250,189,16,pine,true,1);
                label("Inside area",1431,189,16,pine,true,1);
            }
            double y=245+row*62;
            if (row%2) fill({46,y-31,1408,62},0xf6f9fa);
            if (!flat(app.plan.plot)) label(levelName(floor),66,y,17,muted);
            char ref[24];
            snprintf(ref,sizeof(ref),"%02d",s.id);
            label(ref,200,y,17,ink,true,0,58);
            circle(262,y,6,types[s.kind].ink);
            label(spaceName(s),275,y,17,ink,true,0,239);
            tableSize(s.bounds,790,y-11);
            if (enclosed(s) || deck(s.kind)) tableSize(clearInside(app.plan,s),1250,y-11);
            else label("Open space",1431,y,16,muted,false,1);
            line(46,y+31,1454,y+31,edge);
            if (++row==12) {finishPage();row=0;}
        }
    }
    if (row) finishPage();
}

const char *fileExtension(FileType type) {
    return type==Document ? ".pdf" : type==CadDrawing ? ".dxf" : type==Editable ? ".house" : ".png";
}

void exportName(char *name,int size,FileType type) {
    const char *title=app.plan.name;
    while (*title==' ' || *title=='.') ++title;
    const char *view=type==ViewImage ? "Photo" : type==ModelImage ? "3D" : type==CoverImage ? "Presentation" :
                     type==Picture ? (flat(app.plan.plot) ? "Plan" : app.plan.spaces.count ? levelName(app.level) : "Site") : "";
    snprintf(name,size,"%s%s%s",*title ? title : "House plan",*view ? " - " : "",view);
    for (char *p=name;*p;++p) {
        if ((unsigned char)*p<32 || strchr("\\/:*?\"<>|",*p)) *p='-';
    }
}

bool exportDrawing(const char *path, FileType type) {
    if (type==Editable) return savePlan(path,app.plan);
    FILE *file=fopen(path,"wb");
    if (!file) return false;
    bool ok=writeDrawing(file,type);
    return fclose(file)==0 && ok;
}

static cairo_status_t writeBytes(void *file, const unsigned char *data, unsigned int size) {
    return fwrite(data,1,size,(FILE *)file)==size ? CAIRO_STATUS_SUCCESS : CAIRO_STATUS_WRITE_ERROR;
}

PrintState beginPrint(FileType type) {
    const PrintState state={app.view,app.level,app.step,app.exporting,app.menu};
    app.view.canvas={0,0,1500,1060};
    app.step=Rooms;
    app.exporting=type;
    if (type==Document) app.menu=None;
    return state;
}

void endPrint(const PrintState &state) {
    app.view=state.view;
    app.level=state.level;
    app.step=state.step;
    app.exporting=state.exporting;
    app.menu=state.menu;
}

static int drawFloors(bool pdf) {
    int pages=pdf ? app.plan.floors : 1;
    bool empty=!app.plan.spaces.count && app.plan.floors==1 && !flat(app.plan.plot);
    bool site=pdf && !flat(app.plan.plot) && app.plan.spaces.count && measuredSurroundings(app.plan.plot);
    if (site) ++pages;
    for (int i=0;i<pages;++i) {
        bool map=empty || (site && !i);
        if (pdf) app.level=map ? 0 : i-site;
        if (map && app.plan.plot.shape==Rectangle) sitePlan();
        else drawPlan();
        char description[64];
        if (map) snprintf(description,sizeof(description),"Site plan");
        else if (flat(app.plan.plot)) snprintf(description,sizeof(description),"Floor plan");
        else floorTitle(description,sizeof(description),app.level);
        namePage(description,"Colour plan");
        pageTitle(description,i+1,pdf);
        if (pdf) {
            scaleBar(!map && app.plan.spaces.count);
            finishPage();
        }
    }
    return pages;
}

void printDocument() {
    const PrintState state=beginPrint(Document);
    if (app.plan.spaces.count) {
        drawCover();
        namePage("Cover","Street view");
        finishPage();
    }
    schedule(drawingSheets(drawFloors(true)));
    endPrint(state);
}

bool writeDrawing(FILE *file, FileType type) {
    if (type==Editable) return writePlan(file,app.plan);
    if (type==CadDrawing) return writeCad(file);
    bool pdf=type==Document;
    bool photo=type==ViewImage;
    Rect frame=app.view.canvas;
    int width=3000,height=2120;
    if (photo) {
        if (frame.w<1 || frame.h<1 || (!app.walk.active && (!app.room.id || app.room.flat))) return false;
        double scale=fmin(1920/fmax(frame.w,frame.h),sqrt(2073600/area(frame)));
        width=(int)round(frame.w*scale);
        height=(int)round(frame.h*scale);
    }
    cairo_surface_t *out=pdf ? cairo_pdf_surface_create_for_stream(writeBytes,file,pageWidthMillimetres*pointsPerMillimetre,297*pointsPerMillimetre) :
                              cairo_image_surface_create(CAIRO_FORMAT_ARGB32,width,height);
    if (pdf) {
        cairo_pdf_surface_set_metadata(out,CAIRO_PDF_METADATA_TITLE,app.plan.name);
        cairo_pdf_surface_set_metadata(out,CAIRO_PDF_METADATA_CREATOR,"House Planner");
    }
    cairo_t *previous=pen;
    pen=cairo_create(out);
    double factor=pdf ? pageWidthMillimetres*pointsPerMillimetre/1500 : 2;
    if (photo) cairo_scale(pen,width/frame.w,height/frame.h);
    else cairo_scale(pen,factor,factor);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_ROUND);
    const PrintState state=beginPrint(type);
    bool drawn=true;
    if (pdf) printDocument();
    else if (type==CoverImage) drawCover();
    else if (photo) {
        const Plan &plan=walkPlan();
        app.view.canvas={0,0,frame.w,frame.h};
        if (app.walk.active || app.room.inside) drawn=drawInteriorView(plan,app.view.canvas);
        else {
            int room=findSpace(plan,app.room.id);
            drawn=room>=0 && drawModel(plan,plan.spaces[room].floor,app.room.outside ? app.modelView : FloorCutaway);
        }
    } else if (type==ModelImage) {
        double zoom=app.modelZoom;
        Point offset=app.modelOffset;
        app.modelZoom=1;app.modelOffset={};
        app.view.canvas={0,117,1500,846};
        fill({0,0,1500,1060},paper);
        ModelView mode=app.model ? app.modelView : FloorCutaway;
        drawn=drawModel(app.plan,app.level,mode);
        app.modelZoom=zoom;app.modelOffset=offset;
        char description[64];
        if (mode==StreetView) snprintf(description,sizeof(description),"Street view");
        else if (mode==HouseExterior) snprintf(description,sizeof(description),"Exterior concept");
        else if (mode==FloorStack) snprintf(description,sizeof(description),"3D view   /   All floors");
        else if (flat(app.plan.plot)) snprintf(description,sizeof(description),"3D view");
        else {
            char floor[48];
            floorTitle(floor,sizeof(floor),app.level);
            snprintf(description,sizeof(description),"3D view   /   %s",floor);
        }
        pageTitle(description,1,false);
    } else drawFloors(false);
    endPrint(state);
    bool ok=drawn && cairo_status(pen)==CAIRO_STATUS_SUCCESS;
    cairo_destroy(pen);
    pen=previous;
    if (!pdf) ok=ok && cairo_surface_write_to_png_stream(out,writeBytes,file)==CAIRO_STATUS_SUCCESS;
    cairo_surface_finish(out);
    ok=ok && cairo_surface_status(out)==CAIRO_STATUS_SUCCESS;
    cairo_surface_destroy(out);
    return ok;
}
