#include "CampusSession.h"
#include "Components/InstancedStaticMeshComponent.h"

void FXACampusSession::clearPath() {
    if(arrows.IsValid() && arrows->GetInstanceCount())arrows->ClearInstances();
    if(goal.IsValid() && goal->GetInstanceCount())goal->ClearInstances();
    nav=Guide{};
}

void FXACampusSession::plan(View target,bool aim) {
    clearPath();jump.reset();
    if(pos.air){
        auto start=ground.chooseLanding(pos.pose.p);
        if(!start){nav.state=Guide::Failed;return;}
        pos.pose.p=*start;pos.air=false;pos.pose.pitch=4.8;cut=true;
        pin();
    }
    nav.target=target;nav.aim=aim;
    if(xa::distance(pos.pose.p,target.p)<1. && std::abs(ground.height(pos.pose.p)-ground.height(target.p))<.32){
        nav.state=Guide::Here;return;
    }
    nav.trail=roads.plan(ground,pos.pose.p,target.p);
    if(!nav.trail)nav.state=Guide::Failed;
    else if(nav.trail.length<1.)nav.state=Guide::Here;
    else nav.state=Guide::Ready;
    paint();
}

void FXACampusSession::manual() {nav.automatic=false;nav.speed=nav.settle=0.;}
void FXACampusSession::follow() {
    if(nav.automatic){manual();open(Panel::World);return;}
    if(nav.state!=Guide::Ready)return;
    const auto [gap,at]=nav.trail.closest(ground,pos.pose.p,nav.at);
    if(gap>.035){
        plan(nav.target,nav.aim);
        if(nav.state!=Guide::Ready)return;
    }else nav.at=at;
    open(Panel::World);jump.reset();travel=0.;nav.off=false;nav.automatic=true;
    nav.speed=nav.settle=0.;paint();
}

void FXACampusSession::track() {
    if(nav.state!=Guide::Ready)return;
    auto p=pos.pose.p;
    if(xa::distance(p,nav.target.p)<1.02 && std::abs(ground.height(p)-ground.height(nav.target.p))<.32){
        clearPath();return;
    }
    auto [gap,at]=nav.trail.closest(ground,p,nav.at);
    nav.off=gap>=14.;
    if(!nav.off)nav.at=at;
    paint();
}

void FXACampusSession::paint() {
    const bool show=nav.state==Guide::Ready && !nav.off && panel==Panel::World && bool(nav.trail);
    const int mark=show?int(std::ceil((nav.at+1.5)/3.45)):-1;
    if(mark==nav.last)return;
    nav.last=mark;
    if(arrows.IsValid())arrows->ClearInstances();
    if(goal.IsValid())goal->ClearInstances();
    if(!show)return;
    auto& path=nav.trail;
    auto stand=[&](double d) {
        const auto p=path.where(d),a=path.where(d-.23),b=path.where(d+.23);
        const double pitch=xa::deg(std::atan2(ground.height(b)-ground.height(a),std::max(.01,xa::distance(a,b))));
        const FVector world(p.x*100.,-p.y*100.,100.*(ground.height(p)+.115));
        return FTransform(FRotator(pitch,path.yaw(d,.74)-90.,0.),world);
    };
    if(arrows.IsValid()){
        for(int i=mark;i<mark+8 && i*3.45<=path.length-1.6;++i)arrows->AddInstance(stand(i*3.45),true);
    }
    if(goal.IsValid() && path.length-nav.at<32.)goal->AddInstance(stand(path.length),true);
}

void FXACampusSession::drive(double dt,bool run) {
    if(nav.state!=Guide::Ready || !nav.automatic || !nav.trail)return;
    auto& view=pos.pose;
    const auto& path=nav.trail;
    const double remain=path.length-nav.at;
    double target=path.yaw(nav.at,.84+std::min(3.3,.42*nav.speed)),pitch=0.;
    if(nav.aim && remain<.001){
        target=nav.target.az;pitch=nav.target.pitch;
    }else{
        double dz=ground.height(path.where(nav.at+8.))-ground.height(path.where(nav.at));
        pitch=-3.+std::clamp(xa::deg(std::atan2(dz,8.))*.66,-12.,13.);
    }
    double turn=xa::delta(view.az,target),blend=1.-std::exp(-5.3*dt);
    view.az+=std::clamp(turn*blend,-94.*dt,94.*dt);
    view.pitch+=std::clamp((pitch-view.pitch)*blend,-38.*dt,38.*dt);
    if(remain<.001){
        nav.settle+=dt;
        if(!nav.aim || (std::abs(turn)<.35 && std::abs(pitch-view.pitch)<.25) || nav.settle>3.1)clearPath();
        return;
    }
    double next=std::min(path.length,nav.at+std::max(1.7,nav.speed*.98));
    double bend=std::abs(xa::delta(target,path.yaw(next,.91)));
    double cap=pace(run);
    if(bend>17.)cap=std::min(cap,std::max(1.4,8.5/(1.+.062*bend)));
    cap=std::min(cap,std::max(1.1,remain*1.65))*std::clamp((82.-std::abs(turn))/46.,0.,1.);
    nav.speed+=(1.-std::exp(-6.*dt))*(cap-nav.speed);
    double at=std::min(path.length,nav.at+nav.speed*dt);
    if(path.length-at<.001)at=path.length;
    // Visit every crossed knot, including corners passed within one frame.
    auto cursor=std::upper_bound(path.at.begin(),path.at.end(),nav.at);
    auto stepTo=[&](Point end){
        Point start=view.p;
        Point test=ground.step(start,end.x-start.x,end.y-start.y);
        if(!ground.valid(end) || xa::distance(test,end)>.035 ||
           std::abs(ground.height(test)-ground.height(end))>.13)return false;
        view.p=end;
        return true;
    };
    while(cursor!=path.at.end() && *cursor<at){
        if(!stepTo(path.points[size_t(cursor-path.at.begin())])){clearPath();notice(TEXT("Path blocked"));return;}
        ++cursor;
    }
    if(!stepTo(path.where(at))){clearPath();notice(TEXT("Path blocked"));return;}
    nav.at=at;paint();
}
