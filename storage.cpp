#include "planner.h"
#include "fittings.h"
#include <dirent.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

char saveDirectory[1024];

static bool writeFile(const char *file,const Plan &plan,bool version) {
    char path[1400];
    if (snprintf(path,sizeof(path),"%s.tmp",file) >= (int)sizeof(path)) return false;
    FILE *out = fopen(path,"w");
    if (!out) return false;
    bool ok = writePlan(out,plan) && !fflush(out);
    if (fclose(out)) ok = false;
    if (ok && version) {
        FILE *in=fopen(path,"r");
        Plan copy;
        ok=in && readPlan(in,copy);
        if (in) fclose(in);
    }
    if (!ok) {unlink(path);return false;}
#ifdef __EMSCRIPTEN__
    extern bool storeBrowserPlan(const char *file,const char *temporary);
    if (!storeBrowserPlan(file,path)) {unlink(path);return false;}
#endif
    if (rename(path,file)==0) return true;
    unlink(path);
    return false;
}

bool savePlan(const char *file,const Plan &plan) {
    return writeFile(file,plan,false);
}

bool writePlan(FILE *out, const Plan &plan) {
    if (minimumConflict(plan.plot)>=0 || !validProjections(plan)) return false;
    const Plot &p = plan.plot;
    int version=p.place || p.form ? 30 : hasBuildingLimits(p) ? 29 : p.setbackMode==EnforceSetbacks ? 27 : 28;
    fprintf(out,"HousePlanner %d\n%s\n",version,plan.name);
    if (version>=28) fprintf(out,"%d\n",p.setbackMode);
    if (version>=29) fprintf(out,"%.17g %.17g %.17g\n",p.coverLimit,p.ratioLimit,p.heightLimit);
    if (version>=30) fprintf(out,"%d %d\n",p.place,(int)p.form);
    fprintf(out,"%.17g %.17g %.17g %.17g %.17g %.17g %d %.17g %.17g %d\n",
        p.area,p.width,p.front,p.back,p.left,p.right,(int)p.shape,p.cutWidth,p.cutDepth,p.corner);
    fprintf(out,"%d %d %d %d %d\n",plan.metric,plan.floors,plan.nextId,plan.spaces.count,plan.links.count);
    HomeOptions o=plan.requirements;
    fprintf(out,"%d %d %d %d %d %d %d %d\n",(int)plan.mode,(int)o.ground,o.bedrooms,o.dining,o.office,o.balcony,o.mirrored,o.variant);
    const Appearance &style=plan.appearance;
    fprintf(out,"%d %d %d %d %d\n",style.finish,style.roof,o.floorCount,style.cladding,style.cover);
    fprintf(out,"%d %d %d %d %d\n",p.sides[0],p.sides[1],p.sides[2],p.sides[3],p.mainRoad);
    fprintf(out,"%.17g %.17g %d %d %d\n",p.sun.north,p.sun.latitude,p.sun.day,p.sun.minutes,p.sun.northSet);
    for (const Boundary &b:p.surroundings)
        fprintf(out,"%.17g %.17g %.17g %.17g %.17g %.17g %d %d %d %.17g %.17g %d %.17g %d %d %d\n",b.roadWidth,b.houseGap,b.houseHeight,
                b.plotMinimum,b.roadMinimum,b.houseMinimum,b.oppositeHouse,b.plotNumber,b.layoutEdge,
                b.plotDepth,b.approachWidth,b.estimatedApproach,b.bendOffset,b.estimatedBend,b.estimatedMinimum,b.closedEdge);
    const Entrance &entry=plan.entrance;
    fprintf(out,"%d %d %d %d %d %d\n",entry.mode,entry.room,entry.side,entry.position,entry.width,entry.style);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s = plan.spaces[i];
        Rect r = s.bounds;
        const Decor &style=s.decor;
        fprintf(out,"%d %d %d %.17g %.17g %.17g %.17g %d %d %d %d %d %d|%s\n",
                s.id,s.floor,(int)s.kind,r.x,r.y,r.w,r.h,s.turns,
                style.layout,style.toilet,style.palette,style.floor,style.paint,s.name);
        if (s.kind==Stairs) fprintf(out,"%d\n",s.stair);
        if (hasFittings(s.kind))
            fprintf(out,"%d %d %d %d %d %d %d %d\n",style.front,style.worktop,style.tile,style.metal,
                    style.basin,style.mirror,style.cooktop,style.sinkRight);
        if (s.kind==Kitchen) fprintf(out,"%d %d %d %d\n",style.sink,style.storage,style.oven,style.fridge);
        if (s.kind==Bath) fprintf(out,"%d %d %d\n",style.shower,style.ovalTub,style.rinseSpray);
        if (style.layout==Individual || hasFittings(s.kind)) {
            fprintf(out,"%d\n",style.count);
            for (int j=0;j<style.count;++j) {
                const Placement &item=style.pieces[j];
                fprintf(out,"%d %d %d %d %d %u %u\n",item.article,item.across,item.along,item.turn,item.colour,
                        item.widthMicrons,item.depthMicrons);
            }
        }
        unsigned changed=0;
        for (int j=0;j<4;++j) if (!(style.windows[j]==WindowChoice{})) changed|=1u<<j;
        fprintf(out,"%u",changed);
        for (int j=0;j<4;++j) if (changed&(1u<<j)) {
            const WindowChoice &window=style.windows[j];
            fprintf(out," %d %d %d %d %d %d %d",window.type,window.cover,window.position,window.width,
                    window.offset,window.sill,window.height);
        }
        fputc('\n',out);
        if (enclosed(s.kind)) {
            fprintf(out,"%d %d %d",style.lamp,style.lighting,s.wallFree);
            for (int j=0;j<4;++j) fprintf(out," %d %d",style.finishes[j],style.art[j]);
            fputc('\n',out);
        }
    }
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        fprintf(out,"%d %d %d %d %d %d\n",link.a,link.b,link.automatic,link.door.type,link.door.position,link.door.width);
    }
    fprintf(out,"%d %d %d %d\n",style.exteriorMM,style.partitionMM,style.columnMM,style.bayMM);
    for (const Boundary &b:p.surroundings)
        fprintf(out,"%d %d %d %d\n",b.surface,b.fence,b.tankPosition,b.overhangMM);
    return !ferror(out);
}

bool readPlan(FILE *in, Plan &plan) {
    plan={};
    int version;
    if (fscanf(in," HousePlanner %d\n",&version)!=1 || version<1 || version>30) return false;
    if (!fgets(plan.name,sizeof(plan.name),in)) return false;
    plan.name[strcspn(plan.name,"\r\n")]=0;
    Plot p = {};
    if (version>=28) {
        int mode;
        if (fscanf(in,"%d",&mode)!=1 || mode<EnforceSetbacks || mode>IgnoreSetbacks) return false;
        p.setbackMode=(SetbackMode)mode;
    }
    if (version>=29 && (fscanf(in,"%lf %lf %lf",&p.coverLimit,&p.ratioLimit,&p.heightLimit)!=3 ||
        !(p.coverLimit>=0 && p.coverLimit<=100 && p.ratioLimit>=0 && p.ratioLimit<=100 &&
          p.heightLimit>=0 && p.heightLimit<=10000))) return false;
    if (version>=30) {
        int form;
        if (fscanf(in,"%d %d",&p.place,&form)!=2 || form<Detached || form>=houseFormCount) return false;
        p.form=(HouseForm)form;
        if (!findPlace(p.place)) p.place=0;
    }
    int shape, metric;
    if (fscanf(in,"%lf %lf %lf %lf %lf %lf %d %lf %lf %d",&p.area,&p.width,&p.front,&p.back,
        &p.left,&p.right,&shape,&p.cutWidth,&p.cutDepth,&p.corner)!=10 || shape<0 || shape>2) return false;
    p.shape = (Shape)shape;
    if (!usablePlot(p)) return false;
    plan.plot = p;
    int count, links;
    if (fscanf(in,"%d %d %d %d %d",&metric,&plan.floors,&plan.nextId,&count,&links)!=5 ||
        plan.floors<1 || plan.floors>floorLimit || plan.nextId<1 || plan.nextId>100000000 ||
        count<0 || count>spaceLimit || links<0 || links>linkLimit) return false;
    plan.metric = metric!=0;
    if (version>=3) {
        int mode,ground,bedrooms,dining,office,balcony,mirror;
        if (fscanf(in,"%d %d %d %d %d %d %d",&mode,&ground,&bedrooms,&dining,&office,&balcony,&mirror)!=7 ||
            mode<(version>=5 ? Manual : FitToLand) || mode>KeepPositions || ground<GardenAndParking || ground>LivingRooms ||
            bedrooms<0 || bedrooms>4) return false;
        plan.mode=(ArrangementMode)mode;
        plan.requirements={(GroundUse)ground,bedrooms,bool(dining),bool(office),bool(balcony),bool(mirror)};
        if (version>=4) {
            int &variant=plan.requirements.variant;
            if (fscanf(in,"%d",&variant)!=1 || variant<0 || variant>=layoutCount) return false;
        }
        if (version>=5) {
            int finish,roof;
            if (fscanf(in,"%d %d",&finish,&roof)!=2 || finish<0 || finish>=(version<14 ? 3 : finishCount) ||
                roof<0 || roof>=(version<14 ? 2 : roofFormCount)) return false;
            plan.appearance={(Finish)finish,(RoofForm)roof};
        }
        if (version>=6) {
            int &levels=plan.requirements.floorCount;
            if (fscanf(in,"%d",&levels)!=1 || levels<0 || levels>4) return false;
        }
        if (version>=14) {
            int cladding,cover;
            if (fscanf(in,"%d %d",&cladding,&cover)!=2 || cladding<0 || cladding>=claddingCount ||
                cover<0 || cover>=roofCoverCount) return false;
            plan.appearance.cladding=(Cladding)cladding;
            plan.appearance.cover=(RoofCover)cover;
        }
        if (version>=7) {
            for (Surrounding &edge:plan.plot.sides) {
                int setting;
                if (fscanf(in,"%d",&setting)!=1 || setting<0 || setting>=surroundingsCount) return false;
                edge=(Surrounding)setting;
            }
            int side;
            if (fscanf(in,"%d",&side)!=1 || side<0 || side>3) return false;
            plan.plot.mainRoad=(Side)side;
        }
        if (version>=18) {
            SunStudy &sun=plan.plot.sun;
            if (fscanf(in,"%lf %lf %d %d",&sun.north,&sun.latitude,&sun.day,&sun.minutes)!=4 ||
                !(sun.north>=0 && sun.north<360 && sun.latitude>=-90 && sun.latitude<=90) ||
                sun.day<1 || sun.day>365 || sun.minutes<0 || sun.minutes>=1440) return false;
            int northSet=sun.north!=0;
            if (version>=21 && (fscanf(in,"%d",&northSet)!=1 || northSet<0 || northSet>1)) return false;
            sun.northSet=northSet;
            for (Boundary &b:plan.plot.surroundings) {
                int opposite;
                if (fscanf(in,"%lf %lf %lf %lf %lf %lf %d",&b.roadWidth,&b.houseGap,&b.houseHeight,
                           &b.plotMinimum,&b.roadMinimum,&b.houseMinimum,&opposite)!=7 ||
                    !(b.roadWidth>=1 && b.roadWidth<=10000 && b.houseHeight>=1 && b.houseHeight<=10000 &&
                      b.houseGap>=0 && b.houseGap<=10000 && b.plotMinimum>=0 && b.plotMinimum<=10000 &&
                      b.roadMinimum>=0 && b.roadMinimum<=10000 && b.houseMinimum>=0 && b.houseMinimum<=10000) ||
                    opposite<0 || opposite>1) return false;
                b.oppositeHouse=opposite;
                if (version>=21) {
                    int edge;
                    if (fscanf(in,"%d %d",&b.plotNumber,&edge)!=2 || b.plotNumber<0 || b.plotNumber>999999 ||
                        edge<0 || edge>1 || (edge && b.plotNumber)) return false;
                    b.layoutEdge=edge;
                }
                if (version>=22) {
                    int estimate;
                    if (fscanf(in,"%lf %lf %d",&b.plotDepth,&b.approachWidth,&estimate)!=3 ||
                        !(b.plotDepth>=0 && b.plotDepth<=10000 && b.approachWidth>=0 && b.approachWidth<=b.roadWidth) ||
                        (b.approachWidth>0 && b.approachWidth<1) || estimate<0 || estimate>1 || (estimate && !b.approachWidth)) return false;
                    b.estimatedApproach=estimate;
                }
                if (version>=23) {
                    int estimate;
                    if (fscanf(in,"%lf %d",&b.bendOffset,&estimate)!=2 || !(b.bendOffset>=0 && b.bendOffset<=10000) ||
                        (b.bendOffset && !b.approachWidth) || estimate<0 || estimate>1 || (estimate && !b.bendOffset)) return false;
                    b.estimatedBend=estimate;
                }
                if (version>=24) {
                    int estimate,closed;
                    if (fscanf(in,"%d %d",&estimate,&closed)!=2 || estimate<0 || estimate>1 || closed<0 || closed>1) return false;
                    b.estimatedMinimum=estimate;
                    b.closedEdge=closed;
                }
            }
        }
        if (version>=19) {
            int mode,room,side,position,width,style;
            if (fscanf(in,"%d %d %d %d %d %d",&mode,&room,&side,&position,&width,&style)!=6 ||
                mode<AutomaticEntrance || mode>RemovedEntrance || room<0 || room>=plan.nextId ||
                (mode==PlacedEntrance)!=(room>0) || side<0 || side>3 || position<0 || position>1000 ||
                width<0 || (width && width<6000) || width>60000 || style<0 || style>=entranceStyleCount) return false;
            plan.entrance={(EntranceMode)mode,room,(Side)side,position,width,(EntranceStyle)style};
        }
    }
    if (minimumConflict(plan.plot)>=0) plan.plot.setbackMode=WarnSetbacks;
    for (int i=0;i<count;++i) {
        Space s = {};
        int kind;
        Rect &r = s.bounds;
        if (fscanf(in,"%d %d %d %lf %lf %lf %lf %d",&s.id,&s.floor,&kind,&r.x,&r.y,&r.w,&r.h,&s.turns)!=8 ||
            kind<0 || kind>=kindCount) return false;
        if (version>=8) {
            int layout,toilet,palette,floor,paint;
            if (fscanf(in,"%d %d %d %d %d",&layout,&toilet,&palette,&floor,&paint)!=5 ||
                layout<0 || layout>=configurationCount || !configurationFor((Kind)kind,(Configuration)layout) ||
                toilet<0 || toilet>=toiletCount || palette<0 || palette>=paletteCount ||
                floor<0 || floor>=flooringCount || paint<0 || paint>=paintCount) return false;
            s.decor={(Configuration)layout,(Toilet)toilet,(Palette)palette,(Flooring)floor,(Paint)paint};
        }
        if (fgetc(in)!='|' || !fgets(s.name,sizeof(s.name),in)) return false;
        s.name[strcspn(s.name,"\r\n")]=0;
        if (version>=26 && kind==Stairs) {
            int form;
            if (fscanf(in,"%d",&form)!=1 || form<AutomaticStair || form>RightFlight) return false;
            s.stair=(StairForm)form;
        }
        if (version>=10 && hasFittings((Kind)kind)) {
            int front,top,tile,metal,basin,mirror,cooktop,right;
            if (fscanf(in,"%d %d %d %d %d %d %d %d",&front,&top,&tile,&metal,&basin,&mirror,&cooktop,&right)!=8 ||
                front<0 || front>=frontCount || top<0 || top>=surfaceCount || tile<0 || tile>=tileCount ||
                metal<0 || metal>=metalCount || basin<0 || basin>=basinCount || mirror<0 || mirror>=mirrorCount ||
                cooktop<0 || cooktop>=cooktopCount || right<0 || right>1) return false;
            s.decor.front=(CabinetFront)front;
            s.decor.worktop=(WorkSurface)top;
            s.decor.tile=(WallTile)tile;
            s.decor.metal=(Hardware)metal;
            s.decor.basin=(BasinType)basin;
            s.decor.mirror=(MirrorShape)mirror;
            s.decor.cooktop=(Cooktop)cooktop;
            s.decor.sinkRight=right;
        }
        if (version>=15 && kind==Kitchen) {
            int sink,storage,oven,fridge;
            if (fscanf(in,"%d %d %d %d",&sink,&storage,&oven,&fridge)!=4 || sink<0 || sink>=sinkTypeCount ||
                storage<0 || storage>=storageCount || oven<0 || oven>1 ||
                fridge<0 || fridge>=fridgeFinishCount) return false;
            s.decor.sink=(SinkType)sink;
            s.decor.storage=(WallStorage)storage;
            s.decor.oven=oven;
            s.decor.fridge=(FridgeFinish)fridge;
        }
        if (version>=15 && kind==Bath) {
            int shower,oval,spray;
            if (fscanf(in,"%d %d %d",&shower,&oval,&spray)!=3 || shower<0 || shower>=showerTypeCount ||
                oval<0 || oval>1 || spray<0 || spray>1) return false;
            s.decor.shower=(ShowerType)shower;
            s.decor.ovalTub=oval;
            s.decor.rinseSpray=spray;
        }
        if (s.decor.layout==Individual || (version>=11 && hasFittings((Kind)kind))) {
            int items;
            if (version<9 || fscanf(in,"%d",&items)!=1 || items<0 || items>pieceLimit) return false;
            s.decor.count=(unsigned char)items;
            for (int j=0;j<items;++j) {
                int article,x,y,turn,colour;
                if (fscanf(in,"%d %d %d %d %d",&article,&x,&y,&turn,&colour)!=5 ||
                    article<0 || article>=articleCount || x<0 || x>65535 || y<0 || y>65535 ||
                    turn<0 || turn>3 || colour<0 || colour>paletteCount) return false;
                if (s.decor.layout==Individual) {
                    if (article<SingleFrame) return false;
                } else {
                    if (!movableFixture((Article)article) || (kind==Kitchen)!=(article<=Refrigerator)) return false;
                    for (int k=0;k<j;++k) if (s.decor.pieces[k].article==article) return false;
                    if (article!=IslandUnit && ((turn==0 && y) || (turn==1 && x!=65535) ||
                        (turn==2 && y!=65535) || (turn==3 && x))) return false;
                }
                Placement &item=s.decor.pieces[j];
                item={(unsigned short)x,(unsigned short)y,(Article)article,(unsigned char)turn,(Palette)colour};
                if (version>=16) {
                    if (fscanf(in,"%u %u",&item.widthMicrons,&item.depthMicrons)!=2) return false;
                    if ((item.widthMicrons || item.depthMicrons) &&
                        !sizeLimits(item.article).accepts({item.widthMicrons/304800.,item.depthMicrons/304800.})) return false;
                }
            }
        }
        if (version>=12) {
            unsigned changed;
            if (fscanf(in,"%u",&changed)!=1 || changed>15) return false;
            for (int j=0;j<4;++j) if (changed&(1u<<j)) {
                int type,cover,position,width;
                if (fscanf(in,"%d %d %d %d",&type,&cover,&position,&width)!=4 ||
                    type<0 || type>=windowTypeCount || cover<0 || cover>=windowCoverCount ||
                    position<0 || position>100 || width<0 || width>6000) return false;
                int offset=0,sill=0,height=0;
                if (version>=20 && (fscanf(in,"%d %d %d",&offset,&sill,&height)!=3 ||
                    offset<0 || offset>30480000 || sill<0 || (sill && sill<120) || sill>2400 ||
                    height<0 || (height && height<300) || height>2580 || sill+height>2700)) return false;
                s.decor.windows[j]={(WindowType)type,(WindowCover)cover,(unsigned char)position,(unsigned short)width,
                                    offset,(unsigned short)sill,(unsigned short)height};
            }
        }
        if (version>=17 && enclosed((Kind)kind)) {
            int lamp,lighting;
            if (fscanf(in,"%d %d",&lamp,&lighting)!=2 || lamp<0 || lamp>=ceilingLampCount ||
                lighting<0 || lighting>=lightSettingCount) return false;
            if (version>=25) {
                int open;
                if (fscanf(in,"%d",&open)!=1 || open<0 || open>1) return false;
                s.wallFree=open;
            }
            s.decor.lamp=(CeilingLamp)lamp;
            s.decor.lighting=(LightSetting)lighting;
            for (int j=0;j<4;++j) {
                int finish,art;
                if (fscanf(in,"%d %d",&finish,&art)!=2 || finish<0 || finish>=wallFinishCount ||
                    art<0 || art>=wallArtCount) return false;
                s.decor.finishes[j]=(WallFinish)finish;
                s.decor.art[j]=(WallArt)art;
            }
        }
        if (s.floor<0 || s.floor>=plan.floors || s.id<=0 || s.id>=plan.nextId ||
            s.turns<0 || s.turns>3 || findSpace(plan,s.id)>=0 || !isfinite(r.x) || !isfinite(r.y) ||
            !(r.w>=1-epsilon && r.w<=10000) || !(r.h>=1-epsilon && r.h<=10000)) return false;
        s.kind = (Kind)kind;
        plan.spaces.append() = s;
    }
    if (plan.entrance.mode==PlacedEntrance && findSpace(plan,plan.entrance.room)<0) plan.entrance={};
    for (int i=0;i<links;++i) {
        int a,b,automatic=0;
        if (fscanf(in,"%d %d",&a,&b)!=2 || (version>=2 && fscanf(in,"%d",&automatic)!=1) ||
            a<=0 || b<=0) return false;
        bool added=!linked(plan,a,b) && toggleLink(plan,a,b,automatic!=0);
        if (version>=13) {
            int type,position,width;
            if (fscanf(in,"%d %d %d",&type,&position,&width)!=3 || type<0 || type>=doorTypeCount ||
                position < -1 || position>1000 || width<0 || width>40000) return false;
            if (added) plan.links[plan.links.count-1].door={(DoorType)type,(short)position,(unsigned short)width};
        }
    }
    if (version>=26) {
        Appearance &a=plan.appearance;
        if (fscanf(in,"%d %d %d %d",&a.exteriorMM,&a.partitionMM,&a.columnMM,&a.bayMM)!=4 ||
            a.exteriorMM<100 || a.exteriorMM>450 || a.partitionMM<65 || a.partitionMM>300 ||
            a.columnMM<150 || a.columnMM>750 || a.bayMM<2000 || a.bayMM>8000) return false;
    }
    if (version>=27) for (Boundary &b:plan.plot.surroundings) {
        int surface,fence;
        if (fscanf(in,"%d %d %d %d",&surface,&fence,&b.tankPosition,&b.overhangMM)!=4 ||
            surface<ExistingGround || surface>PlantedGarden || fence<NoFence || fence>EntryGate ||
            b.tankPosition<0 || b.tankPosition>3 || b.overhangMM<0 || b.overhangMM>1500) return false;
        b.surface=(YardSurface)surface;
        b.fence=(BoundaryType)fence;
    }
    if (plan.plot.setbackMode==EnforceSetbacks && !validProjections(plan)) plan.plot.setbackMode=WarnSetbacks;
    return validProjections(plan);
}

bool loadPlan(const char *file, Plan &plan) {
    FILE *in = fopen(file,"r");
    if (!in) return false;
    Plan loaded = {};
    bool ok = readPlan(in,loaded);
    fclose(in);
    if (ok) {
        restoreAutomaticLandings(loaded);
        refreshPlace(loaded);
        plan = loaded;
    }
    return ok;
}

void autosave() {
    if (!saveDirectory[0] || app.draftUnavailable) {
        app.saved=false;
        if (app.draftUnavailable) notify("Draft unavailable. Save a version or export a .house file.",true);
        return;
    }
    char file[1200];
    snprintf(file,sizeof(file),"%sCurrent.house",saveDirectory);
    app.saved = savePlan(file,app.plan);
#ifdef __EMSCRIPTEN__
    if (!app.saved) notify("Browser storage is unavailable. Download a .house file.",true);
#else
    if (!app.saved) notify("Could not save this edit. Check available disk space.",true);
    else saveSession();
#endif
}

SavedDesign designs[pageSize];
int designPage, designCount;
bool showingExamples, showingHistory;

void readExamples() {
    static const char *const examples[]={
        #include "build/example_plans.inc"
    };
    static_assert(sizeof(examples)/sizeof(*examples)<=pageSize);
    showingHistory=false;
    showingExamples=true;
    designPage=designCount=0;
    const char *captions[]={"Empty site","Parking below","Gym and roof deck","Open parking","Citrus courtyard","Studio and terrace"};
    static_assert(sizeof(captions)/sizeof(*captions)==sizeof(examples)/sizeof(*examples));
    for (int i=0;i<(int)(sizeof(examples)/sizeof(*examples));++i) {
        const char *data=examples[i];
        FILE *file=fmemopen(const_cast<char *>(data),strlen(data),"r");
        if (!file) continue;
        SavedDesign &example=designs[designCount];
        bool loaded=readPlan(file,example.plan);
        fclose(file);
        if (!loaded) continue;
        restoreAutomaticLandings(example.plan);
        snprintf(example.date,sizeof(example.date),"%s",captions[i]);
        ++designCount;
    }
}

static int designFile(const dirent *entry) {
    size_t length=strlen(entry->d_name);
    return length>14 && !strncmp(entry->d_name,"Design-",7) && !strcmp(entry->d_name+length-6,".house");
}

void readDesigns(int page) {
    showingHistory=showingExamples=false;
    designCount=designPage=0;
    if (!saveDirectory[0]) return;
    dirent **entries=nullptr;
    int count=scandir(saveDirectory,&entries,designFile,alphasort);
    if (count<0) return;
    designPage=page<0 ? 0 : page;
    if (designPage*pageSize>=count) designPage=count ? (count-1)/pageSize : 0;
    int start=designPage*pageSize;
    for (int i=0;i<count;++i) {
        int position=count-1-i;
        if (position>=start && position<start+pageSize) {
            SavedDesign &design=designs[position-start];
            char path[1400];
            snprintf(path,sizeof(path),"%s%s",saveDirectory,entries[i]->d_name);
            struct stat info;
            if (!stat(path,&info) && loadPlan(path,design.plan))
                strftime(design.date,sizeof(design.date),"%d %b %Y, %H:%M",localtime(&info.st_mtime));
            else design={};
        }
        free(entries[i]);
    }
    free(entries);
    designCount=count;
}

bool keepDesign(const Plan &plan,const char *directory) {
    if (!directory[0]) return false;
    char path[1300];
    time_t timestamp=time(nullptr);
    for (int i=0;i<100;++i) {
        snprintf(path,sizeof(path),"%sDesign-%012lld-%02d.house",directory,(long long)timestamp,i);
        if (access(path,F_OK)==0) continue;
        return writeFile(path,plan,true);
    }
    return false;
}
