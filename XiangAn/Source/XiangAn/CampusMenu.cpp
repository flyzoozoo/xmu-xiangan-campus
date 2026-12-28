#include "CampusSession.h"
#include "XACampus.h"

void FXACampusSession::pin() {
    const auto& page=atlas[sheet];
    auto p=page.plot(pos.pose.p);
    if(page.inside(p.X,p.Y)){
        mx=std::clamp(p.X+37.,28.,1106.);
        my=std::clamp(p.Y-26.,35.,785.);
    }else{mx=567.;my=412.;}
}
void FXACampusSession::snap() {
    mx=230.+380.*(entry/10);my=244.+56.*(entry%10);hover=true;
}
void FXACampusSession::open(Panel menu) {
    if(menu==panel)return;
    const auto last=panel;
    if(menu==Panel::Help)back=panel;
    panel=menu;travel=0.;ignoreMouse=2;
    if(last!=Panel::Help){
        if(panel==Panel::Map)pin();
        if(panel==Panel::Directory){manual();snap();}
        if(panel==Panel::Pause){mx=482.;my=520.;}
    }
    paint();
}
void FXACampusSession::changePage(int step) {
    if(panel==Panel::Map){
        const auto scale=atlas[sheet].scale;
        int n=int(atlas.size());
        sheet=(sheet+step+n)%n;
        if(scale!=atlas[sheet].scale && mx<=1134.)pin();
    }else if(panel==Panel::Directory){
        const int n=int(book.size());
        tab=(tab+step+n)%n;entry=0;ignoreMouse=2;snap();
    }
}
void FXACampusSession::selectMap(bool route) {
    const auto& page=atlas[sheet];
    int i=-1;
    if(mx>1134.){
        if(my>155. && my<708.)i=std::clamp(int((my-155.)/55.),0,9);
        else if(my>769. && my<835.){
            if(mx>1440.)open(Panel::World);else changePage(mx<1296.?-1:1);
            return;
        }else if(my>108. && my<155. && mx>=1173. && mx<1564.){
            changePage(std::clamp(int((mx-1173.)*atlas.size()/388.),0,int(atlas.size())-1)-sheet);return;
        }else return;
    }else{
        if(my>=814.)return;
        if(page.inset && mx>895. && mx<1116. && my>608. && my<796.){changePage(-sheet);return;}
        const Point pick{(mx-page.cx)/page.scale,(page.cy-my)/page.scale};
        double best=20.;
        for(int j=0;j<int(page.views.size());++j){
            double d=xa::distance(pick,page.views[j].p)*page.scale;
            if(d<best){best=d;i=j;}
        }
        if(i<0){
            if(auto dest=ground.land(pick,120.)){
                View v{*dest,ground.facing(*dest,pos.pose.az),5.};
                if(route)plan(v,false);else place(v);
            }else notice(TEXT("No safe landing"));
            return;
        }
    }
    if(route)plan(page.views[i],true);
    else place(page.views[i]);
}
void FXACampusSession::selectEntry(bool route) {
    const auto v=book[tab].views[entry];
    if(route){sheet=0;open(Panel::Map);plan(v,true);}
    else place(v);
}

void xa::Keys::read(AXACampusController& pc) {
    static const FKey group[]={
        EKeys::A,EKeys::B,EKeys::C,EKeys::D,EKeys::E,EKeys::F,EKeys::G,EKeys::H,EKeys::J,
        EKeys::K,EKeys::L,EKeys::M,EKeys::P,EKeys::Q,EKeys::R,EKeys::S,EKeys::T,EKeys::V,
        EKeys::W,EKeys::X,EKeys::Z,EKeys::SpaceBar,EKeys::Escape,EKeys::LeftShift,EKeys::RightShift,
        EKeys::Enter,EKeys::BackSpace,EKeys::Up,EKeys::Down,EKeys::Left,EKeys::Right,
        EKeys::LeftMouseButton,EKeys::RightMouseButton,EKeys::MouseScrollUp,EKeys::MouseScrollDown
    };
    static const FKey digits[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
        EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero,EKeys::NumPadOne,EKeys::NumPadTwo,
        EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,
        EKeys::NumPadEight,EKeys::NumPadNine,EKeys::NumPadZero};
    for(const FKey& k:group){
        if(pc.IsInputKeyDown(k))held.Add(k);
        if(pc.WasInputKeyJustPressed(k))pressed.Add(k);
    }
    for(int j=0;j<20;++j)if(pc.WasInputKeyJustPressed(digits[j])){digit=j%10;break;}
    pc.GetInputMouseDelta(dx,dy);
}

void FXACampusSession::input(const xa::Keys& k,double dt) {
    auto hit=[&](const FKey& key){return k.hit(key);};
    auto down=[&](const FKey& key){return k.down(key);};
    bool run=down(EKeys::LeftShift)||down(EKeys::RightShift);
    const int f=int(down(EKeys::W)||down(EKeys::Up))-int(down(EKeys::S)||down(EKeys::Down));
    const int s=int(down(EKeys::D)||down(EKeys::Right))-int(down(EKeys::A)||down(EKeys::Left));
    const int up=int(down(EKeys::E))-int(down(EKeys::Q));
    bool esc=hit(EKeys::Escape),enter=hit(EKeys::Enter),click=hit(EKeys::LeftMouseButton);
    bool space=hit(EKeys::SpaceBar);
    const int page=int(hit(EKeys::E)||hit(EKeys::MouseScrollDown))-int(hit(EKeys::Q)||hit(EKeys::MouseScrollUp));
    if(landing){
        if(esc||hit(EKeys::F)||hit(EKeys::X)){cancelApproach();return;}
        if(f||s||up||k.digit>=0||hit(EKeys::M)||hit(EKeys::T)||hit(EKeys::B)||hit(EKeys::R)||
           hit(EKeys::G)||hit(EKeys::H)||hit(EKeys::BackSpace))cancelApproach();
        else{approach(dt);return;}
    }
    float dx=k.dx,dy=k.dy;
    if(ignoreMouse>0){--ignoreMouse;dx=dy=0;}
    auto cursor=[&](bool map){
        const double speed=map?dt*(run?635.:306.):0.;
        mx=std::clamp(mx+dx*.91+speed*s,12.,1588.);
        my=std::clamp(my-dy*.91-speed*f,12.,888.);
    };
    if(panel==Panel::Pause){
        cursor(false);
        bool row=click && mx>=70 && mx<=533;
        if(esc || space || (row && std::abs(my-520.)<42.))open(Panel::World);
        else if(hit(EKeys::M) || (row&&mx>=237.&&std::abs(my-818.)<31.))open(Panel::Map);
        else if(hit(EKeys::H) || (row&&mx<237.&&std::abs(my-818.)<31.))open(Panel::Help);
        else if(hit(EKeys::BackSpace)){open(Panel::World);if(!restore())notice(TEXT("No saved walk"));}
        else if(enter || (row && std::abs(my-624.)<42.)){
            if(save()){if(checkRun)open(Panel::World);else FPlatformMisc::RequestExit(false);}
            else notice(TEXT("Could not save"));
        }
        return;
    }
    if(panel==Panel::Help){
        if(hit(EKeys::H)||esc||enter||(click && mx>=1320.&&my<159.))open(back);
        return;
    }
    if(hit(EKeys::H)){open(Panel::Help);return;}
    if(hit(EKeys::C))photo();
    if(panel==Panel::Directory){
        if(esc||hit(EKeys::B)){open(Panel::World);return;}
        if(hit(EKeys::M)){open(Panel::Map);return;}
        if(hit(EKeys::R)){reset();return;}
        if(page){changePage(page);return;}
        if(k.digit>=0 && k.digit<4){changePage(k.digit-tab);return;}
        int col=int(hit(EKeys::D)||hit(EKeys::Right))-int(hit(EKeys::A)||hit(EKeys::Left));
        int row=int(hit(EKeys::S)||hit(EKeys::Down))-int(hit(EKeys::W)||hit(EKeys::Up));
        const int n=int(book[tab].views.size());
        if(col || row){
            entry=col?std::min(n-1,((entry/10+col+4)%4)*10+entry%10):(entry+row+n)%n;
            snap();
        }else if(dx||dy){
            cursor(false);
            col=int(std::floor((mx-40.)/380.));row=int(std::floor((my-216.)/56.));
            int idx=col*10+row;
            hover=col>=0 && col<4 && row>=0 && row<10 && idx<n;
            if(hover)entry=idx;
        }
        if(enter)selectEntry(run);
        else if(click){
            if(mx>426. && mx<1552. && my>26. && my<104.)changePage(int((mx-426.)/282.)-tab);
            else if(my>800.){if(mx>1278.)open(Panel::World);else if(mx>1085.)open(Panel::Map);}
            else if(hover)selectEntry(run);
        }
        return;
    }
    if(hit(EKeys::B)){stopTour(false);open(Panel::Directory);return;}
    if(hit(EKeys::L))setLite(!lite);
    if(hit(EKeys::J))setVivid(!vivid);
    if(hit(EKeys::K) && panel==Panel::World){showWorks(!pos.works);if(clip>=0)before.works=pos.works;}
    if(hit(EKeys::P))stats=!stats;
    if(hit(EKeys::T)){if(clip>=0)stopTour(false);else startTour();return;}
    if(clip>=0){
        if(esc){stopTour(true);return;}
        if(space)hold=!hold;
        if(page){
            const int n=int(clips.size());
            clip=(clip+page+n)%n;clock=0.;cut=true;roll();return;
        }
        if(f||s||hit(EKeys::F)||hit(EKeys::M)||hit(EKeys::R)||hit(EKeys::G)||enter||k.digit>=0)stopTour(false);
        else{
            if(!hold){
                clock+=dt;
                if(clock>=clips[clip].seconds){
                    if(clip+1==int(clips.size())){stopTour(true);return;}
                    ++clip;clock=0.;cut=true;
                }
                roll();
            }
            return;
        }
    }
    const bool map=panel==Panel::Map;
    if(esc){
        if(map)open(Panel::World);
        else if(nav.state!=Guide::None)clearPath();
        else open(Panel::Pause);
        return;
    }
    if(hit(EKeys::BackSpace) && !map){if(!restore())notice(TEXT("No saved walk"));return;}
    if(hit(EKeys::X)){clearPath();return;}
    if(hit(EKeys::G)){
        if(nav.state==Guide::Ready)follow();
        else if(map && nav.state==Guide::Here)open(Panel::World);
        else if(map)selectMap(true);
        else open(Panel::Map);
        return;
    }
    if(hit(EKeys::M)){open(map?Panel::World:Panel::Map);return;}
    if(hit(EKeys::R)){reset();return;}
    int i=k.digit;
    if(i>=0 && i<10){
        if(!map && run && i==7){place({{788.,307.},28.5,9.64});pos.zoom=true;showWorks(false);}
        else if(map && run)plan(atlas[sheet].views[i],true);
        else if(!map && run && i<7)place(shortcuts[i]);
        else{if(!map)sheet=0;place(atlas[sheet].views[i]);}
        return;
    }
    if(map){
        if(page)changePage(page);
        cursor(true);
        if(click||enter)selectMap(run);
        return;
    }
    if(hit(EKeys::F)){fly();return;}
    if(hit(EKeys::Z))pos.zoom=!pos.zoom;
    if(hit(EKeys::V))fast=!fast;
    if(space && !pos.air && jump.begin(ground,pos.pose.p))manual();
    if(nav.automatic){
        if(f||s)manual();
        else{drive(dt,run);return;}
    }
    double turn=.16*std::tan(xa::rad(fov*.5))/std::tan(xa::rad(ground.fov*.5));
    pos.pose.az=std::remainder(pos.pose.az+turn*dx,360.);
    pos.pose.pitch=std::clamp(pos.pose.pitch+turn*dy,-89.,89.);
    steer(dt,f,s,up,run);
}
