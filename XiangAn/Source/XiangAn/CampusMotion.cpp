#include "CampusSession.h"
#include "XACampus.h"
#include "Camera/PlayerCameraManager.h"

double FXACampusSession::pace(bool run) const {
    if(pos.air)return run?67.:27.;
    if(fast)return run?14.5:7.7;
    return run?4.72:ground.speed;
}
void FXACampusSession::steer(double dt,int f,int s,int up,bool run) {
    if(pos.air)pos.level=std::clamp(pos.level+dt*(run?44.:21.)*up,24.,181.);
    if(!f && !s){travel=0.;return;}
    auto& p=pos.pose.p;
    travel=travel==0.?dt:.54*dt+.46*travel;
    double d=travel*pace(run)/std::hypot(double(f),double(s));
    double a=xa::rad(pos.pose.az),dx=d*(f*std::sin(a)+s*std::cos(a)),dy=d*(f*std::cos(a)-s*std::sin(a));
    p=pos.air?ground.glide(p,dx,dy):ground.step(p,dx,dy,jump.feet);
    if(!pos.air)track();
}
void FXACampusSession::fly() {
    auto p=pos.pose.p;
    jump.reset();clearPath();pos.zoom=false;travel=0.;
    if(!pos.air){
        if(!ground.flight(p)){notice(TEXT("No takeoff here"));return;}
        pos.level=73.;pos.air=true;cut=true;pos.pose.pitch=-23.;
    }else{
        auto dest=ground.chooseLanding(p);
        if(!dest){notice(TEXT("No safe landing"));return;}
        double d=xa::distance(p,*dest);
        landing=xa::Landing{p,*dest,d/32.+(d>.01?.155:0.),0.};
    }
}
void FXACampusSession::cancelApproach() {
    if(landing && pc.PlayerCameraManager)pc.PlayerCameraManager->StopCameraFade();
    landing.reset();
}
void FXACampusSession::approach(double dt) {
    auto& leg=*landing;
    leg.elapsed+=dt;
    const double t=leg.duration>0.?std::min(1.,leg.elapsed/leg.duration):1.;
    const double u=t*t*(3.-2.*t);
    Point p{leg.from.x+u*(leg.goal.x-leg.from.x),leg.from.y+u*(leg.goal.y-leg.from.y)};
    if(!ground.flight(p)){cancelApproach();return;}
    pos.pose.p=p;
    const double fade=std::clamp((leg.elapsed-leg.duration)/.145,0.,1.);
    if(fade==0)return;
    const FLinearColor night(.006f,.011f,.018f,1.f);
    auto* camera=pc.PlayerCameraManager.Get();
    if(camera)camera->SetManualCameraFade(float(fade),night,false);
    if(fade<1.)return;
    if(!ground.safe(leg.goal)){cancelApproach();return;}
    pos.air=false;
    pos.pose={leg.goal,ground.facing(leg.goal,pos.pose.az),4.8};
    travel=0.;cut=true;landing.reset();
    if(camera)camera->StartCameraFade(1.f,0.f,.22f,night,false,false);
}
void FXACampusSession::startTour() {
    clearPath();cancelApproach();jump.reset();
    open(Panel::World);before=pos;pos.air=false;travel=0.;
    clip=0;clock=0.;hold=false;cut=true;roll();
}
void FXACampusSession::roll() {
    const auto& c=clips[clip];
    const auto& frames=c.frames;
    double t=std::min(1.,clock/c.seconds)*(frames.size()-1);
    auto i=std::min(size_t(t),frames.size()-2);
    auto mix=[&](size_t k){return frames[i][k]+(frames[i+1][k]-frames[i][k])*(t-i);};
    pos.pose={{mix(0),mix(1),c.lower},mix(3),mix(4)};
    eye=mix(2);
    bool active=c.works.value_or(before.works);
    if(pos.works!=active)showWorks(active);
}
void FXACampusSession::stopTour(bool restoreView) {
    if(clip<0)return;
    const auto& old=clips[clip];
    clip=-1;travel=0.;cut=true;hold=false;
    pos.zoom=old.lens<35.;
    const auto p=pos.pose.p;
    if(!restoreView && old.air && ground.flight(p)){
        pos.air=true;
        pos.level=std::clamp(eye-ground.terrain(p),24.,181.);
        return;
    }
    if(!restoreView && (old.air || !ground.valid(p))){
        if(auto dest=ground.land(p)){place({*dest,ground.facing(*dest,pos.pose.az),5.});return;}
        restoreView=true;
    }
    if(restoreView){pos=before;showWorks(pos.works);}
}
