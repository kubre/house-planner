#pragma once

#include "planner.h"

void drawTouch(double width, double height);
void touchStart(Point p);
void touchMove(Point p);
void touchEnd(Point p);
void cancelTouch();
bool touchBack();
void touchPinch(Point center, double scale, Point movement);
void touchSecondFinger(Point p, bool down);
bool advanceTouch(double seconds);
