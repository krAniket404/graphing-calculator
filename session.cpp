#include "session.h"

#include <fstream>
#include <unistd.h>


Session::Session() : canvas_(40, 100) { Trace::log("Session()"); }
Session::~Session() { freeAll(); Trace::log("~Session()"); }

void Session::freeAll() {
    for (PlottedFunction* p : curves_) delete p;
    curves_.clear();
}

int Session::freeStyle() const {
    for (int s = 0; s < STYLE_COUNT; ++s) {
        bool used = false;
        for (const PlottedFunction* p : curves_) used = used || p->style() == s;
        if (!used) return s;
    }
    return 0;
}

void Session::addGraph(const std::string& expr) {
    if (curves_.size() >= MAX_GRAPHS) throw InputError("At most 8 graphs are supported");
    PlottedFunction* p = nullptr;
    try {
        p = new PlottedFunction(expr, freeStyle());
        curves_.push_back(p);
    } catch (const ParseError& e) {
        throw InputError(std::string("Cannot use '") + expr + "': " + e.what());   
    } catch (...) {
        delete p;                                                                   
        throw;
    }
}

void Session::replaceGraph(std::size_t i, const std::string& expr) {
    if (i >= curves_.size()) throw InputError("No such graph");
    PlottedFunction* fresh = nullptr;
    try { fresh = new PlottedFunction(expr, curves_[i]->style()); }
    catch (const ParseError& e) { throw InputError(std::string("Cannot use '") + expr + "': " + e.what()); }
    delete curves_[i];
    curves_[i] = fresh;
}

void Session::removeGraph(std::size_t i) {
    if (i >= curves_.size()) throw InputError("No such graph");
    delete curves_[i];
    curves_.erase(curves_.begin() + static_cast<std::ptrdiff_t>(i));
}

void Session::refresh() {
    if (curves_.empty()) { canvas_.setViewport(view_); canvas_.clear(); canvas_.drawAxes(); last_ = Analyzer::Result(); return; }
    if (autoView_) view_ = AutoScaler::fit(curves_, view_, true);
    last_ = analyzer_.analyzeAll(curves_, view_);          
    canvas_.setViewport(view_);
    canvas_.clear();
    canvas_.drawAxes();
    for (std::size_t i = 0; i < curves_.size(); ++i) curves_[i]->drawFeatures(canvas_, last_.curves[i]);
    for (const PlottedFunction* c : curves_) static_cast<const Drawable*>(c)->draw(canvas_);   
    for (const Intersection& s : last_.intersections) canvas_.mark(s.p.x, s.p.y, 'X', 7, 4);
}

void Session::show(std::ostream& out, bool withAnalysis) const {
    out << '\n' << canvas_;
    out << "View: " << view_ << (autoView_ ? "   (auto-scaled)" : "   (manual)") << "\n";
    out << "Legend: ";
    for (std::size_t i = 0; i < curves_.size(); ++i) {
        const Style& st = styleOf(curves_[i]->style());
        out << Ansi::on(st.ansi, true) << '[' << i + 1 << "] " << st.glyph << ' ' << curves_[i]->label() << Ansi::off() << "   ";
    }
    out << "\n        'X' intersection, 'o' axis intercept, ':' vertical asymptote, '.' other asymptote\n";
    if (withAnalysis && !curves_.empty()) { out << '\n'; analyzer_.print(out, curves_, last_, view_); }
}


namespace {
std::string readLine(const std::string& prompt) {
    std::cout << prompt << std::flush;
    std::string s;
    if (!std::getline(std::cin, s)) throw EndOfInput();
    return s;
}
bool blank(const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; }

int readInt(const std::string& prompt, int lo, int hi) {
    while (true) {
        std::istringstream is(readLine(prompt));
        int v;
        if (is >> v && v >= lo && v <= hi) return v;
        std::cout << "  Please enter a whole number from " << lo << " to " << hi << ".\n";
    }
}


typedef void (*MenuAction)(Session&);
struct MenuItem { const char* key; const char* label; MenuAction action; };

void actRedraw(Session& s) { s.refresh(); s.show(std::cout); }

void actAdd(Session& s) {
    if (s.count() >= Session::MAX_GRAPHS) throw InputError("Graph limit reached");
    s.addGraph(readLine("  y = "));
    actRedraw(s);
}
void actRemove(Session& s) {
    if (s.count() == 0) throw InputError("Nothing to remove");
    s.removeGraph(static_cast<std::size_t>(readInt("  Remove graph number: ", 1, static_cast<int>(s.count()))) - 1);
    actRedraw(s);
}
void actReplace(Session& s) {
    if (s.count() == 0) throw InputError("Nothing to replace");
    std::size_t i = static_cast<std::size_t>(readInt("  Replace graph number: ", 1, static_cast<int>(s.count()))) - 1;
    s.replaceGraph(i, readLine("  new y = "));
    actRedraw(s);
}
void actView(Session& s) {
    std::string t = readLine("  Type 'auto' or 'xmin xmax ymin ymax': ");
    if (t == "auto" || blank(t)) { s.setAutoView(); }
    else {
        std::istringstream is(t);
        Viewport v;
        if (!(is >> v)) throw InputError("Need four numbers with xmin < xmax and ymin < ymax");
        s.setManualView(v);
    }
    actRedraw(s);
}
void actSlope(Session& s) {
    std::istringstream is(readLine("  x = "));
    double x;
    if (!(is >> x)) throw InputError("Not a number");
    s.analyzer().printSlopes(std::cout, s.curves(), x);
}
void actColor(Session& s) {
    Ansi::enabled = !Ansi::enabled;
    std::cout << "  Colour " << (Ansi::enabled ? "on" : "off") << ".\n";
    actRedraw(s);
}
void actSave(Session& s) {
    std::string name = readLine("  Save as (name): ");
    if (blank(name)) throw InputError("Name required");
    GraphStore store;
    store.save(name, s);
    std::cout << "  Saved '" << name << "' to graphs.db\n";
}
void actLoad(Session& s) {
    GraphStore store;
    std::vector<std::string> n = store.names();
    if (n.empty()) throw InputError("graphs.db has no saved sessions");
    std::cout << "  Saved sessions: ";
    for (std::size_t i = 0; i < n.size(); ++i) std::cout << (i ? ", " : "") << n[i];
    std::cout << '\n';
    store.load(readLine("  Load which: "), s);
    actRedraw(s);
}
void actTrace(Session&) {
    std::cout << "  Constructing then destroying a PlottedFunction (multiple inheritance):\n";
    Trace::enabled = true;
    { PlottedFunction demo("sin(x)", 0); std::cout << "    live Curve objects: " << Curve::liveCount() << '\n'; }
    Trace::enabled = false;
    std::cout << "  Bases are built first (Curve -> ExpressionCurve -> PlottedFunction) and destroyed in reverse.\n";
}
void actQuit(Session&) { throw EndOfInput(); }

const MenuItem kMenu[] = {
    {"1", "Redraw + full analysis", actRedraw},
    {"2", "Add a graph", actAdd},
    {"3", "Remove a graph", actRemove},
    {"4", "Replace a graph", actReplace},
    {"5", "Change view (auto / manual ranges)", actView},
    {"6", "Slope of every graph at a chosen x", actSlope},
    {"7", "Toggle colour", actColor},
    {"8", "Save session to graphs.db", actSave},
    {"9", "Load session from graphs.db", actLoad},
    {"t", "Show constructor/destructor order", actTrace},
    {"0", "Exit", actQuit},
};
}  

void Session::run() {
    try {
        while (true) {
            std::cout << "\nMenu\n";
            for (const MenuItem& m : kMenu) std::cout << "  " << m.key << "  " << m.label << '\n';
            std::string choice = readLine("Choice: ");
            choice.erase(0, choice.find_first_not_of(" \t"));
            choice.erase(choice.find_last_not_of(" \t\r") + 1);
            bool handled = false;
            for (const MenuItem& m : kMenu) {
                if (choice != m.key) continue;
                handled = true;
                try { m.action(*this); }                       
                catch (const EndOfInput&) { throw; }           
                catch (const GraphError& e) { std::cout << "  Error: " << e.what() << '\n'; }
                break;
            }
            if (!handled) std::cout << "  Unknown choice '" << choice << "'.\n";
        }
    } catch (const EndOfInput&) {
        std::cout << "\nGoodbye.\n";
    }
}


void GraphStore::readAll() {
    std::ifstream in(path_.c_str());
    if (!in) return;
    std::string line, name;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() > 2 && line.front() == '[' && line.back() == ']') { name = line.substr(1, line.size() - 2); records_[name]; }
        else if (name.empty()) continue;
        else if (line.rfind("auto=", 0) == 0) records_[name].autoView = line.substr(5) == "1";
        else if (line.rfind("view=", 0) == 0) { std::istringstream is(line.substr(5)); is >> records_[name].view; }
        else if (line.rfind("graph=", 0) == 0) records_[name].exprs.push_back(line.substr(6));
    }
}

void GraphStore::writeAll() const {
    std::ofstream out(path_.c_str());
    if (!out) throw GraphError("Cannot write " + path_);
    out << std::setprecision(17);
    for (const auto& kv : records_) {
        out << '[' << kv.first << "]\nauto=" << (kv.second.autoView ? 1 : 0) << "\nview="
            << kv.second.view.xmin() << ' ' << kv.second.view.xmax() << ' ' << kv.second.view.ymin() << ' '
            << kv.second.view.ymax() << '\n';
        for (const std::string& e : kv.second.exprs) out << "graph=" << e << '\n';
    }
}

void GraphStore::save(const std::string& name, const Session& s) {
    Record r;
    r.view = s.view_;                                    
    r.autoView = s.autoView_;
    for (const PlottedFunction* c : s.curves_) r.exprs.push_back(c->expression());
    records_[name] = r;
    writeAll();
}

void GraphStore::load(const std::string& name, Session& s) const {
    auto it = records_.find(name);
    if (it == records_.end()) throw InputError("No saved session called '" + name + "'");
    s.freeAll();
    for (const std::string& e : it->second.exprs) s.addGraph(e);
    s.view_ = it->second.view;
    s.autoView_ = it->second.autoView;
}

std::vector<std::string> GraphStore::names() const {
    std::vector<std::string> n;
    for (const auto& kv : records_) n.push_back(kv.first);
    return n;
}
