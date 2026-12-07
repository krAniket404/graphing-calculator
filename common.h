
#ifndef COMMON_H
#define COMMON_H

#include <algorithm>
#include <atomic>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

constexpr double PI = 3.14159265358979323846;





class GraphError : public std::runtime_error {
public:
    explicit GraphError(const std::string& m) : std::runtime_error(m) {}
};
class ParseError : public GraphError {      
public:
    explicit ParseError(const std::string& m) : GraphError(m) {}
};
class DomainError : public GraphError {     
public:
    explicit DomainError(const std::string& m) : GraphError(m) {}
};
class InputError : public GraphError {      
public:
    explicit InputError(const std::string& m) : GraphError(m) {}
};
class EndOfInput : public GraphError {      
public:
    EndOfInput() : GraphError("end of input") {}
};




class Point2D {
public:
    double x, y;
    Point2D(double px = 0.0, double py = 0.0) : x(px), y(py) {}

    Point2D operator+(const Point2D& o) const { return Point2D(x + o.x, y + o.y); }
    Point2D operator-(const Point2D& o) const { return Point2D(x - o.x, y - o.y); }
    Point2D operator*(double k) const { return Point2D(x * k, y * k); }
    bool operator==(const Point2D& o) const {          
        return std::fabs(x - o.x) < 1e-7 && std::fabs(y - o.y) < 1e-7;
    }
    bool operator<(const Point2D& o) const { return x < o.x || (x == o.x && y < o.y); }

    friend std::ostream& operator<<(std::ostream& out, const Point2D& p);
};




template <typename T>
T clampValue(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }


template <typename T>
T percentile(std::vector<T> v, double p) {
    if (v.empty()) throw InputError("percentile of empty data");
    std::size_t k = static_cast<std::size_t>(clampValue(p, 0.0, 1.0) * (v.size() - 1));
    std::nth_element(v.begin(), v.begin() + k, v.end());
    return v[k];
}





struct Style { const char* name; int ansi; char glyph; };
constexpr int STYLE_COUNT = 8;
const Style& styleOf(int index);

class Ansi {
public:
    static bool enabled;                       
    static std::string on(int code, bool bold = false);
    static std::string off();
};





class FormatGuard {
    std::ostream& out_;
    std::ios_base::fmtflags flags_;
    std::streamsize prec_, width_;
    char fill_;
public:
    explicit FormatGuard(std::ostream& o)
        : out_(o), flags_(o.flags()), prec_(o.precision()), width_(o.width()), fill_(o.fill()) {}
    ~FormatGuard() { out_.flags(flags_); out_.precision(prec_); out_.width(width_); out_.fill(fill_); }
};

std::string fmt(double v, int significant = 6);   
std::ostream& rule(std::ostream& out);            
std::ostream& operator<<(std::ostream& out, const std::vector<double>& v);


class Trace {
public:
    static bool enabled;
    static void log(const std::string& msg);
};

#endif
