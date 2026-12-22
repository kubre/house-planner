#pragma once

#include "plan.h"
#include <cairo.h>

using Color = unsigned;
constexpr Color paper = 0xffffff;
constexpr Color ink = 0x202e39;
constexpr Color muted = 0x596b78;
constexpr Color edge = 0xd3dbe0;
constexpr Color pine = 0x006b78;
constexpr Color mint = 0xe0f1f3;
constexpr Color warning = 0xae4e20;
constexpr Color canvas = 0xf1f4f6;
constexpr Color graphite = 0x202c37;
constexpr Color highlight = 0x69d8ce;
constexpr double pi = 3.141592653589793;
extern cairo_t *pen;
constexpr double pageWidthMillimetres=420;
constexpr double pointsPerMillimetre=72/25.4;
constexpr double drawingUnitsPerFoot=1500*304.8/pageWidthMillimetres;

enum Icon {
    NoIcon, PlotIcon, SpacesIcon, ArrowIcon, HandIcon, AddIcon, MinusIcon, FitIcon,
    UndoIcon, RedoIcon, ExportIcon, FloorIcon, CheckIcon, LockIcon, CloseIcon,
    TrashIcon, RotateIcon, LinkIcon, GridIcon, CubeIcon, PencilIcon, CopyIcon,
    ChevronIcon, MoreIcon, SaveIcon, EyeIcon, NorthIcon, HomeIcon, FileIcon, LandIcon, MarginIcon, StairIcon, RoadIcon, SunIcon, DuskIcon, MoonIcon, RulerIcon,
    CameraIcon, SoundIcon
};

void color(Color c, double opacity = 1);
void fill(Rect r, Color c, double radius = 0, double opacity = 1);
void border(Rect r, Color c, double weight = 1, double radius = 0, double opacity = 1);
void clip(Rect r, double radius = 0);
void line(double x1, double y1, double x2, double y2, Color c, double weight = 1, double opacity = 1);
void circle(double x, double y, double radius, Color c, double opacity = 1);
void ring(double x, double y, double radius, Color c, double weight = 1);
void poly(const Point *points, int count, Color c, double weight = 0, double opacity = 1);
void dash(double length = 0, double gap = 0);
void card(Rect r, double radius = 10);
void icon(Icon type, double x, double y, Color c, double size = 18);
void label(const char *value, double x, double y, double size = 14, Color c = ink, bool bold = false, double align = 0, double maxWidth = 0);
double textWidth(const char *value, double size, bool bold = false);
void lengthText(char *text,int size,double feet,bool metric,int decimals=2);
void shortDistance(char *out,int size,double feet,bool metric);
void number(char *buffer, int length, double value, int decimals = 2);
void drawContents(const Plan &plan,const Space &room,Rect r,double scale);
void drawContents(Kind kind, Rect r, double scale, int turns, const Decor &decor={});
enum IconLayer { ApplicationIcon, IconBackground, IconForeground, IconMonochrome };
void drawMark(double x, double y, double size, IconLayer layer=ApplicationIcon);
