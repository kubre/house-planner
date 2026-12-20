#pragma once

#include "planner.h"

enum PointerShape {
    DefaultPointer, LinkPointer, TextPointer, MovePointer, CrossPointer,
    HorizontalResize, VerticalResize, RisingResize, FallingResize
};

enum SpecialKey {
    BackspaceKey=8, TabKey=9, EnterKey=13, EscapeKey=27, DeleteKey=127,
    LeftKey=256, RightKey, PageUpKey, PageDownKey
};

PointerShape pointerShape();
void keyPress(int code,bool command,bool shift,bool repeat);
void scrollView(Point p,double amount);
int updateHover();
