#include "planner.h"
#include <cairo-pdf.h>

static void pageTitle(const char *title, int page, bool pdf) {
    drawMark(46,35,44);
    label(app.plan.name,104,56,28,ink,true,0,670);
    label(title,104,88,18,muted,true);
    double u=squareUnit(app.plan);
    char text[155];
    snprintf(text,sizeof(text),"Land  %.2f %s     /     Available for rooms  %.2f %s",
             app.plan.plot.area*u,areaUnit(),buildableArea(app.plan.plot)*u,areaUnit());
    label(text,1454,53,17,ink,true,1);
    Plot p=app.plan.plot;
    double scale=unit(app.plan);
    snprintf(text,sizeof(text),"Front  %.2f    Back  %.2f    Left  %.2f    Right  %.2f   %s",
             p.front*scale,p.back*scale,p.left*scale,p.right*scale,lengthUnit());
    label(text,1454,85,16,muted,false,1);
    line(46,989,1454,989,edge,1.5);
    label("Concept only. Confirm boundaries, access, structure and local rules with an architect.",46,1021,15,muted);
    if (pdf) {
        snprintf(text,sizeof(text),"House Planner     /     %02d",page);
        label(text,1454,1021,15,pine,true,1);
    } else label("House Planner",1454,1021,15,pine,true,1);
}

static void schedule(int page) {
    int row=0;
    for (int floor=0;floor<app.plan.floors;++floor) {
        for (int i=0;i<app.plan.spaces.count;++i) {
            const Space &s=app.plan.spaces[i];
            if (s.floor!=floor) continue;
            if (!row) {
                fill({0,0,1500,1060},paper);
                pageTitle("Room dimensions",++page,true);
                fill({46,142,1408,49},mint,9);
                label("Floor",69,166,17,pine,true);
                label("Space",321,166,17,pine,true);
                label("Width",927,166,17,pine,true,1);
                label("Depth",1156,166,17,pine,true,1);
                label("Area",1422,166,17,pine,true,1);
            }
            double y=217+row*47;
            label(levelName(floor),69,y,17,muted);
            circle(300,y,7,types[s.kind].ink);
            label(spaceName(s),321,y,17,ink,true,0,394);
            char value[62];
            snprintf(value,sizeof(value),"%.2f %s",s.bounds.w*unit(app.plan),lengthUnit());
            label(value,927,y,17,ink,false,1);
            snprintf(value,sizeof(value),"%.2f %s",s.bounds.h*unit(app.plan),lengthUnit());
            label(value,1156,y,17,ink,false,1);
            snprintf(value,sizeof(value),"%.2f %s",area(s.bounds)*squareUnit(app.plan),areaUnit());
            label(value,1422,y,17,ink,true,1);
            line(46,y+23,1454,y+23,edge);
            if (++row==16) {cairo_show_page(pen);row=0;}
        }
    }
    if (row) cairo_show_page(pen);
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

bool writeDrawing(FILE *file, FileType type) {
    if (type==Editable) return writePlan(file,app.plan);
    bool pdf=type==Document;
    cairo_surface_t *out=pdf ? cairo_pdf_surface_create_for_stream(writeBytes,file,1190.55,841.89) :
                              cairo_image_surface_create(CAIRO_FORMAT_ARGB32,3000,2120);
    if (pdf) {
        cairo_pdf_surface_set_metadata(out,CAIRO_PDF_METADATA_TITLE,app.plan.name);
        cairo_pdf_surface_set_metadata(out,CAIRO_PDF_METADATA_CREATOR,"House Planner");
    }
    cairo_t *previous=pen;
    pen=cairo_create(out);
    double factor=pdf ? 1190.55/1500. : 2;
    cairo_scale(pen,factor,factor);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_ROUND);
    View view=app.view;
    int level=app.level;
    Step step=app.step;
    FileType exporting=app.exporting;
    app.view.canvas={0,0,1500,1060};
    app.step=Rooms;
    app.exporting=type;
    int pages=pdf ? app.plan.floors : 1;
    bool drawn=true;
    if (type==ModelImage) {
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
        else snprintf(description,sizeof(description),"3D view   /   %s floor",levelName(app.level));
        pageTitle(description,1,false);
    } else for (int i=0;i<pages;++i) {
        if (pdf) app.level=i;
        drawPlan();
        char description[64];
        snprintf(description,sizeof(description),"%s floor",levelName(app.level));
        pageTitle(description,i+1,pdf);
        if (pdf) cairo_show_page(pen);
    }
    if (pdf) schedule(pages);
    app.view=view;app.level=level;app.step=step;app.exporting=exporting;
    bool ok=drawn && cairo_status(pen)==CAIRO_STATUS_SUCCESS;
    cairo_destroy(pen);
    pen=previous;
    if (!pdf) ok=ok && cairo_surface_write_to_png_stream(out,writeBytes,file)==CAIRO_STATUS_SUCCESS;
    cairo_surface_finish(out);
    ok=ok && cairo_surface_status(out)==CAIRO_STATUS_SUCCESS;
    cairo_surface_destroy(out);
    return ok;
}
