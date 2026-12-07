#include "analysis.h"
#include "numerics.h"

#include <mutex>
#include <thread>

void TextTable::render(std::ostream& out) const {
    std::vector<std::size_t> w(header_.size());
    for (std::size_t c = 0; c < header_.size(); ++c) {
        w[c] = header_[c].size();
        for (const auto& r : rows_) w[c] = std::max(w[c], r[c].size());
    }
    FormatGuard guard(out);
    auto line = [&](const std::vector<std::string>& r) {
        out << "  ";
        for (std::size_t c = 0; c < r.size(); ++c) out << std::left << std::setw(static_cast<int>(w[c]) + 2) << r[c];
        out << '\n';
    };
    line(header_);
    for (const auto& r : rows_) line(r);
}

void AnalysisTable::add(const Intersection& i) {
    std::ostringstream pair, pt;
    pair << '[' << i.a + 1 << "] & [" << i.b + 1 << ']' << (i.touch ? " (touch)" : "");
    pt << i.p;
    rows_.push_back({pair.str(), pt.str(), fmt(i.slopeA, 4), fmt(i.slopeB, 4),
                     std::isnan(i.angleDeg) ? "n/a" : fmt(i.angleDeg, 4) + " deg"});
}

namespace {
bool coincident(const Curve& p, const Curve& q, const Viewport& v) {
    int compared = 0;
    for (int i = 0; i < 41; ++i) {
        double x = v.xmin() + (v.xmax() - v.xmin()) * (i + 0.37) / 41.0, a, b;
        bool oa = p.tryValue(x, a), ob = q.tryValue(x, b);
        if (oa != ob) return false;
        if (oa) { ++compared; if (std::fabs(a - b) > 1e-9 * (1.0 + std::fabs(a))) return false; }
    }
    return compared >= 5;
}
}  

Analyzer::Result Analyzer::analyzeAll(const std::vector<PlottedFunction*>& curves, const Viewport& view) const {
    Result res;
    const std::size_t n = curves.size();
    res.curves.resize(n);
    std::mutex mu;
    std::vector<std::thread> pool;

    for (std::size_t i = 0; i < n; ++i)
        pool.emplace_back([&, i] { res.curves[i] = curves[i]->analyze(view); });

    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 1; j < n; ++j)
            pool.emplace_back([&, i, j] {
                const PlottedFunction &p = *curves[i], &q = *curves[j];
                if (coincident(p, q, view)) {
                    std::lock_guard<std::mutex> lock(mu);
                    res.notes.push_back("Graphs [" + std::to_string(i + 1) + "] and [" + std::to_string(j + 1) +
                                        "] are identical - infinitely many intersections.");
                    return;
                }
                auto diff = [&](double x, double& y) {
                    double a, b;
                    if (!p.tryValue(x, a) || !q.tryValue(x, b)) return false;
                    y = a - b; return true;
                };
                std::vector<Intersection> local;
                for (const Crossing& z : findZeros(diff, view.xmin(), view.xmax())) {
                    double ya = 0; p.tryValue(z.x, ya);
                    Intersection s{i, j, Point2D(z.x, ya), slopeOf(p, z.x), slopeOf(q, z.x), 0, z.touch};
                    s.angleDeg = angleBetween(s.slopeA, s.slopeB);
                    local.push_back(s);
                }
                std::lock_guard<std::mutex> lock(mu);
                res.intersections.insert(res.intersections.end(), local.begin(), local.end());
            });
    for (std::thread& t : pool) t.join();

    std::sort(res.intersections.begin(), res.intersections.end(), [](const Intersection& p, const Intersection& q) {
        return p.a != q.a ? p.a < q.a : p.b != q.b ? p.b < q.b : p.p < q.p;
    });
    std::sort(res.notes.begin(), res.notes.end());
    return res;
}

void Analyzer::print(std::ostream& out, const std::vector<PlottedFunction*>& curves,
                     const Result& res, const Viewport& view) const {
    out << "Analysis over x in [" << fmt(view.xmin(), 5) << ", " << fmt(view.xmax(), 5) << "]\n" << rule;
    for (std::size_t k = 0; k < curves.size(); ++k) {
        const CurveReport& r = res.curves[k];
        const Style& st = styleOf(curves[k]->style_);               
        out << Ansi::on(st.ansi, true) << '[' << k + 1 << "] " << r.label << Ansi::off()
            << "   (" << st.name << ", '" << st.glyph << "')\n";

        out << "  x-intercepts (roots): ";
        if (r.roots.empty()) out << "none";
        for (std::size_t i = 0; i < r.roots.size(); ++i)
            out << (i ? "; " : "") << "x = " << fmt(r.roots[i].x) << (r.roots[i].touch ? " (touches axis)" : "")
                << ", slope " << fmt(r.rootSlopes[i], 4);
        out << '\n';

        out << "  y-intercept:          ";
        if (r.hasYIntercept) out << "(0, " << fmt(r.yIntercept) << "), slope " << fmt(r.slopeAtY, 4);
        else out << "none (undefined at x = 0)";
        out << '\n';

        out << "  asymptotes:           ";
        if (r.asymptotes.empty()) out << "none";
        for (std::size_t i = 0; i < r.asymptotes.size(); ++i) {
            const Asymptote& a = r.asymptotes[i];
            out << (i ? "; " : "");
            if (a.kind == Asymptote::Vertical) out << "vertical x = " << fmt(a.offset);
            else if (a.kind == Asymptote::Horizontal) out << "horizontal y = " << fmt(a.offset) << " (" << a.side << ')';
            else out << "oblique y = " << fmt(a.slope) << "x " << (a.offset < 0 ? "- " : "+ ") << fmt(std::fabs(a.offset))
                     << " (" << a.side << ')';
        }
        out << '\n';

        out << "  discontinuities:      ";
        if (r.discontinuities.empty()) out << "none";
        out << '\n';
        for (const Discontinuity& d : r.discontinuities) {
            out << "    x = " << fmt(d.x) << " : " << d.note;
            if (d.kind == Discontinuity::Removable) out << ", limit " << fmt(0.5 * (d.left + d.right), 5);
            if (d.kind == Discontinuity::Jump) out << " (left " << fmt(d.left, 5) << ", right " << fmt(d.right, 5) << ')';
            out << '\n';
        }
    }
    out << rule << "Intersections\n";
    for (const std::string& n : res.notes) out << "  " << n << '\n';
    AnalysisTable table;
    for (const Intersection& i : res.intersections) table.add(i);
    if (curves.size() < 2) out << "  (need at least two graphs)\n";
    else {
        for (std::size_t i = 0; i < curves.size(); ++i)
            for (std::size_t j = i + 1; j < curves.size(); ++j) {
                int cnt = 0;
                for (const Intersection& s : res.intersections) cnt += (s.a == i && s.b == j);
                out << "  [" << i + 1 << "] & [" << j + 1 << "] intersect " << cnt << " time" << (cnt == 1 ? "" : "s")
                    << " in view\n";
            }
        if (!table.empty()) { out << '\n'; table.render(out); }
    }
    out << rule;
}

void Analyzer::printSlopes(std::ostream& out, const std::vector<PlottedFunction*>& curves, double x) const {
    for (std::size_t k = 0; k < curves.size(); ++k) {
        double y, m = slopeOf(*curves[k], x);
        out << "  [" << k + 1 << "] " << curves[k]->label() << " : ";
        if (!curves[k]->tryValue(x, y) || std::isnan(m)) out << "not differentiable / undefined at x = " << fmt(x) << '\n';
        else if (std::fabs(m) > 1e8) out << "vertical tangent at (" << fmt(x) << ", " << fmt(y) << ")\n";
        else out << "slope = " << fmt(m, 6) << " at " << Point2D(x, y) << ", tangent y = " << fmt(m, 5) << "x "
                 << (y - m * x < 0 ? "- " : "+ ") << fmt(std::fabs(y - m * x), 5) << '\n';
    }
}

Viewport AutoScaler::fit(const std::vector<PlottedFunction*>& curves, const Viewport& cur, bool fitX) {
    double x0 = cur.xmin(), x1 = cur.xmax();
    if (fitX) {
        x0 = -10; x1 = 10;
        bool neg = false, pos = false;
        for (const PlottedFunction* c : curves)
            for (int i = 0; i <= 200; ++i) {
                double x = -50 + 100.0 * i / 200, y;
                if (c->tryValue(x, y)) (x < 0 ? neg : pos) = true;
            }
        if (pos && !neg) { x0 = -2; x1 = 18; }
        else if (neg && !pos) { x0 = -18; x1 = 2; }
    }
    struct Range { double lo, hi; };
    std::vector<Range> ranges;
    for (const PlottedFunction* c : curves) {
        std::vector<double> ys;
        for (int i = 0; i <= 2000; ++i) {
            double y;
            if (c->tryValue(x0 + (x1 - x0) * i / 2000.0, y)) ys.push_back(y);
        }
        if (ys.size() < 10) continue;
        ranges.push_back({percentile(ys, 0.05), percentile(ys, 0.95)});
    }
    double y0 = -10, y1 = 10;
    if (!ranges.empty()) {
        std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) { return a.hi - a.lo < b.hi - b.lo; });
        double lo = ranges[0].lo, hi = ranges[0].hi;
        const double ref = std::max(hi - lo, 1e-9);
        for (std::size_t i = 1; i < ranges.size(); ++i) {
            double nlo = std::min(lo, ranges[i].lo), nhi = std::max(hi, ranges[i].hi);
            if (nhi - nlo <= 10 * ref || nhi - nlo <= 0.0) { lo = nlo; hi = nhi; }
        }
        double span = hi - lo;
        if (span < 1e-9) { lo -= 1; hi += 1; span = 2; }
        lo -= 0.1 * span; hi += 0.1 * span; span = hi - lo;
        if (lo > 0 && lo < 0.5 * span) lo = -0.05 * span;
        if (hi < 0 && -hi < 0.5 * span) hi = 0.05 * span;
        y0 = lo; y1 = hi;
    }
    Viewport v;
    v.setX(x0, x1).setY(y0, y1);
    return v;
}
