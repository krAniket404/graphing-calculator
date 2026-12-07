
#ifndef REPORT_H
#define REPORT_H

#include <string>
#include <vector>
#include "common.h"

struct Crossing { double x; bool touch; };            

struct Asymptote {
    enum Kind { Vertical, Horizontal, Oblique } kind;
    double slope;        
    double offset;       
    std::string side;    
};

struct Discontinuity {
    enum Kind { Removable, Jump, Infinite, DomainEdge } kind;
    double x;
    double left, right;  
    std::string note;
};

struct CurveReport {
    std::string label;
    std::vector<Crossing> roots;
    std::vector<double> rootSlopes;
    bool hasYIntercept = false;
    double yIntercept = 0, slopeAtY = 0;
    std::vector<Asymptote> asymptotes;
    std::vector<Discontinuity> discontinuities;
};

struct Intersection {
    std::size_t a, b;      
    Point2D p;
    double slopeA, slopeB, angleDeg;
    bool touch;
};

#endif
