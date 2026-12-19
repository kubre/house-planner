#pragma once

#include "drawing.h"

void block(double x, double y, double z, double w, double d, double h, Color material, double radius=0);
void ellipsoid(double x, double y, double z, double rx, double ry, double rz, Color material, int sides=10);
void cylinder(double x, double y, double z, double radius, double height, Color material);
void shadow(double x, double y, double z, double w, double d, double strength=.18);
void treeShadow(double x, double y, double radius);
void furnishModel(Kind kind, double width, double depth);
void modelTree(double x, double y, double radius, int variant);
constexpr double storeyHeight=10;
void modelOrigin(Rect bounds, int turn, double height);
void exteriorRoom(const Plan &plan, const Space &room, int highest, const Opening *entry);
