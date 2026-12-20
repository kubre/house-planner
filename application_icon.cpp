#include "drawing.h"

static cairo_surface_t *iconImage(int size,IconLayer layer) {
    cairo_surface_t *out=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,size,size);
    pen=cairo_create(out);
    drawMark(0,0,size,layer);
    cairo_destroy(pen);
    return out;
}

static bool length(FILE *file, long value) {
    unsigned char bytes[4];
    for (int i=0;i<4;++i) bytes[i]=(unsigned char)(value>>(24-8*i));
    return fwrite(bytes,1,4,file)==4;
}

static cairo_status_t writeBytes(void *file, const unsigned char *data, unsigned size) {
    return fwrite(data,1,size,(FILE *)file)==size ? CAIRO_STATUS_SUCCESS : CAIRO_STATUS_WRITE_ERROR;
}

static bool writeIcon(FILE *file) {
    if (fwrite("icns",1,4,file)!=4 || !length(file,0)) return false;
    const struct { const char *name; int pixels; } entries[]={
        {"icp4",16},{"ic11",32},{"icp5",32},{"ic12",64},{"ic07",128},
        {"ic13",256},{"ic08",256},{"ic14",512},{"ic09",512},{"ic10",1024}
    };
    for (auto entry:entries) {
        long start=ftell(file);
        if (start<0 || fwrite(entry.name,1,4,file)!=4 || !length(file,0)) return false;
        cairo_surface_t *out=iconImage(entry.pixels,ApplicationIcon);
        cairo_status_t result=cairo_surface_write_to_png_stream(out,writeBytes,file);
        cairo_surface_destroy(out);
        long end=ftell(file);
        if (result!=CAIRO_STATUS_SUCCESS || end<0 || fseek(file,start+4,SEEK_SET) ||
            !length(file,end-start) || fseek(file,end,SEEK_SET)) return false;
    }
    long total=ftell(file);
    return total>0 && fseek(file,4,SEEK_SET)==0 && length(file,total);
}

int main(int argc,char **argv) {
    if (argc<2 || argc>3) return 1;
    const char *suffix=strrchr(argv[1],'.');
    if (!suffix) return 1;
    if (!strcmp(suffix,".png")) {
        IconLayer layer=ApplicationIcon;
        if (argc==3) {
            if (!strcmp(argv[2],"foreground")) layer=IconForeground;
            else if (!strcmp(argv[2],"background")) layer=IconBackground;
            else if (!strcmp(argv[2],"monochrome")) layer=IconMonochrome;
            else return 1;
        }
        cairo_surface_t *out=iconImage(layer==ApplicationIcon ? 256 : 432,layer);
        bool ok=cairo_surface_write_to_png(out,argv[1])==CAIRO_STATUS_SUCCESS;
        cairo_surface_destroy(out);
        return ok ? 0 : 1;
    }
    if (strcmp(suffix,".icns") || argc!=2) return 1;
    FILE *file=fopen(argv[1],"wb");
    if (!file) return 1;
    bool ok=writeIcon(file);
    return fclose(file)==0 && ok ? 0 : 1;
}
