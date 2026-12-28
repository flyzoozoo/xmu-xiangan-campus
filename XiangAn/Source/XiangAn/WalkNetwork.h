#pragma once
#include "WalkGround.h"

namespace xa {
// A trail has an explicit floor at each knot. XY proximity alone never selects a floor.
struct Trail {
    std::vector<Point> points;
    std::vector<double> at;
    double length{};
    Trail() = default;
    explicit Trail(std::vector<Point> knots);
    Point where(double d) const;
    double yaw(double d,double r=1.65) const;
    std::pair<double,double> closest(const Ground&,Point p,double prior) const;
    explicit operator bool() const { return points.size()>=2; }
};

class Search;
class Network {
    friend class Search;
    std::vector<U32> storage;
    std::vector<Byte> packed;
    using Slice = std::span<const U32>;
    Slice pos,offset,nodes,x,y,active,adj,link,cost;
    std::vector<Slice> landmarks;
    int m{},width{},height{},shift{},cols{},area{};
public:
    Network() = default;
    Network(const Network&)=delete;
    Network& operator=(const Network&)=delete;
    bool load(std::span<const Byte> index,std::span<const Byte> policies);
    Trail plan(const Ground& ground,Point origin,Point destination) const;
};
}
