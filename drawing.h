#pragma once

#include "plan.h"
#include <cairo.h>

using Color = unsigned;
constexpr Color paper = 0xffffff;
constexpr Color ink = 0x20332f;
constexpr Color muted = 0x63746e;
constexpr Color edge = 0xdce3de;
constexpr Color pine = 0x116856;
constexpr Color mint = 0xe4f3ed;
constexpr Color warning = 0xb34e2c;
constexpr Color canvas = 0xf3f5f2;
constexpr double pi = 3.141592653589793;
extern cairo_t *pen;

enum Icon {
    NoIcon, PlotIcon, SpacesIcon, ArrowIcon, HandIcon, AddIcon, MinusIcon, FitIcon,
    UndoIcon, RedoIcon, ExportIcon, FloorIcon, CheckIcon, LockIcon, CloseIcon,
    TrashIcon, RotateIcon, LinkIcon, GridIcon, CubeIcon, PencilIcon, CopyIcon,
    ChevronIcon, MoreIcon, SaveIcon, EyeIcon, NorthIcon, HomeIcon, FileIcon, LandIcon, MarginIcon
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
void number(char *buffer, int length, double value, int decimals = 2);
void drawContents(Kind kind, Rect r, double scale, int turns);
void drawMark(double x, double y, double size);
