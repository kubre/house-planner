#include "plan.h"

const SpaceType types[kindCount] = {
    {"Garden", 14, 15, 0xd8e8c4, 0x3b643f},
    {"Parking", 10, 18, 0xe2e6e8, 0x455666},
    {"Hall", 16, 14, 0xf6e5c9, 0x80572e},
    {"Stairs", 7, 12, 0xeee6dc, 0x725941},
    {"Bedroom", 12, 12, 0xecdcd7, 0x874f45},
    {"Kitchen", 10, 11, 0xe0e8d9, 0x4b694e},
    {"Bath", 7, 8, 0xd5e8ed, 0x396276},
    {"Dining", 11, 10, 0xf3e7cc, 0x80572e},
    {"Office", 10, 10, 0xe4dfed, 0x624e80},
    {"Balcony", 10, 5, 0xe6e9da, 0x576848},
    {"Utility", 7, 6, 0xdce5e4, 0x455d62},
    {"Passage", 4, 10, 0xeeeae2, 0x635c4d},
    {"Other", 10, 10, 0xf0e4d7, 0x725941}
};

double unit(const Plan &plan) { return plan.metric ? metresPerFoot : 1; }
double squareUnit(const Plan &plan) { double scale = unit(plan); return scale * scale; }

double depth(Plot p) {
    double fraction = p.shape == Taper ? 1 - p.cutWidth * .5 : p.shape == Corner ? 1 - p.cutWidth * p.cutDepth : 1;
    return p.area / (p.width * fraction);
}

Rect envelope(Plot p) {
    return {p.left, p.back, p.width - p.left - p.right, depth(p) - p.front - p.back};
}

static double taperOffset(Plot p, double y) {
    double slope = p.width * p.cutWidth * .5 / depth(p);
    return (depth(p) - y) * slope;
}

static Rect taperSpan(Plot p, double y) {
    double factor = hypot(1, taperOffset(p, 0) / depth(p));
    double x = taperOffset(p, y);
    return {x + p.left * factor, y, p.width - 2*x - (p.left + p.right)*factor, 0};
}

static Point notch(Plot p) {
    return {p.width*(1-p.cutWidth) - p.right, depth(p)*p.cutDepth + p.back};
}

int outline(Plot p, bool inner, Point *points) {
    Rect r = inner ? envelope(p) : Rect{0, 0, p.width, depth(p)};
    if (!inner) p.left = p.right = p.front = p.back = 0;
    if (p.shape == Corner) {
        Point c = notch(p);
        points[0] = {r.x, r.y};
        points[1] = {c.x, r.y};
        points[2] = c;
        points[3] = {right(r), c.y};
        points[4] = {right(r), bottom(r)};
        points[5] = {r.x, bottom(r)};
        return 6;
    }
    Rect top = p.shape == Taper ? taperSpan(p, r.y) : r;
    Rect base = p.shape == Taper ? taperSpan(p, bottom(r)) : r;
    points[0] = {top.x, r.y};
    points[1] = {right(top), r.y};
    points[2] = {right(base), bottom(r)};
    points[3] = {base.x, bottom(r)};
    return 4;
}

double buildableArea(Plot p) {
    Point points[6];
    int n = outline(p, true, points);
    double sum = 0;
    for (int i = 0; i < n; ++i) {
        Point a = points[i], b = points[(i+1)%n];
        sum += a.x * b.y - b.x * a.y;
    }
    return .5 * sum;
}

Rect layout(Plot p) {
    Rect r = envelope(p);
    if (p.shape == Corner) {
        Point c = notch(p);
        Rect tall = {r.x, r.y, c.x - r.x, r.h};
        Rect wide = {r.x, c.y, r.w, bottom(r) - c.y};
        return area(tall) > area(wide) ? tall : wide;
    }
    if (p.shape == Taper) {
        Rect span = taperSpan(p, r.y);
        return {span.x, r.y, span.w, r.h};
    }
    return r;
}

bool overlaps(Rect a, Rect b) {
    return a.x < right(b)-epsilon && right(a) > b.x+epsilon && a.y < bottom(b)-epsilon && bottom(a) > b.y+epsilon;
}

static bool inside(Plot p, Rect rect) {
    Rect r = envelope(p);
    if (rect.y < r.y-epsilon || bottom(rect) > bottom(r)+epsilon) return false;
    if (p.shape == Taper) r = taperSpan(p, rect.y);
    if (rect.x < r.x-epsilon || right(rect) > right(r)+epsilon) return false;
    if (p.shape == Corner) {
        Point c = notch(p);
        if (right(rect) > c.x+epsilon && rect.y < c.y-epsilon) return false;
    }
    return rect.w >= 1-epsilon && rect.h >= 1-epsilon;
}

bool fits(const Plan &plan, int floor, Rect rect, int except) {
    if (!inside(plan.plot, rect)) return false;
    for (int i = 0; i < plan.count; ++i) {
        const Space &s = plan.spaces[i];
        if (s.id != except && s.floor == floor && overlaps(rect, s.bounds)) return false;
    }
    return true;
}

bool changePlot(Plan &plan, Plot p) {
    if (!(p.area >= 25 && p.area <= 10000000 && p.width >= 3 && p.width <= 10000 &&
          p.cutWidth >= .05 && p.cutWidth <= .8 && p.cutDepth >= .05 && p.cutDepth <= .8 &&
          depth(p) >= 3 && depth(p) <= 10000 && p.front >= 0 && p.back >= 0 && p.left >= 0 && p.right >= 0)) return false;
    Rect next = layout(p);
    if (next.w < 1 || next.h < 1) return false;
    if (p.shape == Corner && (notch(p).x < p.left + 1 || notch(p).y > depth(p)-p.front-1)) return false;
    Rect old = layout(plan.plot);
    Rect revised[spaceLimit];
    for (int i = 0; i < plan.count; ++i) {
        Rect r = plan.spaces[i].bounds;
        old.x = fmin(old.x, r.x);
        old.y = fmin(old.y, r.y);
    }
    for (int i = 0; i < plan.count; ++i) {
        Rect r = plan.spaces[i].bounds;
        old.w = fmax(old.w, right(r)-old.x);
        old.h = fmax(old.h, bottom(r)-old.y);
    }
    double sx = next.w/old.w, sy = next.h/old.h;
    for (int i = 0; i < plan.count; ++i) {
        Rect r = plan.spaces[i].bounds;
        revised[i] = {next.x + (r.x-old.x)*sx, next.y + (r.y-old.y)*sy, r.w*sx, r.h*sy};
        if (!inside(p, revised[i])) return false;
    }
    plan.plot = p;
    for (int i = 0; i < plan.count; ++i) plan.spaces[i].bounds = revised[i];
    return true;
}

int findSpace(const Plan &plan, int id) {
    for (int i = 0; i < plan.count; ++i) if (plan.spaces[i].id == id) return i;
    return -1;
}

int addSpace(Plan &plan, int floor, Kind kind, Rect bounds) {
    if (plan.count == spaceLimit || floor < 0 || floor >= plan.floors || !fits(plan,floor,bounds)) return 0;
    Space &s = plan.spaces[plan.count++];
    s = {plan.nextId++, floor, kind, bounds, 0, {}};
    return s.id;
}

bool placeSpace(const Plan &plan, int floor, double width, double height, Rect &result) {
    Rect r = envelope(plan.plot);
    double xs[spaceLimit+3] = {r.x, right(r)-width, layout(plan.plot).x};
    double ys[spaceLimit+3] = {r.y, bottom(r)-height, layout(plan.plot).y};
    int count = 3;
    for (int i = 0; i < plan.count; ++i) {
        const Space &s = plan.spaces[i];
        if (s.floor == floor) {
            xs[count] = right(s.bounds);
            ys[count++] = bottom(s.bounds);
        }
    }
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < count; ++j) {
            Rect candidate = {xs[j], ys[i], width, height};
            if (fits(plan, floor, candidate)) {
                result = candidate;
                return true;
            }
        }
    }
    return false;
}

void removeSpace(Plan &plan, int id) {
    int index = findSpace(plan, id);
    if (index < 0) return;
    --plan.count;
    memmove(plan.spaces+index, plan.spaces+index+1, sizeof(Space)*(plan.count-index));
    for (int i = plan.linkCount-1; i >= 0; --i) {
        Link link = plan.links[i];
        if (link.a == id || link.b == id) plan.links[i] = plan.links[--plan.linkCount];
    }
}

static int linkIndex(const Plan &plan, int a, int b) {
    for (int i = 0; i < plan.linkCount; ++i) {
        Link link = plan.links[i];
        if ((link.a == a && link.b == b) || (link.a == b && link.b == a)) return i;
    }
    return -1;
}

bool linked(const Plan &plan, int a, int b) { return linkIndex(plan, a, b) >= 0; }

bool toggleLink(Plan &plan, int a, int b) {
    int index = linkIndex(plan, a, b);
    if (index >= 0) {
        plan.links[index] = plan.links[--plan.linkCount];
        return true;
    }
    if (plan.linkCount == linkLimit || a == b || findSpace(plan,a)<0 || findSpace(plan,b)<0) return false;
    plan.links[plan.linkCount++] = {a,b};
    return true;
}

void starterPlan(Plan &plan) {
    plan = {};
    plan.plot = {2400,60,6,4,4,4,Rectangle,.3,.35,0};
    plan.floors = 2;
    plan.nextId = 1;
    snprintf(plan.name,sizeof(plan.name),"My home");
    int garden = addSpace(plan,0,Garden,{4,4,16,30});
    int hall = addSpace(plan,0,Hall,{20,4,21,18});
    int stairs = addSpace(plan,0,Stairs,{34,22,7,12});
    int parking = addSpace(plan,0,Parking,{41,14,15,20});
    int kitchen = addSpace(plan,0,Kitchen,{41,4,15,10});
    int bed = addSpace(plan,1,Bedroom,{4,4,16,18});
    int lounge = addSpace(plan,1,Hall,{20,4,21,18});
    int upper = addSpace(plan,1,Stairs,{34,22,7,12});
    int second = addSpace(plan,1,Bedroom,{41,4,15,18});
    int bath = addSpace(plan,1,Bath,{41,22,9,12});
    int balcony = addSpace(plan,1,Balcony,{4,22,30,8});
    toggleLink(plan,garden,hall);
    toggleLink(plan,hall,kitchen);
    toggleLink(plan,hall,stairs);
    toggleLink(plan,stairs,parking);
    toggleLink(plan,stairs,upper);
    toggleLink(plan,upper,lounge);
    toggleLink(plan,lounge,bed);
    toggleLink(plan,lounge,second);
    toggleLink(plan,lounge,balcony);
    toggleLink(plan,second,bath);
}
