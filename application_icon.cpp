#include "drawing.h"

static void drawIcon() {
    for (int i=12;i>0;--i)
        fill({96.-i,108.+i,832.+2*i,832.+i},0x0b2c22,193+i,.015);
    fill({96,96,832,832},0x106b57,188);
    cairo_save(pen);
    clip({96,96,832,832},188);
    cairo_pattern_t *gradient=cairo_pattern_create_linear(155,100,844,927);
    cairo_pattern_add_color_stop_rgb(gradient,0,.15,.57,.454);
    cairo_pattern_add_color_stop_rgb(gradient,1,.019,.275,.223);
    cairo_set_source(pen,gradient);cairo_paint(pen);cairo_pattern_destroy(gradient);
    for (int i=0;i<=8;++i) {
        line(96+i*104,96,96+i*104,928,paper,2,.065);
        line(96,96+i*104,928,96+i*104,paper,2,.065);
    }
    Point shadow[]={{202,755},{441,222},{613,222},{1055,589},{1055,1050},{510,1050}};
    poly(shadow,6,0x032e24,0,.26);
    Point roof[]={{202,404},{435,222},{666,404},{666,756},{516,756},{516,476},{435,415},{353,476},{353,756},{202,756}};
    Point side[]={{704,446},{821,446},{821,683},{704,756}};
    Point top[]={{493,222},{613,222},{835,404},{714,404}};
    poly(roof,10,0xfffef4);
    poly(side,4,0xace3be);
    poly(top,4,0xf6cd87);
    cairo_restore(pen);
    border({99,99,826,826},paper,6,186,.23);
}

static bool length(FILE *file, long value) {
    unsigned char bytes[4];
    for (int i=0;i<4;++i) bytes[i]=(unsigned char)(value>>(24-8*i));
    return fwrite(bytes,1,4,file)==4;
}

static cairo_status_t writeBytes(void *file, const unsigned char *data, unsigned size) {
    return fwrite(data,1,size,(FILE *)file)==size ? CAIRO_STATUS_SUCCESS : CAIRO_STATUS_WRITE_ERROR;
}

int main(int argc, char **argv) {
    if (argc!=2) return 1;
    if (strstr(argv[1],".png")) {
        cairo_surface_t *out=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,256,256);
        pen=cairo_create(out);
        cairo_scale(pen,.25,.25);
        drawIcon();
        cairo_destroy(pen);
        bool ok=cairo_surface_write_to_png(out,argv[1])==CAIRO_STATUS_SUCCESS;
        cairo_surface_destroy(out);
        return ok ? 0 : 1;
    }
    FILE *file=fopen(argv[1],"wb");
    if (!file) return 1;
    fwrite("icns",1,4,file);length(file,0);
    const char *chunk[]={"icp4","icp5","icp6","ic07","ic08","ic09","ic10"};
    for (int i=0;i<7;++i) {
        int size=16<<i;
        cairo_surface_t *out=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,size,size);
        pen=cairo_create(out);
        cairo_scale(pen,size/1024.,size/1024.);
        drawIcon();
        cairo_destroy(pen);
        long start=ftell(file);
        fwrite(chunk[i],1,4,file);length(file,0);
        if (cairo_surface_write_to_png_stream(out,writeBytes,file)!=CAIRO_STATUS_SUCCESS) return 1;
        cairo_surface_destroy(out);
        long end=ftell(file);
        fseek(file,start+4,SEEK_SET);length(file,end-start);fseek(file,end,SEEK_SET);
    }
    long total=ftell(file);
    fseek(file,4,SEEK_SET);
    bool ok=length(file,total) && !ferror(file);
    return fclose(file)==0 && ok ? 0 : 1;
}
