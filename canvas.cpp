#include "canvas.h"

#include <limits>


Viewport& Viewport::setX(double lo, double hi) {
    if (!(lo < hi) || !std::isfinite(lo) || !std::isfinite(hi))
        throw InputError("x-range must satisfy xmin < xmax");
    xmin_ = lo; xmax_ = hi;
    return *this;
}
Viewport& Viewport::setY(double lo, double hi) {
    if (!(lo < hi) || !std::isfinite(lo) || !std::isfinite(hi))
        throw InputError("y-range must satisfy ymin < ymax");
    ymin_ = lo; ymax_ = hi;
    return *this;
}
std::ostream& operator<<(std::ostream& out, const Viewport& v) {
    return out << "x in [" << fmt(v.xmin_, 5) << ", " << fmt(v.xmax_, 5)
               << "], y in [" << fmt(v.ymin_, 5) << ", " << fmt(v.ymax_, 5) << "]";
}
std::istream& operator>>(std::istream& in, Viewport& v) {
    double a, b, c, d;
    if (!(in >> a >> b >> c >> d)) return in;
    try { Viewport t; t.setX(a, b).setY(c, d); v = t; }
    catch (const InputError&) { in.setstate(std::ios::failbit); }
    return in;
}


double niceStep(double rough) {
    if (!(rough > 0) || !std::isfinite(rough)) return 1.0;
    double p = std::pow(10.0, std::floor(std::log10(rough)));
    double m = rough / p;
    return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * p;
}


Canvas::Canvas(int r, int c) : Grid<Cell>(r, c) {
    Trace::log("Canvas constructed (" + std::to_string(r) + "x" + std::to_string(c) + ")");
}
Canvas::~Canvas() { Trace::log("Canvas destroyed"); }

void Canvas::clear() {
    for (int r = 0; r < rows_; ++r)
        for (int c = 0; c < cols_; ++c) (*this)(r, c) = Cell();
}

void Canvas::put(int r, int c, char ch, int style, int prio, bool bold) {
    if (!inside(r, c)) return;
    Cell& cell = (*this)(r, c);
    if (prio < cell.prio) return;
    cell.ch = ch; cell.style = style; cell.prio = prio; cell.bold = bold;
}

double Canvas::colOf(double x) const {
    return (x - view_.xmin()) / (view_.xmax() - view_.xmin()) * (cols_ - 1);
}
double Canvas::rowOf(double y) const {
    return (view_.ymax() - y) / (view_.ymax() - view_.ymin()) * (rows_ - 1);
}
double Canvas::xAt(int col) const {
    return view_.xmin() + col * (view_.xmax() - view_.xmin()) / (cols_ - 1);
}
double Canvas::yAt(int row) const {
    return view_.ymax() - row * (view_.ymax() - view_.ymin()) / (rows_ - 1);
}
bool Canvas::toCell(double x, double y, int& r, int& c) const {
    double rr = rowOf(y), cc = colOf(x);
    if (!std::isfinite(rr) || !std::isfinite(cc)) return false;
    r = static_cast<int>(std::lround(rr)); c = static_cast<int>(std::lround(cc));
    return inside(r, c);
}

void Canvas::drawAxes() {
    double xs = niceStep((view_.xmax() - view_.xmin()) / 10.0);
    double ys = niceStep((view_.ymax() - view_.ymin()) / 8.0);
    std::vector<int> xc, yr;
    for (double x = std::ceil(view_.xmin() / xs) * xs; x <= view_.xmax() + 1e-12; x += xs)
        xc.push_back(static_cast<int>(std::lround(colOf(x))));
    for (double y = std::ceil(view_.ymin() / ys) * ys; y <= view_.ymax() + 1e-12; y += ys)
        yr.push_back(static_cast<int>(std::lround(rowOf(y))));

    for (int r : yr)                                   
        for (int c : xc) put(r, c, '.', -1, 0);

    int axisRow = static_cast<int>(std::lround(rowOf(0)));
    int axisCol = static_cast<int>(std::lround(colOf(0)));
    if (view_.containsY(0)) {
        for (int c = 0; c < cols_; ++c) put(axisRow, c, '-', -1, 1);
        for (int c : xc) put(axisRow, c, '+', -1, 1);
    }
    if (view_.containsX(0)) {
        for (int r = 0; r < rows_; ++r) put(r, axisCol, '|', -1, 1);
        for (int r : yr) put(r, axisCol, '+', -1, 1);
    }
    if (view_.containsX(0) && view_.containsY(0)) put(axisRow, axisCol, '+', -1, 1);
}

void Canvas::mark(double x, double y, char ch, int style, int prio, bool bold) {
    int r, c;
    if (toCell(x, y, r, c)) put(r, c, ch, style, prio, bold);
}
void Canvas::vline(double x, char ch, int style, int prio) {
    if (!view_.containsX(x)) return;
    int c = static_cast<int>(std::lround(colOf(x)));
    for (int r = 0; r < rows_; r += 2) put(r, c, ch, style, prio);
}
void Canvas::hline(double y, char ch, int style, int prio) { line(0.0, y, ch, style, prio); }
void Canvas::line(double m, double b, char ch, int style, int prio) {
    for (int c = 0; c < cols_; ++c) {
        double y = m * xAt(c) + b;
        int r = static_cast<int>(std::lround(rowOf(y)));
        if (c % 2 == 0) put(r, c, ch, style, prio);
    }
}

std::ostream& operator<<(std::ostream& out, const Canvas& cv) {
    FormatGuard guard(out);
    const int margin = 10;
    for (int r = 0; r < cv.rows_; ++r) {
        if (r % 5 == 0) out << std::setw(margin - 1) << std::right << fmt(cv.yAt(r), 3) << ' ';
        else out << std::string(margin, ' ');
        int last = -2;
        for (int c = 0; c < cv.cols_; ++c) {
            const Cell& k = cv(r, c);
            int key = k.style * 2 + (k.bold ? 1 : 0);
            if (key != last) {
                out << Ansi::off();
                if (k.style < 0) out << Ansi::on(90);
                else out << Ansi::on(styleOf(k.style).ansi, k.bold);
                last = key;
            }
            out << k.ch;
        }
        out << Ansi::off() << '\n';
    }
    
    std::string labels(cv.cols_ + margin + 8, ' ');
    for (int c = 0; c < cv.cols_; c += cv.cols_ / 5) {
        std::string t = fmt(cv.xAt(c), 3);
        int start = std::max(0, margin + c - static_cast<int>(t.size()) / 2);
        for (std::size_t i = 0; i < t.size() && start + i < labels.size(); ++i) labels[start + i] = t[i];
    }
    std::string last = fmt(cv.xAt(cv.cols_ - 1), 3);
    for (std::size_t i = 0; i < last.size(); ++i) labels[margin + cv.cols_ - last.size() + i] = last[i];
    return out << labels << '\n';
}
