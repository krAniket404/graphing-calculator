#include "common.h"

bool Ansi::enabled = false;
bool Trace::enabled = false;

void Trace::log(const std::string& msg) {
    if (enabled) std::cout << "    [trace] " << msg << '\n';
}

std::string Ansi::on(int code, bool bold) {
    if (!enabled) return "";
    return std::string("\033[") + (bold ? "1;" : "") + std::to_string(code) + "m";
}
std::string Ansi::off() { return enabled ? "\033[0m" : ""; }

const Style& styleOf(int index) {
    static const Style styles[STYLE_COUNT] = {
        {"red",     91, '*'}, {"green",   92, '#'}, {"blue",    94, '@'}, {"yellow",  93, '%'},
        {"magenta", 95, '&'}, {"cyan",    96, '$'}, {"orange",  33, '='}, {"white",   97, '~'}};
    return styles[((index % STYLE_COUNT) + STYLE_COUNT) % STYLE_COUNT];
}

std::string fmt(double v, int significant) {
    if (std::isnan(v)) return "undefined";
    if (std::isinf(v)) return v > 0 ? "+inf" : "-inf";
    if (std::fabs(v) < 5e-10) v = 0.0;                 
    std::ostringstream os;
    os << std::setprecision(significant) << v;         
    return os.str();
}

std::ostream& rule(std::ostream& out) {
    return out << std::string(72, '-') << '\n';
}

std::ostream& operator<<(std::ostream& out, const Point2D& p) {
    return out << '(' << fmt(p.x) << ", " << fmt(p.y) << ')';
}

std::ostream& operator<<(std::ostream& out, const std::vector<double>& v) {
    for (std::size_t i = 0; i < v.size(); ++i) out << (i ? ", " : "") << fmt(v[i]);
    return out;
}
