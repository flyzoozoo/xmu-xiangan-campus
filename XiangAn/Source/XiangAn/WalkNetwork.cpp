#include "WalkNetwork.h"
#include <deque>
#include <functional>
#include <queue>
#include <tuple>
#include <zlib.h>

namespace xa {
Trail::Trail(std::vector<Point> knots):points(std::move(knots)) {
    at.resize(points.size());
    for(size_t i=1;i<points.size();++i){
        length+=distance(points[i-1],points[i]);at[i]=length;
    }
}
Point Trail::where(double d) const {
    if(d<=0.)return points.front();
    if(d>=length)return points.back();
    const auto i=size_t(std::upper_bound(at.begin(),at.end(),d)-at.begin()-1);
    const auto a=points[i],b=points[i+1];
    const double v=(d-at[i])/(at[i+1]-at[i]);
    return Ground::layer({a.x+v*(b.x-a.x),a.y+v*(b.y-a.y),a.lower});
}
double Trail::yaw(double d,double r) const {
    const auto a=where(std::max(d-r*.44,0.)),b=where(std::min(d+r,length));
    return deg(std::atan2(b.x-a.x,b.y-a.y));
}
std::pair<double,double> Trail::closest(const Ground& floor,Point p,double prior) const {
    double gap=1.e15,s=prior;
    for(size_t i=1;i<points.size() && at[i-1]<=prior+56.;++i){
        if(at[i]<prior-22.)continue;
        const Point a=points[i-1],b=points[i];
        const double dx=b.x-a.x,dy=b.y-a.y;
        const double u=std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/std::max(.000001,dx*dx+dy*dy),0.,1.);
        const Point q{a.x+u*dx,a.y+u*dy,a.lower};
        double dist=distance(q,p);
        if(dist>=gap || (p.lower!=a.lower && std::abs(floor.height(p)-floor.height(q))>1.7))continue;
        gap=dist;s=at[i-1]+u*(at[i]-at[i-1]);
    }
    return {gap,s};
}

bool Network::load(std::span<const Byte> index,std::span<const Byte> policies) {
    if(index.size()<32 || index.size()%4!=0)return false;
    storage.resize(index.size()/4);std::memcpy(storage.data(),index.data(),index.size());
    auto q=Slice(storage);
    m=int(q[0]);width=int(q[1]);height=int(q[2]);shift=int(q[3]);
    const size_t tiles=q[4],count=q[5],edges=q[6],n=q[7];
    if(m<2||m>96||width<=0||height<=0||width>65535||height>65535||width%m||height%m||n>128)return false;
    cols=width/m;area=m*m;
    if(tiles!=size_t(cols)*(height/m)+1 || count<1||count>10000000 ||
       q.size()!=8+tiles*2+count*(5+n)+1+2*edges)return false;
    size_t cursor=8;
    auto take=[&](size_t k){auto part=q.subspan(cursor,k);cursor+=k;return part;};
    pos=take(tiles);offset=take(tiles);nodes=take(count);x=take(count);y=take(count);
    active=take(count);adj=take(count+1);link=take(edges);cost=take(edges);
    landmarks.clear();
    for(size_t j=0;j<n;++j)landmarks.push_back(take(count));
    if(pos.back()!=policies.size()||adj.back()!=edges||offset.back()!=count||
       !std::is_sorted(pos.begin(),pos.end())||!std::is_sorted(offset.begin(),offset.end())||
       !std::is_sorted(adj.begin(),adj.end()))return false;
    for(size_t i=0;i<count;++i)if(nodes[i]>=count||x[i]>=U32(width)||y[i]>=U32(height))return false;
    for(auto i:link)if(i>=count)return false;
    packed.assign(policies.begin(),policies.end());
    return true;
}

namespace {
struct Cell {
    int x=0,y=0;
    bool operator==(const Cell&)const=default;
};
using Cells=std::vector<Cell>;
using Points=std::vector<Point>;
using Ends=std::vector<std::pair<U32,int>>;
double span(Cell a,Cell b){return std::hypot(a.x-b.x,a.y-b.y);}
struct Access {Cell cell; Points way;};
}

// Each search has private scratch buffers. The scene and portal index are read-only.
class Search {
    const Ground& g;
    const Network& net;
    int m;
    std::unordered_map<int,std::vector<Byte>> tiles;
    std::deque<int> fifo;

    Cell cell(Point a)const {
        if(a.lower && std::abs(a.x)<39 && a.y>=57. && a.y<=74.5)a.y+=net.shift;
        return {nearest((a.x-g.xmin)*2),nearest((a.y-g.ymin)*2)};
    }
    Point world(Cell c)const {
        bool lo=c.y>=2*g.sy;
        return Ground::layer({g.xmin+c.x*.5,g.ymin+c.y*.5-(lo?net.shift:0),lo});
    }
    bool inside(Cell p)const{return p.x>=0&&p.x<net.width&&p.y>=0&&p.y<net.height;}
    int tileId(Cell p)const{return (p.y/m)*net.cols+p.x/m;}
    int idx(Cell p)const{return (p.y%m)*m+p.x%m;}
    Cell node(U32 k)const{return {int(net.x[k]),int(net.y[k])};}
    const Byte* tile(int t) {
        auto it=tiles.find(t);
        if(it!=tiles.end())return it->second.data();
        if(t<0||size_t(t+1)>=net.pos.size())return nullptr;
        auto a=net.pos[t],b=net.pos[t+1];
        if(a==b)return nullptr;
        const size_t length=size_t(1+net.offset[t+1]-net.offset[t])*net.area;
        if(length>(1u<<24))return nullptr;
        std::vector<Byte> data(length);
        uLongf amount=uLongf(length);
        if(uncompress(data.data(),&amount,net.packed.data()+a,b-a)!=Z_OK || amount!=length)return nullptr;
        if(fifo.size()>=192){tiles.erase(fifo.front());fifo.pop_front();}
        fifo.push_back(t);
        return tiles.emplace(t,std::move(data)).first->second.data();
    }
    bool home(Cell p) {
        if(!inside(p))return false;
        int t=tileId(p),i=idx(p);
        auto raw=tile(t);
        if(!raw||!raw[i])return false;
        auto base=net.offset[t];
        for(auto k=base;k<net.offset[t+1];++k) {
            if(net.active[net.nodes[k]] && raw[(k-base+1)*net.area+i]!=255)return true;
        }
        return false;
    }
    std::optional<Cell> snap(Point a) {
        auto c=cell(a); double best=1.e9;
        std::optional<Cell> result;
        for(int r=0;r<10;++r){
            for(int j=-r;j<=r;++j)for(int i=-r;i<=r;++i){
                if(std::max(std::abs(i),std::abs(j))!=r)continue;
                Cell p{c.x+i,c.y+j};
                if(!home(p))continue;
                Point b=world(p);double d=distance(a,b);
                if(d<best&&g.crossing(a,b)&&g.crossing(b,a)){best=d;result=p;}
            }
            if(result && best<(r+.51)*.5)break;
        }
        return result;
    }
    // A narrow path between a tree pit and a wall can miss the 50 cm grid.
    // In that case follow the actual 12.5 cm collision cells to the nearest portal.
    std::optional<Access> lead(Point a) {
        if(auto c=snap(a))return Access{*c,{a}};
        struct Fine {int x,y; bool lower;int previous;};
        int x=nearest(a.x*8.),y=nearest(a.y*8.);
        std::vector<Fine> queue{{x,y,Ground::side({x/8.,y/8.,a.lower}),-1}};
        std::unordered_map<I64,int> visited;
        visited[bucket(x,2*y+queue[0].lower)]=0;
        for(int k=0;k<int(queue.size())&&k<48000;++k) {
            const auto v=queue[k];
            const Point p{v.x/8.,v.y/8.,v.lower};
            const double z=g.height(p);
            if(v.x%4==0&&v.y%4==0) {
                auto c=cell(p);
                if(home(c)&&std::abs(g.height(world(c))-z)<.125) {
                    Points path,way{a};
                    for(int i=k;i>=0;i=queue[i].previous){
                        const auto& u=queue[i];path.push_back({u.x/8.,u.y/8.,u.lower});
                    }
                    path.push_back(a);std::reverse(path.begin(),path.end());
                    for(size_t i=0;i+1<path.size();){
                        auto to=std::min(path.size()-1,i+72);
                        while(to>i+1&&!g.crossing(path[i],path[to]))to=i+std::max(size_t(1),(to-i)*2/3);
                        if(distance(way.back(),path[to])>.0001)way.push_back(path[to]);
                        i=to;
                    }
                    return Access{c,std::move(way)};
                }
            }
            for(auto d:{Cell{1,0},Cell{-1,0},Cell{0,1},Cell{0,-1}}) {
                int i=v.x+d.x,j=v.y+d.y;
                Point q=Ground::layer({i/8.,j/8.,v.lower});
                auto key=bucket(i,2*j+q.lower);
                if(visited.contains(key)||!g.valid(q)||std::abs(g.height(q)-z)>.175)continue;
                visited[key]=int(queue.size());queue.push_back({i,j,q.lower,k});
            }
        }
        return {};
    }
    std::optional<int> local(Cell p,U32 exitNode,Cells* path=nullptr) {
        const int t=tileId(p);
        const auto raw=tile(t);int j=idx(p);
        const auto first=net.offset[t];auto k=first;
        while(k<net.offset[t+1]&&net.nodes[k]!=exitNode)++k;
        if(!raw||k==net.offset[t+1])return {};
        const auto base=(k-first+1)*net.area;
        if(raw[base+j]==255)return {};
        double d=0.;
        if(path)path->push_back(p);
        for(int steps=0;steps<net.area;++steps){
            int dir=int(raw[base+j])-(m+1);
            if(!dir)return std::max(0,nearest(d));
            int next=j+dir;
            if(next<0||next>=net.area||std::abs(next%m-j%m)>1||std::abs(next/m-j/m)>1)return {};
            d+=(std::abs(dir)==1||std::abs(dir)==m?.25:.35355339059)*(raw[j]+raw[next]);
            if(path)path->push_back({p.x/m*m+next%m,p.y/m*m+next/m});
            j=next;
        }
        return {};
    }
    Ends exits(Cell p) {
        int t=tileId(p); Ends out;
        for(auto i=net.offset[t];i<net.offset[t+1];++i){
            auto n=net.nodes[i];
            if(net.active[n])if(auto d=local(p,n))out.emplace_back(n,*d);
        }
        return out;
    }
    Cells nearby(Cell start,Cell finish) {
        const auto raw=tile(tileId(start));if(!raw)return {};
        int from=idx(start),goal=idx(finish);
        std::vector<int> pred(net.area,-1);
        std::vector<double> cost(net.area,1.e20);
        using Pair=std::pair<double,int>;
        std::priority_queue<Pair,std::vector<Pair>,std::greater<Pair>> queue;
        queue.emplace(0.,from);cost[from]=0.;
        while(!queue.empty()){
            auto [price,pos]=queue.top();queue.pop();
            if(pos==goal){
                Cells out;
                for(int p=pos;p>=0;p=pred[p])out.push_back({start.x/m*m+p%m,start.y/m*m+p/m});
                std::reverse(out.begin(),out.end());return out;
            }
            if(price>cost[pos]+.0001)continue;
            for(int offset:{-m-1,-m,-m+1,-1,1,m-1,m,m+1}){
                const int next=pos+offset;
                if(next<0||next>=net.area||std::abs(next%m-pos%m)>1||!raw[next])continue;
                double trial=price+(std::abs(offset)==1||std::abs(offset)==m?.25:.35355339059)*(raw[pos]+raw[next]);
                if(trial<cost[next]){
                    pred[next]=pos;cost[next]=trial;queue.emplace(trial,next);
                }
            }
        }
        return {};
    }
    // A* over portals. Lower bounds use all exits of the destination tile.
    Cells portals(Cell a,Cell b) {
        const auto finish=exits(b),start=exits(a);
        if(finish.empty()||start.empty())return {};
        const I64 inf=std::numeric_limits<I64>::max()/4;
        std::vector<std::pair<I64,I64>> bounds;
        for(const auto& d:net.landmarks){
            I64 lo=inf,hi=-inf;
            for(auto [i,w]:finish){
                lo=std::min(lo,I64(d[i])+w);
                hi=std::max(hi,I64(d[i])-w);
            }
            bounds.emplace_back(lo,hi);
        }
        auto heuristic=[&](U32 p){
            I64 best=0;
            for(size_t j=0;j<bounds.size();++j){
                I64 v=net.landmarks[j][p];
                best=std::max(best,std::max(bounds[j].first-v,v-bounds[j].second));
            }
            return best;
        };
        using Item=std::tuple<I64,I64,U32>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> queue;
        std::vector<I64> cost(net.x.size(),inf);
        std::vector<int> pred(net.x.size(),-1);
        for(auto [i,w]:start){cost[i]=w;queue.emplace(w+heuristic(i),-w,i);}
        I64 best=inf;int winner=-1;
        while(!queue.empty()){
            auto [bound,neg,p]=queue.top();queue.pop();
            if(bound>=best)break;
            if(-neg>cost[p])continue;
            for(auto [i,w]:finish)if(p==i&&w-neg<best){best=w-neg;winner=int(p);}
            for(U32 e=net.adj[p];e<net.adj[p+1];++e){
                const U32 n=net.link[e];
                const I64 sum=-neg+net.cost[e];
                if(sum>=cost[n])continue;
                cost[n]=sum;pred[n]=int(p);
                queue.emplace(sum+heuristic(n),-sum,n);
            }
        }
        if(winner<0)return {};
        std::vector<U32> trace;
        for(int p=winner;p>=0;p=pred[p])trace.push_back(U32(p));
        std::reverse(trace.begin(),trace.end());
        Cells result,part;
        if(!local(a,trace.front(),&result))return {};
        for(size_t i=1;i<trace.size();++i){
            Cell u=node(trace[i-1]),v=node(trace[i]);
            if(tileId(u)==tileId(v)){
                part.clear();
                if(!local(u,trace[i],&part))return {};
                result.insert(result.end(),part.begin()+1,part.end());
            }else result.push_back(v);
        }
        part.clear();
        if(!local(b,trace.back(),&part))return {};
        result.insert(result.end(),part.rbegin()+1,part.rend());
        return result;
    }
    int price(Cell p){
        if(!inside(p))return 0;
        auto raw=tile(tileId(p));
        return raw?raw[idx(p)]:0;
    }
    bool afford(Cell a,Cell b,double limit){
        int n=std::max(1,2*std::max(std::abs(b.x-a.x),std::abs(b.y-a.y)));
        double dx=double(b.x-a.x)/n,dy=double(b.y-a.y)/n,total=0.;
        Cell last{-1,-1};int c=0;
        for(int j=0;j<=n;++j){
            Cell p{nearest(a.x+j*dx),nearest(a.y+j*dy)};
            if(p!=last){c=price(p);if(!c)return false;last=p;}
            total+=c*((j==0||j==n)?.5:1.);
        }
        return total*span(a,b)<=limit*n;
    }
    Cells trim(std::span<const Cell> raw) {
        const size_t last=raw.size()-1;
        Cells way{raw[0]};
        std::vector<double> prefix(last+1);
        int prior=price(raw[0]);
        for(size_t i=1;i<=last;++i){
            int v=price(raw[i]);double d=span(raw[i],raw[i-1]);
            if(d>2.)return Cells(raw.begin(),raw.end());
            prefix[i]=prefix[i-1]+d*.5*(v+prior);prior=v;
        }
        for(size_t i=0;i<last;){
            auto ok=[&](size_t k){return afford(raw[i],raw[i+k],(prefix[i+k]-prefix[i])*1.095);};
            size_t lo=1,hi=std::min(size_t(56),last-i);
            if(hi>1&&ok(hi))lo=hi;
            else while(lo<hi){
                size_t mid=(lo+hi+1)/2;
                if(ok(mid))lo=mid;else hi=mid-1;
            }
            i+=lo;way.push_back(raw[i]);
        }
        return way;
    }
public:
    Search(const Ground& ground,const Network& network):g(ground),net(network),m(network.m){}
    Trail plan(Point a,Point b) {
        if(!g.valid(a)||!g.valid(b))return {};
        auto from=lead(a);if(!from)return {};
        auto to=lead(b);if(!to)return {};
        Cells raw;
        if(tileId(from->cell)==tileId(to->cell))raw=nearby(from->cell,to->cell);
        if(raw.empty())raw=portals(from->cell,to->cell);
        if(raw.empty())return {};
        // Never shortcut a floor transition. For the narrow service lane use
        // both sides of the measured jog instead of cutting through the hedge.
        auto collect=[&](bool reduce) {
            Points out=from->way;
            size_t start=0;
            for(size_t i=1;i<=raw.size();++i) {
                if(i<raw.size()&&std::abs(raw[i].y-raw[i-1].y)<=2)continue;
                if(start && std::abs(raw[start].y-raw[start-1].y)<40){
                    Point l{-682.699,-212.71},r{-682.699,-206.59};
                    if(raw[start].y<raw[start-1].y)std::swap(l,r);
                    out.push_back(l);out.push_back(r);
                }
                std::span<const Cell> group(raw.data()+start,i-start);
                Cells shortened;
                if(reduce&&group.size()>1){shortened=trim(group);group=shortened;}
                for(auto c:group){
                    auto p=world(c);
                    if(distance(p,out.back())>.0001)out.push_back(p);
                }
                start=i;
            }
            for(auto it=to->way.rbegin();it!=to->way.rend();++it) {
                if(distance(*it,out.back())>.0001)out.push_back(*it);
                else if(out.size()>1)out.back()=*it;
            }
            if(out.size()==1)out={a,b};
            return out;
        };
        for(bool reduce:{true,false}) {
            auto path=collect(reduce);bool ok=true;
            for(size_t i=1;i<path.size();++i){
                if(!g.crossing(path[i-1],path[i])){ok=false;break;}
            }
            if(ok)return Trail(std::move(path));
        }
        return {};
    }
};

Trail Network::plan(const Ground& ground,Point start,Point end)const {
    return Search(ground,*this).plan(start,end);
}
} // namespace xa
