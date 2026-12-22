#include "drawing.h"

cairo_t *pen;

void color(Color c, double opacity) {
    cairo_set_source_rgba(pen, ((c>>16)&255)/255., ((c>>8)&255)/255., (c&255)/255., opacity);
}

static void path(Rect r, double radius) {
    if (radius <= 0) {
        cairo_rectangle(pen,r.x,r.y,r.w,r.h);
        return;
    }
    double d = fmin(radius, fmin(r.w,r.h)/2);
    cairo_new_sub_path(pen);
    cairo_arc(pen,right(r)-d,r.y+d,d,-pi/2,0);
    cairo_arc(pen,right(r)-d,bottom(r)-d,d,0,pi/2);
    cairo_arc(pen,r.x+d,bottom(r)-d,d,pi/2,pi);
    cairo_arc(pen,r.x+d,r.y+d,d,pi,pi*1.5);
    cairo_close_path(pen);
}

static void paint(Color c, double weight, double opacity) {
    color(c,opacity);
    if (weight > 0) {
        cairo_set_line_width(pen, weight);
        cairo_stroke(pen);
    } else cairo_fill(pen);
}

void fill(Rect r, Color c, double radius, double opacity) {
    path(r,radius);
    paint(c,0,opacity);
}

void border(Rect r, Color c, double weight, double radius, double opacity) {
    path(r,radius);
    paint(c,weight,opacity);
}

void clip(Rect r, double radius) {
    path(r,radius);
    cairo_clip(pen);
}

void line(double x1, double y1, double x2, double y2, Color c, double weight, double opacity) {
    cairo_move_to(pen,x1,y1);
    cairo_line_to(pen,x2,y2);
    paint(c,weight,opacity);
}

void circle(double x, double y, double radius, Color c, double opacity) {
    cairo_arc(pen,x,y,radius,0,2*pi);
    paint(c,0,opacity);
}

void ring(double x, double y, double radius, Color c, double weight) {
    cairo_arc(pen,x,y,radius,0,2*pi);
    paint(c,weight,1);
}

void poly(const Point *points, int count, Color c, double weight, double opacity) {
    cairo_move_to(pen,points[0].x,points[0].y);
    for (int i = 1; i < count; ++i) cairo_line_to(pen,points[i].x,points[i].y);
    cairo_close_path(pen);
    paint(c,weight,opacity);
}

void dash(double length, double gap) {
    double pattern[] = {length,gap};
    cairo_set_dash(pen,pattern,length > 0 ? 2 : 0,0);
}

void card(Rect r, double radius) {
    radius=fmin(radius,4);
    fill(r,paper,radius);
    border(r,edge,1,radius);
}

static void font(double size, bool bold) {
    #if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    extern cairo_font_face_t *typeface(bool bold);
    cairo_set_font_face(pen,typeface(bold));
    #else
    #ifdef __APPLE__
    const char *family = "Helvetica Neue";
    #else
    const char *family = "Liberation Sans";
    #endif
    cairo_select_font_face(pen, family, CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    #endif
    cairo_set_font_size(pen,size);
}

double textWidth(const char *value, double size, bool bold) {
    font(size,bold);
    cairo_text_extents_t metrics;
    cairo_text_extents(pen,value,&metrics);
    return metrics.x_advance;
}

void label(const char *value, double x, double y, double size, Color c, bool bold, double align, double maxWidth) {
    if (!value[0]) return;
    font(size,bold);
    if (align || maxWidth) {
        cairo_text_extents_t metrics;
        cairo_text_extents(pen,value,&metrics);
        if (maxWidth > 0 && metrics.x_advance > maxWidth) {
            size *= maxWidth / metrics.x_advance;
            cairo_set_font_size(pen,size);
            cairo_text_extents(pen,value,&metrics);
        }
        x -= metrics.x_advance * align;
    }
    color(c);
    double base=y+size*.34;
    cairo_matrix_t view;
    cairo_get_matrix(pen,&view);
    if (view.yx==0 && cairo_surface_get_type(cairo_get_target(pen))==CAIRO_SURFACE_TYPE_IMAGE)
        base=(round(view.yy*base+view.y0)-view.y0)/view.yy;
    cairo_move_to(pen,x,base);
    cairo_show_text(pen,value);
    cairo_new_path(pen);
}

void number(char *buffer, int length, double value, int decimals) {
    snprintf(buffer,length,"%.*f",decimals,value);
    if (strchr(buffer,'.')) {
        int n = (int)strlen(buffer);
        while (n && buffer[n-1] == '0') buffer[--n] = 0;
        if (n && buffer[n-1] == '.') buffer[--n] = 0;
    }
}

void drawMark(double x,double y,double size,IconLayer layer) {
    cairo_save(pen);
    cairo_translate(pen,x,y);
    cairo_scale(pen,size/1024,size/1024);
    if (layer==ApplicationIcon || layer==IconBackground) {
        cairo_save(pen);
        if (layer==ApplicationIcon) clip({96,96,832,832},188);
        else clip({0,0,1024,1024});
        cairo_pattern_t *gradient=cairo_pattern_create_linear(155,100,844,927);
        cairo_pattern_add_color_stop_rgb(gradient,0,.15,.57,.454);
        cairo_pattern_add_color_stop_rgb(gradient,1,.019,.275,.223);
        cairo_set_source(pen,gradient);
        cairo_paint(pen);
        cairo_pattern_destroy(gradient);
        if (size>=64) {
            for (int i=96;i<1024;i+=104) {
                line(i,0,i,1024,paper,2,.065);
                line(0,i,1024,i,paper,2,.065);
            }
        }
        if (layer==ApplicationIcon) {
            Point shadow[]={{202,755},{441,222},{613,222},{1055,589},{1055,1050},{510,1050}};
            poly(shadow,6,0x032e24,0,.26);
        }
        cairo_restore(pen);
        if (layer==ApplicationIcon) border({101,101,822,822},paper,size<64 ? 16 : 6,184,.28);
    }
    if (layer!=IconBackground) {
        if (layer!=ApplicationIcon) {
            cairo_translate(pen,128,137);
            cairo_scale(pen,.75,.75);
        }
        bool mask=layer==IconMonochrome;
        Point front[]={{202,404},{435,222},{666,404},{666,756},{516,756},{516,476},{435,415},{353,476},{353,756},{202,756}};
        Point side[]={{704,446},{821,446},{821,683},{704,756}};
        Point roof[]={{493,222},{613,222},{835,404},{714,404}};
        poly(front,10,mask ? paper : 0xfffef4);
        poly(side,4,mask ? paper : 0xace3be);
        poly(roof,4,mask ? paper : 0xf6cd87);
    }
    cairo_restore(pen);
}

void icon(Icon type, double x, double y, Color c, double size) {
    if (type == NoIcon) return;
    cairo_save(pen);
    cairo_translate(pen,x-size*.5,y-size*.5);
    cairo_scale(pen,size/24,size/24);
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_ROUND);
    double w = 1.85;
    auto segment = [=](double x1, double y1, double x2, double y2) { line(x1,y1,x2,y2,c,w); };
    switch(type) {
        case SunIcon:
            ring(12,12,5,c,w);
            for (int i=0;i<8;++i) {
                segment(12,1,12,4);
                cairo_translate(pen,12,12);cairo_rotate(pen,pi*.25);cairo_translate(pen,-12,-12);
            }
            break;
        case DuskIcon:
            cairo_arc(pen,12,15,6,pi,2*pi);paint(c,w,1);
            segment(2,15,22,15);segment(5,19,19,19);
            segment(12,3,12,6);segment(3,6,5,8);segment(19,8,21,6);break;
        case MoonIcon:
            cairo_move_to(pen,15,3);
            cairo_curve_to(pen,1,0,0,20,12,21);
            cairo_curve_to(pen,17,21,20,18,21,15);
            cairo_curve_to(pen,13,18,9,8,15,3);
            paint(c,w,1);break;
        case RulerIcon:
            cairo_translate(pen,12,12);cairo_rotate(pen,-pi*.25);
            border({-11,-4.5,22,9},c,1.75,1);
            for (int i=-2;i<=2;++i) segment(i*3.5,-4.5,i*3.5,i%2 ? -2 : .1);
            break;
        case RoadIcon:
            segment(3,20,8,4);segment(21,20,16,4);
            segment(12,18,12,21);segment(12,11,12,14);segment(12,4,12,7);break;
        case StairIcon:
            segment(2,20,7,20);segment(7,20,7,15);segment(7,15,12,15);segment(12,15,12,10);
            segment(12,10,17,10);segment(17,10,17,5);segment(17,5,22,5);break;
        case LandIcon: {
            Point shape[]={{3,8},{17,4},{21,17},{6,20}};
            poly(shape,4,c,1.7);
            for (Point point:shape) {circle(point.x,point.y,2.5,c);circle(point.x,point.y,1,paper);}
            break;
        }
        case MarginIcon:
            border({2.5,3.5,19,17},c,1.6,2);
            dash(2.7,3.6);border({6.5,7.5,11,9},c,1.5);dash();
            break;
        case PlotIcon:
            border({4,4,16,16},c,w,1);
            segment(13,4,13,12); segment(4,14,9,14); segment(13,12,20,12);
            break;
        case SpacesIcon: case GridIcon:
            for (int i = 0; i < 4; ++i) border({3.+(i%2)*10,3.+(i/2)*10,7,7},c,w,1.5);
            break;
        case ArrowIcon: {
            Point points[] = {{5,3},{20,13},{13,14},{10,21}};
            poly(points,4,c,1.8); break;
        }
        case HandIcon:
            cairo_move_to(pen,7,13); cairo_line_to(pen,7,6);
            cairo_curve_to(pen,7,3,10,3,10,6); cairo_line_to(pen,10,11);
            cairo_line_to(pen,10,4); cairo_curve_to(pen,10,1.5,13,1.5,13,4);
            cairo_line_to(pen,13,11); cairo_line_to(pen,13,5);
            cairo_curve_to(pen,13,2.5,16,2.5,16,5); cairo_line_to(pen,16,12);
            cairo_line_to(pen,16,8); cairo_curve_to(pen,16,5,19,5,19,8);
            cairo_line_to(pen,19,15); cairo_curve_to(pen,19,23,11,23,8,19);
            cairo_line_to(pen,3,12); cairo_curve_to(pen,2,10,4,9,7,13);
            paint(c,w,1); break;
        case AddIcon: segment(12,5,12,19); segment(5,12,19,12); break;
        case MinusIcon: segment(5,12,19,12); break;
        case FitIcon:
            for (int i = 0; i < 4; ++i) {
                segment(4,9,4,4); segment(4,4,9,4);
                cairo_translate(pen,24,0); cairo_rotate(pen,pi/2);
            }
            break;
        case UndoIcon: case RedoIcon:
            if (type == RedoIcon) { cairo_translate(pen,24,0); cairo_scale(pen,-1,1); }
            segment(4,9,9,4); segment(4,9,9,14);
            cairo_move_to(pen,4,9); cairo_line_to(pen,14,9);
            cairo_curve_to(pen,19,9,21,12,20,18); paint(c,w,1); break;
        case ExportIcon:
            segment(12,3,12,15); segment(7,8,12,3); segment(17,8,12,3);
            segment(4,14,4,20); segment(4,20,20,20); segment(20,14,20,20); break;
        case SoundIcon: {
            Point speaker[]={{3,9},{7,9},{12,4},{12,20},{7,15},{3,15}};
            poly(speaker,6,c,w);
            cairo_arc(pen,12,12,5,-.8,.8); paint(c,w,1);
            cairo_arc(pen,12,12,9,-.8,.8); paint(c,w,1);
            break;
        }
        case CameraIcon: {
            Point body[]={{2,7},{7,7},{9,4},{15,4},{17,7},{22,7},{22,20},{2,20}};
            poly(body,8,c,w);
            ring(12,13,4,c,w);
            circle(19,10,.95,c);
            break;
        }
        case FloorIcon: {
            Point points[] = {{2,8},{12,3},{22,8},{12,13}};
            poly(points,4,c,w); segment(2,12,12,17); segment(12,17,22,12);
            segment(2,16,12,21); segment(12,21,22,16); break;
        }
        case CheckIcon: segment(4,12,9,17); segment(9,17,20,6); break;
        case LockIcon:
            border({5,10,14,11},c,w,2);
            cairo_arc(pen,12,9,4,pi,pi*2); paint(c,w,1);
            segment(8,9,8,10); segment(16,9,16,10); segment(12,14,12,16); break;
        case CloseIcon: segment(6,6,18,18); segment(18,6,6,18); break;
        case TrashIcon:
            segment(4,6,20,6); segment(9,3,15,3); segment(6,7,7,20); segment(7,20,17,20);
            segment(17,20,18,7); segment(10,10,10,16); segment(14,10,14,16); break;
        case RotateIcon:
            cairo_arc(pen,12,12,8,-pi*.77,pi*.97); paint(c,w,1);
            segment(5,3,5,8); segment(5,8,10,8); break;
        case LinkIcon:
            cairo_translate(pen,12,12); cairo_rotate(pen,-pi*.25);
            border({-11,-4,9,8},c,w,3); border({2,-4,9,8},c,w,3); segment(-5,0,5,0); break;
        case CubeIcon: {
            Point points[] = {{12,2},{21,7},{21,17},{12,22},{3,17},{3,7}};
            poly(points,6,c,w); segment(3,7,12,12); segment(12,12,21,7); segment(12,12,12,22); break;
        }
        case PencilIcon: {
            Point points[] = {{4,20},{5,15},{17,3},{21,7},{9,19}};
            poly(points,5,c,w); segment(14,6,18,10); break;
        }
        case CopyIcon: border({8,8,13,13},c,w,2); segment(3,15,3,3); segment(3,3,15,3); break;
        case ChevronIcon: segment(6,9,12,15); segment(12,15,18,9); break;
        case MoreIcon: for (int i = 5; i <= 19; i += 7) circle(i,12,1.7,c); break;
        case SaveIcon: border({4,4,16,16},c,w,2); border({8,4,8,6},c,w); border({8,14,8,6},c,w); break;
        case EyeIcon:
            cairo_move_to(pen,2,12); cairo_curve_to(pen,7,3,17,3,22,12);
            cairo_curve_to(pen,17,21,7,21,2,12); paint(c,w,1); ring(12,12,3,c,w); break;
        case NorthIcon: {
            Point points[] = {{12,1},{20,22},{12,17},{4,22}};
            poly(points,4,c,w); poly(points,3,c); break;
        }
        case HomeIcon: segment(2,11,12,3); segment(12,3,22,11); border({6,10,12,11},c,w); break;
        case FileIcon: border({5,3,14,18},c,w,2); segment(9,9,15,9); segment(9,13,15,13); break;
        default: break;
    }
    cairo_restore(pen);
}

void shortDistance(char *out,int size,double feet,bool metric) {
    if (metric) {snprintf(out,size,"%.0f mm",feet*304.8);return;}
    int ticks=(int)round(fmax(0,feet)*96);
    int inches=ticks/8;
    constexpr const char *fraction[]={"","⅛","¼","⅜","½","⅝","¾","⅞"};
    if (inches>=12) snprintf(out,size,"%d′ %d%s″",inches/12,inches%12,fraction[ticks%8]);
    else if (inches || !ticks) snprintf(out,size,"%d%s″",inches,fraction[ticks%8]);
    else snprintf(out,size,"%s″",fraction[ticks%8]);
}

void squareText(char *text,int size,double squareFeet,bool metric) {
    char value[36];
    number(value,sizeof(value),squareFeet*(metric ? metresPerFoot*metresPerFoot : 1),metric || squareFeet<9.95 ? 1 : 0);
    snprintf(text,size,"%s %s",value,metric ? "m²" : "ft²");
}

void lengthText(char *text,int size,double feet,bool metric,int decimals) {
    if (metric) {
        char value[32];
        number(value,sizeof(value),feet*metresPerFoot,decimals);
        snprintf(text,size,"%s m",value);
    } else if (fabs(feet-round(feet))<1/192.) snprintf(text,size,"%.0f ft",round(fabs(feet)));
    else shortDistance(text,size,feet,false);
}
