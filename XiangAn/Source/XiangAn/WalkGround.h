// Campus coordinates are in metres, +Y north. Only the renderer uses centimetres.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace xa {
using Byte = std::uint8_t;
using U32 = std::uint32_t;
using I64 = std::int64_t;
struct Point {
    double x{}, y{};
    bool lower{};
};
struct View {
    Point p;
    double az{}, pitch{};
};
constexpr double pi = 3.14159265358979323846;
inline double rad(double a) { return a * (pi/180.); }
inline double deg(double a) { return a * (180./pi); }
inline double delta(double a, double b) { return std::remainder(b-a,360.); }
inline double distance(Point a, Point b) { return std::hypot(a.x-b.x,a.y-b.y); }
// Match round-to-even in the source masks, including negative tie coordinates.
inline int nearest(double v) {
    const double a = std::floor(v);
    const int i = int(a);
    return i + (v-a>.5 || (v-a==.5 && (i&1)));
}
inline I64 bucket(int a, int b) { return I64(a)*4294967296LL + U32(b); }

class Ground {
    using Box = std::array<double,4>;
    using Post = std::array<double,3>;
    using Vec2 = std::array<double,2>;
    struct Face {
        Box limits{};
        double slopeX{}, slopeY{}, base{};
        std::vector<Vec2> edge;
        bool covers(double x, double y) const;
    };
    double rx{},ry{},cell{},radius{};
    int cols{},rows{},resolution{},stride{};
    Box library{};
    std::vector<Box> blocks, downstairs, upstairs;
    std::vector<Post> posts, columns;
    std::vector<Vec2> south, north;
    std::vector<Face> planes;
    std::unordered_map<I64,std::vector<U32>> bins;
    std::vector<std::int16_t> topo;
    std::vector<Byte> access,sky,surface;
    std::unordered_map<U32,Byte> overhead;
    static bool central(Point p) { return std::abs(p.x)<62.8 && p.y> -80.2 && p.y<94.2; }
    double libraryHeight(Point p) const;
    bool libraryValid(Point p) const;
    double lift(Point p) const;
public:
    double xmin{},ymin{},eye{},speed{},fov{};
    int sx{},sy{};
    bool load(std::span<const Byte> input);
    static bool side(Point p);
    static Point layer(Point p) {p.lower=side(p);return p;}
    double terrain(Point p) const;
    double height(Point p) const {return terrain(p)+lift(p);}
    int flight(Point p) const;
    double clearance(Point p) const;
    bool valid(Point p) const;
    bool safe(Point p, double room=.64) const;
    double headroom(Point p) const;
    Point step(Point p,double dx,double dy,std::optional<double> feet={}) const;
    Point glide(Point p,double dx,double dy) const;
    std::optional<Point> land(Point p,double limit=175.) const;
    bool flightLine(Point a,Point b) const;
    std::optional<Point> chooseLanding(Point p) const;
    double facing(Point p,double az) const;
    bool crossing(Point a,Point b) const;
};

struct Jump {
    std::optional<double> feet;
    double velocity{};
    void reset(){feet.reset();velocity=0.;}
    bool begin(const Ground& g,Point p);
    double tick(const Ground& g,Point p,double dt);
};
} // namespace xa
