#include "WalkGround.h"

namespace xa {
namespace {
constexpr double edgeTolerance=2.e-5;
class Reader {
    std::span<const Byte> data;
public:
    bool ok=true;
    explicit Reader(std::span<const Byte> src):data(src){}
    template<typename T> T get() {
        T result{};
        if (!ok || data.size()<sizeof(T)) {ok=false;return result;}
        std::memcpy(&result,data.data(),sizeof(T));data=data.subspan(sizeof(T));
        return result;
    }
    template<typename T> void array(std::vector<T>& out,size_t count) {
        if (!ok || count>data.size()/sizeof(T)) {ok=false;return;}
        out.resize(count);
        if(count)std::memcpy(out.data(),data.data(),count*sizeof(T));
        data=data.subspan(count*sizeof(T));
    }
    template<typename T> void list(std::vector<T>& out) { array(out,get<U32>()); }
    bool done() const { return ok && data.empty(); }
};
int grid8(double x) {return int(std::floor(x/8.));}
}

bool Ground::load(std::span<const Byte> input) {
    if(input.size()<100 || std::memcmp(input.data(),"XAWK0001",8)) return false;
    Reader r(input.subspan(8));
    xmin=r.get<double>(); ymin=r.get<double>(); sx=r.get<int>(); sy=r.get<int>();
    resolution=r.get<int>(); stride=r.get<int>();
    rx=r.get<double>(); ry=r.get<double>(); cell=r.get<double>();
    cols=r.get<int>(); rows=r.get<int>(); library=r.get<Box>();
    radius=r.get<double>(); eye=r.get<double>(); speed=r.get<double>(); fov=r.get<double>();
    if(sx<=1 || sy<=1 || sx>8192 || sy>8192 || resolution!=8 || stride!=sx ||
       cell<=0 || cols<2 || rows<2 || cols>16384 || rows>16384 || eye<1 || eye>2.5) return false;
    r.list(blocks);r.list(downstairs);r.list(upstairs);r.list(posts);
    r.list(columns);r.list(south);r.list(north);
    const U32 count=r.get<U32>();
    if(!r.ok||count>1000000) return false;
    planes.resize(count);bins.clear();
    for(U32 i=0;i<count;++i) {
        auto& pl=planes[i];
        pl.limits=r.get<Box>();pl.slopeX=r.get<double>();pl.slopeY=r.get<double>();pl.base=r.get<double>();
        r.list(pl.edge);
        if(!r.ok||pl.edge.size()<3) return false;
        for(auto v:pl.limits) if(!std::isfinite(v) || std::abs(v)>32768.) return false;
        auto& q=pl.limits;
        q[0]-=edgeTolerance; q[1]-=edgeTolerance; q[2]+=edgeTolerance; q[3]+=edgeTolerance;
        for(int x=grid8(q[0]);x<=grid8(q[2]);++x)
            for(int y=grid8(q[1]);y<=grid8(q[3]);++y) bins[bucket(x,y)].push_back(i);
    }
    r.array(topo,size_t(cols)*rows);
    r.array(access,size_t(stride)*sy*resolution);
    r.array(sky,size_t(sx)*sy);
    r.array(surface,4*size_t(sx)*sy);
    const U32 n=r.get<U32>();
    if(!r.ok || n>10000000) return false;
    overhead.clear();overhead.reserve(n);
    for(U32 j=0;j<n;++j) {
        const U32 key=r.get<U32>();
        overhead[key]=r.get<Byte>();
    }
    return r.done();
}

bool Ground::Face::covers(double x,double y) const {
    // Include shared seams only at the precision of the original survey polygons.
    bool in=false;
    auto [a,b]=edge.back();
    for(auto [c,d]:edge) {
        if ((b>y)!=(d>y) && x<(c-a)*(y-b)/(d-b)+a) in=!in;
        const double e=edgeTolerance;
        if(x>=std::min(a,c)-e && x<=std::max(a,c)+e &&
           y>=std::min(b,d)-e && y<=std::max(b,d)+e) {
            double u=c-a,v=d-b,dx=x-a,dy=y-b;
            double dot=dx*u+dy*v,den=u*u+v*v;
            double cross=dx*v-dy*u;
            const double gap=dot<=0.?dx*dx+dy*dy:
                dot>=den?(x-c)*(x-c)+(y-d)*(y-d):cross*cross/den;
            if(gap<=e*e)return true;
        }
        a=c;b=d;
    }
    return in;
}

double Ground::terrain(Point p) const {
    const double a=std::clamp((p.x-rx)/cell,0.,cols-1.00001);
    const double b=std::clamp((p.y-ry)/cell,0.,rows-1.00001);
    const int i=int(a),j=int(b),k=i+j*cols;
    const double u=a-i,v=b-j;
    // Keep the mesh diagonal rather than rounding slopes to a bilinear surface.
    if(u>v)return ((1-u)*topo[k]+v*topo[k+cols+1]+(u-v)*topo[k+1])*.01;
    return ((1-v)*topo[k]+u*topo[k+cols+1]+(v-u)*topo[k+cols])*.01;
}

bool Ground::side(Point p) {
    if(!central(p) || p.y<56.8 || p.y>85.8)return false;
    if(std::abs(p.x)>38.05 || (std::abs(p.x)>25.92 && p.y>74.5))return true;
    if(p.y>75 && std::abs(p.x)<25.55)return false;
    return p.lower;
}

double Ground::libraryHeight(Point p) const {
    const double x=std::abs(p.x),y=p.y;
    if(y< -45.) { if(x>(y<=-61.95?40.85:35.82))return 0.; }
    else if(y>57.&&!side(p)) { if(x>(y<=74.96?38.18:25.48))return 0.; }
    else return y>=57. && y<=75.48 && x<38.73?.028:0.;
    const auto& seq=y< -45.?south:north;
    for(size_t i=1;i<seq.size();++i) {
        auto [a,z]=seq[i-1];auto [b,h]=seq[i];
        if(a<=y && y<=b) return z+(h-z)*(y-a)/(b-a);
    }
    return 0.;
}

bool Ground::libraryValid(Point p) const {
    p=layer(p);
    const double x=p.x,y=p.y,r=radius;
    if(x<library[0]+r||x>library[2]-r||y<library[1]+r||y>library[3]-r)return false;
    if(!p.lower && 57.<y && y<74.96 && (std::abs(x)>37.67 || (std::abs(x)>25.12 && y>73.93)))return false;
    for(const auto* arr:{&blocks,p.lower?&downstairs:&upstairs}) {
        for(auto [a,b,c,d]:*arr) if(a-r<x && x<c+r && b-r<y && y<d+r)return false;
    }
    for(const auto* arr:{&posts,&columns}) {
        if(p.lower && arr==&columns)break;
        for(auto [a,b,s]:*arr) if((x-a)*(x-a)+(y-b)*(y-b)<(r+s)*(r+s))return false;
    }
    if(!p.lower && ((-71<y && y< -45)||(56<y && y<93))) {
        const double z=libraryHeight(p);
        for(Point q:{Point{x-r,y},Point{x+r,y},Point{x,y-r},Point{x,y+r}})
            if(std::abs(z-libraryHeight(q))>.25)return false;
    }
    return true;
}

double Ground::lift(Point p) const {
    if(central(p) && (p.y< -44.93||p.y>56.95)) {
        const double v=libraryHeight(p);if(v>.001)return v;
    }
    double u=(p.x-xmin)*2.,v=(p.y-ymin)*2.;
    int i=int(u),j=int(v),width=2*sx;
    if(i<0||j<0||i>=width-1||j>=2*sy-1)return 0.;
    u-=i;v-=j;
    int k=i+width*j;
    double z=((1.-v)*((1.-u)*surface[k]+u*surface[k+1])+
              v*((1.-u)*surface[k+width]+u*surface[k+width+1])-46)*.001;
    const auto it=bins.find(bucket(grid8(p.x),grid8(p.y)));
    if(it!=bins.end()) for(auto idx:it->second) {
        const auto& f=planes[idx];const auto& a=f.limits;
        if(a[0]<=p.x&&p.x<=a[2]&&a[1]<=p.y&&p.y<=a[3]){
            const double face=f.slopeX*p.x+f.slopeY*p.y+f.base;
            if(face>z && f.covers(p.x,p.y)) z=face;
        }
    }
    return z;
}

bool Ground::valid(Point p) const {
    if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>20000||std::abs(p.y)>20000)return false;
    const int i=nearest((p.x-xmin)*resolution), j=nearest((p.y-ymin)*resolution);
    if(i<0||j<0||i>=stride*8||j>=sy*resolution)return false;
    if(!(access[j*stride+(i>>3)] & (1<<(i&7))))return false;
    return !central(p)||libraryValid(p);
}

int Ground::flight(Point p) const {
    int i=nearest(p.x-xmin),j=nearest(p.y-ymin);
    return i>=0&&i<sx&&j>=0&&j<sy?sky[i+sx*j]:0;
}
double Ground::clearance(Point p) const {
    double u=p.x-xmin,v=p.y-ymin;
    int i=int(std::floor(u)),j=int(std::floor(v));
    if(i<0||j<0||i>=sx-1||j>=sy-1)return double(flight(p));
    u-=i;v-=j;
    int k=i+sx*j,a=sky[k],b=sky[k+1],c=sky[k+sx],d=sky[k+sx+1];
    if(!a||!b||!c||!d){
        int hi=std::max({a,b,c,d});
        if(!a)a=hi;
        if(!b)b=hi;
        if(!c)c=hi;
        if(!d)d=hi;
    }
    return ((1.-u)*a+u*b)*(1.-v)+((1.-u)*c+u*d)*v;
}
double Ground::headroom(Point p) const {
    U32 i=U32(nearest((p.x-xmin)*8)),j=U32(nearest((p.y-ymin)*8));
    auto hit=overhead.find((j*sx*8+i)|(p.lower?0x80000000u:0u));
    return hit==overhead.end()||hit->second==255?1000.:std::max(0.,hit->second*.01-eye-.155);
}

Point Ground::step(Point p,double dx,double dy,std::optional<double> feet) const {
    int n=std::max(1,int(std::ceil(std::hypot(dx,dy)/.076)));
    dx/=n;dy/=n;
    p=layer(p);
    double z=height(p);
    for(int k=0;k<n;++k) {
        const Point start=p;
        const double x=p.x+dx,y=p.y+dy;
        auto move=[&](Point q){
            if(!valid(q))return false;
            const double nz=height(q);
            if(std::abs(nz-z)>.195)return false;
            p=q;z=nz;
            return true;
        };
        if(!move({x,y,p.lower})){
            if(dx!=0.)move({x,p.y,p.lower});
            if(dy!=0.)move({p.x,y,p.lower});
        }
        p=layer(p);
        if(feet && *feet>height(p)+headroom(p)+.0001)return start;
    }
    return p;
}
Point Ground::glide(Point p,double dx,double dy) const {
    const int n=std::max(1,int(std::ceil(std::hypot(dx,dy)/.72)));
    dx/=n;dy/=n;
    for(int i=0;i<n;++i){
        if(flight({p.x+dx,p.y+dy})){p.x+=dx;p.y+=dy;}
        else {
            if(dx!=0. && flight({p.x+dx,p.y}))p.x+=dx;
            if(dy!=0. && flight({p.x,p.y+dy}))p.y+=dy;
        }
    }
    return p;
}
bool Ground::safe(Point p,double r) const {
    if(!valid(p))return false;
    const double z=height(p);
    for(Point q:{Point{p.x+r,p.y,p.lower},Point{p.x-r,p.y,p.lower},
                 Point{p.x,p.y+r,p.lower},Point{p.x,p.y-r,p.lower}})
        if(!valid(q) || std::abs(height(q)-z)>.18)return false;
    return true;
}
std::optional<Point> Ground::land(Point p,double limit) const {
    double backupAt=0.;
    std::optional<Point> backup;
    for(double r=0.;r<=limit;r+=(r<8.||backup?.525:r<33.?1.38:2.45)){
        int n=r==0?1:std::min(210,nearest(10.+r*5.2));
        if(backup && r-backupAt>4.4)return backup;
        for(int k=0;k<n;++k){
            const double a=2*pi*k/n+.839*r;
            Point q=layer({p.x+r*std::cos(a),p.y+r*std::sin(a),p.lower});
            if(!safe(q)){
                if(!central(q)||q.lower||q.y<=57.1||q.y>=75.2)continue;
                q.lower=true;
                if(!safe(q))continue;
            }
            if(!backup){backup=q;backupAt=r;}
            bool good=true;
            for(Point v:{Point{2.34,0},Point{-2.34,0},Point{0,2.34},Point{0,-2.34},
                         Point{1.6,1.6},Point{1.6,-1.6},Point{-1.6,1.6},Point{-1.6,-1.6}})
                if(!valid({q.x+v.x,q.y+v.y,q.lower})){good=false;break;}
            if(good)return q;
        }
    }
    return backup;
}
bool Ground::flightLine(Point a,Point b) const {
    std::vector<double> stops{0.,1.};
    const double dx=b.x-a.x,dy=b.y-a.y;
    auto boundaries=[&](double x,double d,double origin){
        if(std::abs(d)<1.e-10)return;
        const int lo=int(std::floor(std::min(x,x+d)-origin-.5))+1;
        const int hi=int(std::ceil(std::max(x,x+d)-origin-.5));
        for(int i=lo;i<hi;++i) {
            double t=(origin+i+.5-x)/d;
            if(t>0. && t<1.)stops.push_back(t);
        }
    };
    boundaries(a.x,dx,xmin);boundaries(a.y,dy,ymin);
    std::sort(stops.begin(),stops.end());
    double last=0.;
    for(double t:stops){
        for(double u:{(t+last)*.5,t}) if(!flight({a.x+u*dx,a.y+u*dy}))return false;
        last=t;
    }
    return true;
}
std::optional<Point> Ground::chooseLanding(Point p) const {
    if(!flight(p))return {};
    p.lower=false;
    const auto goal=land(p);
    if(!goal)return {};
    if(safe(*goal)&&flightLine(p,*goal))return goal;
    for(double r=std::max(0.,distance(p,*goal)-5.25);r<=175.;r+=r<8?.515:1.37){
        int n=std::clamp(int(9+r*6),1,250);
        for(int j=0;j<n;++j) {
            double a=2*pi*j/n+.813*r;
            Point q=layer({p.x+r*std::cos(a),p.y+r*std::sin(a)});
            if(safe(q)&&flightLine(p,q))return q;
        }
    }
    return {};
}
double Ground::facing(Point p,double az) const {
    double best=-1.,ans=az;
    for(int angle:{0,-23,23,-50,50,-81,81,-115,115,-146,146,180}) {
        const double u=std::sin(rad(az+angle)),v=std::cos(rad(az+angle));
        double gap=0.;
        for(double d:{.55,1.22,1.91,2.7,3.55,4.55,5.75,7.,8.55}){
            if(!valid({p.x+d*u,p.y+d*v,p.lower}))break;
            gap=d;
            if(!angle&&d>=3.55)return az;
        }
        if(gap-.019*std::abs(angle)>best){best=gap-.019*std::abs(angle);ans=az+angle;}
    }
    return ans;
}
bool Ground::crossing(Point a,Point b) const {
    const int n=std::max(1,int(std::ceil(distance(a,b)/.074)));
    double dx=(b.x-a.x)/n,dy=(b.y-a.y)/n,z=height(a);
    bool lo=a.lower;
    for(int i=1;i<=n;++i){
        Point q{a.x+i*dx,a.y+i*dy,lo};
        if(!valid(q))return false;
        const double nz=height(q);
        if(std::abs(z-nz)>.193)return false;
        z=nz;lo=side(q);
    }
    return std::abs(z-height(b))<.145;
}

bool Jump::begin(const Ground& g,Point p) {
    if(feet||!g.valid(p))return false;
    const double gap=g.headroom(p);
    if(gap<.092)return false;
    feet=g.height(p);velocity=std::min(3.33,std::sqrt(2.*9.81*gap));
    return true;
}
double Jump::tick(const Ground& g,Point p,double dt) {
    const double z=g.height(p);
    if(!feet)return z+g.eye;
    dt=std::clamp(dt,0.,.065);
    *feet+=dt*(velocity-.5*9.81*dt);
    velocity-=9.81*dt;
    const double high=z+g.headroom(p);
    if(*feet>high){*feet=high;velocity=std::min(0.,velocity);}
    double h=*feet-z;
    if(h<=0.) {reset();return z+g.eye;}
    if(velocity<0 && h<.15){double t=h/.15;h*=t*(2.-t);}
    return z+g.eye+h;
}
} // namespace xa
