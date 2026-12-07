#include "numerics.h"
#include "curve.h"

#include <map>

double angleBetween(double m1, double m2) {
    if (std::isnan(m1) || std::isnan(m2)) return std::nan("");
    double d = std::fabs(std::atan(m1) - std::atan(m2));
    if (d > PI / 2) d = PI - d;
    return d * 180.0 / PI;
}

double slopeOf(const Curve& c, double x) {
    auto f = [&](double t, double& y) { return c.tryValue(t, y); };
    return derivativeAt(f, x);
}

namespace {


bool diverges(const Curve& f, double c, int dir) {
    double prev = -1, v = 0;
    const double ds[] = {1e-3, 1e-6, 1e-9, 1e-12};
    double vals[4];
    for (int i = 0; i < 4; ++i) {
        if (!f.tryValue(c + dir * ds[i], v)) return false;
        vals[i] = std::fabs(v);
        if (vals[i] < prev) return false;
        prev = vals[i];
    }
    return vals[3] - vals[2] > 1.0 && vals[3] > 10.0;
}

Discontinuity classify(const Curve& f, double c, const std::string& where) {
    Discontinuity d{Discontinuity::Removable, c, std::nan(""), std::nan(""), where};
    double eps = 1e-7 * (1.0 + std::fabs(c));
    f.tryValue(c - eps, d.left);
    f.tryValue(c + eps, d.right);
    if (diverges(f, c, -1) || diverges(f, c, +1)) {
        d.kind = Discontinuity::Infinite;
        d.note = "function blows up (vertical asymptote)";
    } else if (std::fabs(d.left - d.right) > 1e-4 * (1.0 + std::fabs(d.left))) {
        d.kind = Discontinuity::Jump;
        d.note = "jump discontinuity";
    } else {
        d.note = "removable (hole)";
    }
    return d;
}

double snap(double v, double scale) { return std::round(v * scale) / scale; }

}  

std::vector<Discontinuity> findDiscontinuities(const Curve& f, double a, double b, int n) {
    std::vector<double> xs;
    for (int i = 0; i <= n; ++i) xs.push_back(a + (b - a) * i / n);
    
    
    auto addIfUndefined = [&](double x) { double y; if (!f.tryValue(x, y)) xs.push_back(x); };
    for (double k = std::ceil(a * 2) / 2; k <= b; k += 0.5) addIfUndefined(k);
    for (double k = std::ceil(a / (PI / 2)); k * PI / 2 <= b; ++k) addIfUndefined(k * PI / 2);
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end(), [](double p, double q) { return std::fabs(p - q) < 1e-9; }), xs.end());
    const int N = static_cast<int>(xs.size());

    std::vector<double> ys(N, 0.0);
    std::vector<char> ok(N);
    for (int i = 0; i < N; ++i) ok[i] = f.tryValue(xs[i], ys[i]);

    std::vector<Discontinuity> found;

    
    auto boundary = [&](double def, double undef) {
        double y;
        for (int it = 0; it < 200; ++it) {
            double mid = 0.5 * (def + undef);
            if (mid == def || mid == undef) break;
            if (f.tryValue(mid, y)) def = mid; else undef = mid;
        }
        return def;
    };
    auto domainEdge = [&](double def, double undef, bool definedOnRight) {
        double c = snap(boundary(def, undef), 1e9);
        int dir = definedOnRight ? +1 : -1;
        if (diverges(f, c, dir)) {
            Discontinuity d{Discontinuity::Infinite, c, std::nan(""), std::nan(""),
                            definedOnRight ? "blows up as x -> c from the right" : "blows up as x -> c from the left"};
            found.push_back(d);
        } else {
            Discontinuity d{Discontinuity::DomainEdge, c, std::nan(""), std::nan(""),
                            definedOnRight ? "undefined to the left of x = c" : "undefined to the right of x = c"};
            found.push_back(d);
        }
    };

    
    for (int i = 0; i < N;) {
        if (ok[i]) { ++i; continue; }
        int s = i;
        while (i < N && !ok[i]) ++i;
        int e = i - 1;
        bool leftDef = s > 0, rightDef = e < N - 1;
        if (leftDef && rightDef && s == e) {
            found.push_back(classify(f, xs[s], "undefined at this single point"));
        } else {
            if (leftDef) domainEdge(xs[s - 1], xs[s], false);
            if (rightDef) domainEdge(xs[e + 1], xs[e], true);
        }
    }

    
    auto dlt = [&](int i) { return (i >= 0 && i + 1 < N && ok[i] && ok[i + 1]) ? std::fabs(ys[i + 1] - ys[i]) : -1.0; };
    int candidates = 0;
    for (int i = 0; i + 1 < N && candidates < 400; ++i) {
        if (!ok[i] || !ok[i + 1]) continue;
        double d = dlt(i), nb = std::max(dlt(i - 1), dlt(i + 1));
        bool spike = d > 2.5 * std::max(nb, 0.0) + 1e-9 && (nb >= 0 || d > 1.0);
        double lo = xs[i], hi = xs[i + 1];
        if (spike) {
            ++candidates;
            double flo = ys[i], fhi = ys[i + 1], fm;
            bool hole = false;
            for (int it = 0; it < 200 && hi - lo > 4e-16 * (1.0 + std::fabs(lo)); ++it) {
                double mid = 0.5 * (lo + hi);
                if (mid == lo || mid == hi) break;
                if (!f.tryValue(mid, fm)) { hole = true; break; }
                if (std::fabs(fm - flo) >= std::fabs(fhi - fm)) { hi = mid; fhi = fm; } else { lo = mid; flo = fm; }
            }
            if (hole) continue;
            if (std::fabs(fhi - flo) > 1e-4 * (1.0 + std::fabs(flo) + std::fabs(fhi))) {
                Discontinuity d2 = classify(f, snap(0.5 * (lo + hi), 1e9), "");
                if (d2.kind != Discontinuity::Removable) found.push_back(d2);
            }
        }
        
        if (i > 0 && ok[i - 1]) {
            double yi = std::fabs(ys[i]);
            if (yi > 10 && yi > std::fabs(ys[i - 1]) && yi > std::fabs(ys[i + 1]) &&
                yi > 3 * std::max(std::fabs(ys[i - 1]), std::fabs(ys[i + 1]))) {
                auto g = [&](double x) { double y; return f.tryValue(x, y) ? -std::fabs(y) : -INFINITY; };
                double xm = goldenMin(g, xs[i - 1], xs[i + 1]);
                double ym;
                bool defined = f.tryValue(xm, ym);
                if (!defined || std::fabs(ym) > std::max(1e6, 10 * yi)) {
                    Discontinuity d{Discontinuity::Infinite, snap(xm, 1e8), std::nan(""), std::nan(""),
                                    "function blows up (vertical asymptote)"};
                    found.push_back(d);
                }
            }
        }
    }

    std::sort(found.begin(), found.end(), [](const Discontinuity& p, const Discontinuity& q) { return p.x < q.x; });
    std::vector<Discontinuity> uniq;
    for (const Discontinuity& d : found) {
        if (!uniq.empty() && std::fabs(d.x - uniq.back().x) < 1e-5 * (1.0 + std::fabs(d.x))) {
            if (d.kind == Discontinuity::Infinite && uniq.back().kind != Discontinuity::Infinite)
                uniq.back() = d;
            continue;
        }
        uniq.push_back(d);
    }
    return uniq;
}

std::vector<Asymptote> findAsymptotes(const Curve& f, const std::vector<Discontinuity>& disc) {
    std::vector<Asymptote> out;
    for (const Discontinuity& d : disc)
        if (d.kind == Discontinuity::Infinite) out.push_back({Asymptote::Vertical, 0, d.x, "both/one-sided"});

    
    for (int dir = +1; dir >= -1; dir -= 2) {
        std::string side = dir > 0 ? "x -> +inf" : "x -> -inf";
        const double big[] = {1e6, 3.7e6, 1e7, 1e8, 1e9};
        double v[5];
        bool allOk = true;
        for (int i = 0; i < 5; ++i) allOk = allOk && f.tryValue(dir * big[i], v[i]);
        if (allOk) {
            bool flat = true;
            for (int i = 1; i < 5; ++i) flat = flat && std::fabs(v[i] - v[0]) < 1e-4 * (1.0 + std::fabs(v[4]));
            if (flat) { out.push_back({Asymptote::Horizontal, 0, snap(v[4], 1e6), side}); continue; }
        }
        
        double X1 = dir * 3.14159265e6, X2 = 2.718281828 * X1, X3 = 7.389056099 * X1, y1, y2, y3;
        if (!f.tryValue(X1, y1) || !f.tryValue(X2, y2) || !f.tryValue(X3, y3)) continue;
        double m = (y2 - y1) / (X2 - X1);
        if (std::fabs(m) < 1e-6) continue;
        m = snap(m, 1e6);
        double c = snap(y1 - m * X1, 1e5);
        if (std::fabs(y3 - (m * X3 + c)) > 1e-3 * (1.0 + std::fabs(c))) continue;
        
        bool isLine = true;
        for (double t : {3.7, 12.2, 37.1}) {
            double y;
            if (f.tryValue(dir * t, y)) isLine = isLine && std::fabs(y - (m * dir * t + c)) < 1e-7 * (1.0 + std::fabs(y));
        }
        if (!isLine) out.push_back({Asymptote::Oblique, m, c, side});
    }
    
    std::vector<Asymptote> merged;
    for (const Asymptote& a : out) {
        bool dup = false;
        for (Asymptote& m : merged)
            if (a.kind != Asymptote::Vertical && m.kind == a.kind &&
                std::fabs(m.slope - a.slope) < 1e-9 && std::fabs(m.offset - a.offset) < 1e-6) {
                m.side = "both ends"; dup = true;
            }
        if (!dup) merged.push_back(a);
    }
    return merged;
}

CurveReport analyzeCurve(const PlottedFunction& c, const Viewport& view) {
    CurveReport r;
    r.label = c.label();
    auto f = [&](double x, double& y) { return c.tryValue(x, y); };

    r.roots = findZeros(f, view.xmin(), view.xmax());
    for (const Crossing& z : r.roots) r.rootSlopes.push_back(slopeOf(c, z.x));

    double y0;
    if (c.tryValue(0.0, y0)) {
        r.hasYIntercept = true; r.yIntercept = y0; r.slopeAtY = slopeOf(c, 0.0);
    }
    r.discontinuities = findDiscontinuities(c, view.xmin(), view.xmax());
    r.asymptotes = findAsymptotes(c, r.discontinuities);
    return r;
}
