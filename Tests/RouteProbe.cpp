// Standalone regression test for the same ground and path code used in the UE build.
// Arguments: Content/Walk directory, route_pairs.tsv, optional reference recordings.
#include "WalkNetwork.h"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <string>
#include <chrono>

using namespace xa;

static std::vector<Byte> loadFile(const std::string& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in)return {};
    std::vector<Byte> bytes(static_cast<size_t>(in.tellg()));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())))return {};
    return bytes;
}

int main(int argc,char** argv){
    if(argc!=3 && argc!=5)return 64;
    const std::string base=std::string(argv[1])+"/";
    Ground ground;
    Network net;
    if(!ground.load(loadFile(base+"Ground.bin")) ||
       !net.load(loadFile(base+"Network.bin"),loadFile(base+"walkways.z"))){
        std::cerr<<"Run tools/prepare.py before testing.\n";return 2;
    }
    int errors=0;
    if(argc>3){
        std::ifstream in(argv[3]);
        int n=0,jumps=0;
        Point p,q;int valid,sky,jump;
        double z,cap,room,dx,dy,peak;
        while(in>>p.x>>p.y>>p.lower>>z>>valid>>sky>>cap>>room>>dx>>dy>>q.x>>q.y>>q.lower>>jump>>peak){
            ++n;
            auto to=valid?ground.step(p,dx,dy):p;
            Jump state;
            bool began=state.begin(ground,p);double top=0.;
            if(began){
                ++jumps;
                top=-1.e6;
                for(int k=0;k<10;++k)top=std::max(top,state.tick(ground,p,.016));
                if(state.begin(ground,p))++errors;
                for(int k=0;k<100&&state.feet;++k)state.tick(ground,p,.016);
                if(state.feet)++errors;
            }
            if(std::abs(z-ground.height(p))>1.e-6 || bool(valid)!=ground.valid(p) ||
               bool(sky)!=ground.flight(p) ||std::abs(ground.clearance(p)-cap)>1.e-6 ||
               std::abs(ground.headroom(p)-room)>1.e-6 || distance(q,to)>1.e-6 ||
               q.lower!=to.lower||bool(jump)!=began||std::abs(peak-top)>1.e-6){
                ++errors;if(errors<10)std::cerr<<"surface "<<n<<" at "<<p.x<<" "<<p.y<<'\n';
            }
        }
        if(!in.eof()||!n)return 3;
        std::cout<<"surface "<<n<<" jumps "<<jumps<<" errors "<<errors<<std::endl;
        std::ifstream flight(argv[4]);int count=0;
        while(flight>>p.x>>p.y>>valid>>q.x>>q.y>>q.lower>>dx>>dy>>z>>cap){
            ++count;p.lower=false;
            auto land=ground.chooseLanding(p);
            auto glide=ground.glide(p,dx,dy);
            if(land.has_value()!=bool(valid) ||
               (valid&&(!land ||distance(*land,q)>.00001||q.lower!=land->lower||!ground.safe(*land))) ||
               distance(glide,{z,cap})>.00001) {
                ++errors;if(errors<10)std::cerr<<"flight "<<count<<" at "<<p.x<<" "<<p.y<<'\n';
            }
        }
        if(!flight.eof()||!count)return 4;
        std::cout<<"flight "<<count<<" cumulative errors "<<errors<<std::endl;
    }
    std::ifstream cases(argv[2]);
    int count=0,passed=0;double metres=0.,maxMillis=0.;
    std::string from,to;
    Point a,b;
    while(cases>>from>>to>>a.x>>a.y>>a.lower>>b.x>>b.y>>b.lower){
        ++count;
        const auto start=std::chrono::steady_clock::now();
        auto path=net.plan(ground,a,b);
        maxMillis=std::max(maxMillis,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
        bool ok=bool(path);Point p=a;
        for(size_t i=1;i<path.points.size()&&ok;++i){
            const auto v=path.points[i];
            p=ground.step(p,v.x-p.x,v.y-p.y);
            if(distance(p,v)>.035||std::abs(ground.height(p)-ground.height(v))>.13)ok=false;
        }
        if(!ok||distance(p,b)>.03){
            ++errors;
            if(errors<20)std::cerr<<"route "<<count<<" "<<from<<" -> "<<to<<" stopped at "<<p.x<<","<<p.y<<'\n';
        }else ++passed;
        metres+=path.length;
        if(count%250==0)std::cout<<"checked "<<count<<" passed "<<passed<<std::endl;
    }
    std::cout<<std::fixed<<std::setprecision(3)<<"routes "<<passed<<"/"<<count<<" metres "<<metres
             <<" max_ms "<<maxMillis<<" errors "<<errors<<std::endl;
    if(!cases.eof()||count!=1389)return 5;
    return errors?1:0;
}
