#pragma once

#include "CoreMinimal.h"
#include "WalkNetwork.h"

class AXACampusController;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class USkyLightComponent;
class UDirectionalLightComponent;
class APostProcessVolume;

namespace xa {
struct Sheet {
    std::vector<View> views;
    double cx=0.,cy=0.,scale=1.;
    bool inset=false;
    FVector2D plot(Point p) const {return {cx+p.x*scale,cy-p.y*scale};}
    bool inside(double x,double y) const {
        return x>8 && x<1125 && y>9 && y<806 && !(inset && x>889 && y>605);
    }
};
struct Clip {
    std::vector<std::array<double,5>> frames;
    double seconds=0., lens=78.;
    bool air=false, lower=false;
    std::optional<bool> works;
};
struct Position {
    View pose{};
    bool air=false,zoom=false,works=true;
    double level=73.;
};
struct Landing {
    Point from,goal;
    double duration{},elapsed{};
};
struct Guidance {
    Trail trail;
    View target;
    double at=0.,speed=0.,settle=0.;
    bool automatic=false,aim=false,off=false;
    int last=-1;
    enum Status { None, Ready, Failed, Here } state=None;
};
enum class Panel { World, Map, Directory, Help, Pause };
struct Keys {
    TSet<FKey> held,pressed;
    float dx=0,dy=0;
    bool down(const FKey& k) const {return held.Contains(k);}
    bool hit(const FKey& k) const {return pressed.Contains(k);}
    int digit=-1;
    void read(AXACampusController& pc);
};
}

// One session belongs to one local player. The offline routes, atlas, camera,
// checkpoints and cinematic tour all use the same metre frame and ground model.
class FXACampusSession {
public:
    using Point=xa::Point;
    using View=xa::View;
    using Panel=xa::Panel;
    using Guide=xa::Guidance;
    explicit FXACampusSession(AXACampusController& player) : pc(player) {}
    AXACampusController& pc;
    xa::Ground ground;
    xa::Network roads;
    xa::Jump jump;
    xa::Position pos,before;
    std::optional<xa::Landing> landing;
    Guide nav;
    std::vector<xa::Sheet> atlas,book;
    std::vector<xa::Clip> clips;
    std::vector<View> shortcuts;
    TWeakObjectPtr<UInstancedStaticMeshComponent> arrows,goal;
    TWeakObjectPtr<UStaticMeshComponent> dome;
    TWeakObjectPtr<UDirectionalLightComponent> sun;
    TWeakObjectPtr<USkyLightComponent> sky;
    TWeakObjectPtr<APostProcessVolume> grade;
    TArray<TWeakObjectPtr<AActor>> works;
    float sunKey=0,skyFill=0;
    Panel panel=Panel::World,back=Panel::World;
    int sheet=0,tab=0,entry=0,clip=-1,ignoreMouse=0;
    bool ready=false,fast=false,lite=false,vivid=true,stats=false,hold=false,hover=false;
    bool cut=true,checkRun=false;
    double mx=800,my=450,eye=0,fov=78,travel=0,clock=0,frameTime=0;
    FString status;
    double statusTime=0;
    void notice(const TCHAR* msg){status=msg;statusTime=2.;}
    bool load();
    void begin();
    void tick(float elapsed);
    void updateCamera(double dt,bool lens);
    void input(const xa::Keys& k,double dt);
    void place(View view);
    void reset();
    void open(Panel menu);
    void pin();
    void snap();
    void selectMap(bool plan);
    void selectEntry(bool plan);
    void changePage(int step);
    void steer(double dt,int f,int s,int up,bool run);
    void fly();
    void approach(double dt);
    void cancelApproach();
    void setLite(bool enabled);
    void setVivid(bool enabled);
    void showWorks(bool enabled);
    void startTour();
    void roll();
    void stopTour(bool restore);
    void clearPath();
    void plan(View target,bool aim);
    void follow();
    void manual();
    void track();
    void paint();
    void drive(double dt,bool run);
    double pace(bool run) const;
    bool save() const;
    bool restore();
    void photo(const FString& name=FString()) const;
    // The local acceptance run never reads commands, sends data or changes a player's save.
    int testFrame=0,testStage=0,errors=0;
    double testSeconds=0,testTime=0;
    bool qaSweep=false;
    void script();
    void inspect(double dt);
    void report(const FString& line) const;
};
