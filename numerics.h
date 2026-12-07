

#ifndef NUMERICS_H
#define NUMERICS_H

#include <vector>
#include "common.h"
#include "report.h"

class Curve;
class PlottedFunction;
class Viewport;


template <typename G>
double goldenMin(G g, double a, double b, int iters = 100) {
    const double r = 0.6180339887498949;
    double c = b - r * (b - a), d = a + r * (b - a), gc = g(c), gd = g(d);
    for (int i = 0; i < iters; ++i) {
        if (gc < gd) { b = d; d = c; gd = gc; c = b - r * (b - a); gc = g(c); }
        else         { a = c; c = d; gc = gd; d = a + r * (b - a); gd = g(d); }
    }
    return 0.5 * (a + b);
}



template <typename F>
std::vector<Crossing> findZeros(F f, double a, double b, int n = 4000) {
    std::vector<double> xs(n + 1), ys(n + 1);
    std::vector<char> ok(n + 1);
    for (int i = 0; i <= n; ++i) {
        xs[i] = a + (b - a) * i / n;
        ok[i] = f(xs[i], ys[i]);
    }
    std::vector<Crossing> out;
    auto sgn = [](double v) { return (v > 0) - (v < 0); };
    for (int i = 0; i <= n; ++i) {
        if (!ok[i]) continue;
        if (ys[i] == 0.0) {                              
            if (!(i > 0 && ok[i - 1] && ys[i - 1] == 0.0)) out.push_back({xs[i], false});
            continue;
        }
        if (i < n && ok[i + 1] && sgn(ys[i]) * sgn(ys[i + 1]) < 0) {
            double lo = xs[i], hi = xs[i + 1], flo = ys[i];
            bool failed = false;
            for (int it = 0; it < 200; ++it) {
                double mid = 0.5 * (lo + hi), fm;
                if (mid == lo || mid == hi) break;
                if (!f(mid, fm)) { failed = true; break; }
                if (fm == 0.0) { lo = hi = mid; break; }
                if (sgn(fm) == sgn(flo)) { lo = mid; flo = fm; } else hi = mid;
            }
            double root = 0.5 * (lo + hi), fr;
            if (!failed && f(root, fr) &&
                std::fabs(fr) < 1e-6 * (1.0 + std::fabs(ys[i]) + std::fabs(ys[i + 1])))
                out.push_back({root, false});
        } else if (i > 0 && i < n && ok[i - 1] && ok[i + 1] &&
                   sgn(ys[i - 1]) == sgn(ys[i]) && sgn(ys[i + 1]) == sgn(ys[i]) &&
                   std::fabs(ys[i]) <= std::fabs(ys[i - 1]) && std::fabs(ys[i]) <= std::fabs(ys[i + 1])) {
            auto g = [&](double x) { double y; return f(x, y) ? std::fabs(y) : INFINITY; };
            double xm = goldenMin(g, xs[i - 1], xs[i + 1]);
            if (g(xm) < 1e-9) out.push_back({xm, true});
        }
    }
    std::sort(out.begin(), out.end(), [](const Crossing& p, const Crossing& q) { return p.x < q.x; });
    std::vector<Crossing> uniq;                     
    for (const Crossing& c : out)
        if (uniq.empty() || std::fabs(c.x - uniq.back().x) > 1e-7 * (1.0 + std::fabs(c.x))) uniq.push_back(c);
    return uniq;
}



template <typename F>
double derivativeAt(F f, double x) {
    const double nan = std::nan("");
    double h = 1e-6 * std::max(1.0, std::fabs(x));
    double a, b, c, d;
    bool L = f(x - 2 * h, a) && f(x - h, b);
    bool R = f(x + h, c) && f(x + 2 * h, d);
    if (L && R) {
        double sl = (b - a) / h, sr = (d - c) / h, mid = (c - b) / (2 * h);
        double mx = std::max({std::fabs(sl), std::fabs(sr), std::fabs(mid)});
        double dev = std::max({std::fabs(sl - sr), std::fabs(sl - mid), std::fabs(sr - mid)});
        if (dev > 1e-3 * (1.0 + mx)) return nan;           
        double H = 1e-3 * std::max(1.0, std::fabs(x)), p1, m1, p2, m2;
        if (f(x + H, p1) && f(x - H, m1) && f(x + H / 2, p2) && f(x - H / 2, m2)) {
            double d1 = (p1 - m1) / (2 * H), d2 = (p2 - m2) / H;
            return (4 * d2 - d1) / 3.0;
        }
        return mid;
    }
    if (L != R) {                                          
        int dir = R ? +1 : -1;
        auto q = [&](double hh, double& out) {
            double u, v;
            if (!f(x + dir * hh, u) || !f(x + dir * 2 * hh, v)) return false;
            out = (v - u) / (dir * hh); return true;
        };
        double s1, s2;
        if (!q(1e-6, s1) || !q(1e-10, s2)) return nan;
        if (std::fabs(s2) > 10 * std::fabs(s1) && std::fabs(s2) > 1e3) return s2 > 0 ? INFINITY : -INFINITY;
        return s1;
    }
    return nan;
}


double angleBetween(double m1, double m2);
double slopeOf(const Curve& c, double x);                 

std::vector<Discontinuity> findDiscontinuities(const Curve& c, double a, double b, int n = 4000);
std::vector<Asymptote> findAsymptotes(const Curve& c, const std::vector<Discontinuity>& d);
CurveReport analyzeCurve(const PlottedFunction& c, const Viewport& view);

#endif
