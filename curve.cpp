#include "curve.h"
#include "functions.h"
#include "numerics.h"

#include <cctype>

std::atomic<int> Curve::live_{0};

Curve::Curve() { ++live_; Trace::log("Curve()"); }
Curve::Curve(const Curve&) { ++live_; }
Curve::~Curve() { --live_; Trace::log("~Curve()"); }

bool Curve::tryValue(double x, double& y) const noexcept {
    try {
        y = value(x);
        return std::isfinite(y);
    } catch (...) {
        return false;
    }
}


std::string ExpressionCurve::normalize(const std::string& text) {
    std::string s;
    for (char ch : text)
        if (!std::isspace(static_cast<unsigned char>(ch))) s += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    std::size_t eq = s.find('=');                    
    if (eq != std::string::npos) {
        std::string lhs = s.substr(0, eq);
        if (lhs == "y" || lhs == "f(x)" || lhs == "g(x)" || lhs == "h(x)") s = s.substr(eq + 1);
        else throw ParseError("Only y = f(x) form is supported");
    }
    if (s.empty()) throw ParseError("Empty expression");
    return s;
}

ExpressionCurve::ExpressionCurve(const std::string& text) : expr_(normalize(text)) {
    Trace::log("ExpressionCurve(" + expr_ + ")");
    
    static const double probes[] = {0.5, 2.0, -1.3, 3.7, 0.1234};
    try {
        for (double x : probes) {
            try { ExpressionParser(expr_, x).evaluate(); }
            catch (const DomainError&) {  }
            catch (const std::logic_error&) { throw ParseError("Invalid number in expression"); }
        }
    } catch (const GraphError& e) {
        Trace::log(std::string("rejecting expression: ") + e.what());
        throw;                                       
    }
}
ExpressionCurve::~ExpressionCurve() { Trace::log("~ExpressionCurve()"); }

double ExpressionCurve::value(double x) const {
    try {
        return ExpressionParser(expr_, x).evaluate();
    } catch (const std::logic_error&) {              
        throw ParseError("Invalid number in expression");
    }
}

std::istream& operator>>(std::istream& in, ExpressionCurve& c) {
    std::string line;
    if (std::getline(in >> std::ws, line)) c.expr_ = ExpressionCurve::normalize(line);
    return in;
}


PlottedFunction::PlottedFunction(const std::string& expr, int style)
    : ExpressionCurve(expr), style_(style) {
    Trace::log("PlottedFunction(" + expr_ + ")");
}
PlottedFunction::~PlottedFunction() { Trace::log("~PlottedFunction()"); }

namespace {
struct Sample { double x, y; bool ok; };



class CurveDrawer {
    const PlottedFunction& f_;
    Canvas& cv_;
    int budget_ = 250000;                           
    Sample eval(double x) { --budget_; Sample s{x, 0, false}; s.ok = f_.tryValue(x, s.y); return s; }

    void plotEnd(const Sample& s) {
        if (!s.ok) return;
        int r, c;
        if (cv_.toCell(s.x, s.y, r, c)) cv_.put(r, c, f_.glyph(), f_.style(), 2, true);
    }
    void segment(const Sample& p, const Sample& q, int depth) {
        if (!p.ok && !q.ok) return;
        const double R = cv_.rows();
        double rp = p.ok ? cv_.rowOf(p.y) : 0, rq = q.ok ? cv_.rowOf(q.y) : 0;
        if (p.ok && q.ok && ((rp < -0.5 && rq < -0.5) || (rp > R - 0.5 && rq > R - 0.5))) return;
        if (p.ok && q.ok && std::fabs(rp - rq) <= 1.0) { plotEnd(p); plotEnd(q); return; }
        if (depth >= 20 || budget_ <= 0) { plotEnd(p); plotEnd(q); return; }
        Sample m = eval(0.5 * (p.x + q.x));
        segment(p, m, depth + 1);
        segment(m, q, depth + 1);
    }
public:
    CurveDrawer(const PlottedFunction& f, Canvas& cv) : f_(f), cv_(cv) {}
    void run() {
        const int n = cv_.cols() * 4;
        const Viewport& v = cv_.viewport();
        Sample prev = eval(v.xmin());
        for (int i = 1; i <= n; ++i) {
            Sample cur = eval(v.xmin() + (v.xmax() - v.xmin()) * i / n);
            segment(prev, cur, 0);
            prev = cur;
        }
    }
};
}  

void PlottedFunction::draw(Canvas& canvas) const {
    CurveDrawer(*this, canvas).run();
}

void PlottedFunction::drawFeatures(Canvas& cv, const CurveReport& r) const {
    for (const Asymptote& a : r.asymptotes) {
        if (a.kind == Asymptote::Vertical) cv.vline(a.offset, ':', style_, 1);
        else cv.line(a.slope, a.offset, '.', style_, 1);
    }
    for (const Crossing& c : r.roots) cv.mark(c.x, 0.0, 'o', style_, 3);
    if (r.hasYIntercept) cv.mark(0.0, r.yIntercept, 'o', style_, 3);
}

CurveReport PlottedFunction::analyze(const Viewport& view) const {
    return analyzeCurve(*this, view);                
}
