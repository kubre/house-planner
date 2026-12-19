#include "planner.h"
#include <unistd.h>

char saveDirectory[1024];

bool savePlan(const char *file, const Plan &plan) {
    char path[1400];
    if (snprintf(path,sizeof(path),"%s.tmp",file) >= (int)sizeof(path)) return false;
    FILE *out = fopen(path,"w");
    if (!out) return false;
    bool ok = writePlan(out,plan) && !fflush(out);
    if (fclose(out)) ok = false;
    return ok && rename(path,file)==0;
}

bool writePlan(FILE *out, const Plan &plan) {
    const Plot &p = plan.plot;
    fprintf(out,"HousePlanner 2\n%s\n",plan.name);
    fprintf(out,"%.17g %.17g %.17g %.17g %.17g %.17g %d %.17g %.17g %d\n",
        p.area,p.width,p.front,p.back,p.left,p.right,(int)p.shape,p.cutWidth,p.cutDepth,p.corner);
    fprintf(out,"%d %d %d %d %d\n",plan.metric,plan.floors,plan.nextId,plan.count,plan.linkCount);
    for (int i=0;i<plan.count;++i) {
        const Space &s = plan.spaces[i];
        Rect r = s.bounds;
        fprintf(out,"%d %d %d %.17g %.17g %.17g %.17g %d|%s\n",
                s.id,s.floor,(int)s.kind,r.x,r.y,r.w,r.h,s.turns,s.name);
    }
    for (int i=0;i<plan.linkCount;++i) fprintf(out,"%d %d %d\n",plan.links[i].a,plan.links[i].b,plan.links[i].automatic);
    return !ferror(out);
}

bool readPlan(FILE *in, Plan &plan) {
    plan={};
    int version;
    if (fscanf(in," HousePlanner %d\n",&version)!=1 || version<1 || version>2) return false;
    if (!fgets(plan.name,sizeof(plan.name),in)) return false;
    plan.name[strcspn(plan.name,"\r\n")]=0;
    Plot p = {};
    int shape, metric;
    if (fscanf(in,"%lf %lf %lf %lf %lf %lf %d %lf %lf %d",&p.area,&p.width,&p.front,&p.back,
        &p.left,&p.right,&shape,&p.cutWidth,&p.cutDepth,&p.corner)!=10 || shape<0 || shape>2) return false;
    p.shape = (Shape)shape;
    plan.plot = p;
    if (!changePlot(plan,p)) return false;
    int count, links;
    if (fscanf(in,"%d %d %d %d %d",&metric,&plan.floors,&plan.nextId,&count,&links)!=5 ||
        plan.floors<1 || plan.floors>floorLimit || plan.nextId<1 || plan.nextId>100000000 ||
        count<0 || count>spaceLimit || links<0 || links>linkLimit) return false;
    plan.metric = metric!=0;
    for (int i=0;i<count;++i) {
        Space s = {};
        int kind;
        Rect &r = s.bounds;
        if (fscanf(in,"%d %d %d %lf %lf %lf %lf %d",&s.id,&s.floor,&kind,&r.x,&r.y,&r.w,&r.h,&s.turns)!=8 ||
            fgetc(in)!='|' || !fgets(s.name,sizeof(s.name),in)) return false;
        s.name[strcspn(s.name,"\r\n")]=0;
        if (s.floor<0 || s.floor>=plan.floors || kind<0 || kind>=kindCount || s.id<=0 || s.id>=plan.nextId ||
            s.turns<0 || s.turns>3 || findSpace(plan,s.id)>=0 || !isfinite(r.x) || !isfinite(r.y) ||
            !fits(plan,s.floor,r)) return false;
        s.kind = (Kind)kind;
        plan.spaces[plan.count++] = s;
    }
    for (int i=0;i<links;++i) {
        int a,b,automatic=0;
        if (fscanf(in,"%d %d",&a,&b)!=2 || (version==2 && fscanf(in,"%d",&automatic)!=1) ||
            linked(plan,a,b) || !toggleLink(plan,a,b,automatic!=0)) return false;
    }
    return true;
}

bool loadPlan(const char *file, Plan &plan) {
    FILE *in = fopen(file,"r");
    if (!in) return false;
    Plan loaded = {};
    bool ok = readPlan(in,loaded);
    fclose(in);
    if (ok) plan = loaded;
    return ok;
}

void autosave() {
    if (!saveDirectory[0]) return;
    char file[1200];
    snprintf(file,sizeof(file),"%sCurrent.house",saveDirectory);
    app.saved = savePlan(file,app.plan);
    if (!app.saved) notify("Could not save this edit. Check available disk space.",true);
}
