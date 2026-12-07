#ifndef ANALYSIS_H
#define ANALYSIS_H

#include <vector>
#include "curve.h"

class TextTable {
protected:
    std::vector<std::string> header_;
    std::vector<std::vector<std::string>> rows_;
    void render(std::ostream& out) const;
public:
    explicit TextTable(std::vector<std::string> header) : header_(std::move(header)) {}
    virtual ~TextTable() {}
};

class AnalysisTable : protected TextTable {
public:
    AnalysisTable() : TextTable({"Graphs", "Point", "Slope A", "Slope B", "Angle"}) {}
    void add(const Intersection& i);
    bool empty() const { return rows_.empty(); }
    using TextTable::render;
};

class Analyzer {
public:
    struct Result {
        std::vector<CurveReport> curves;
        std::vector<Intersection> intersections;
        std::vector<std::string> notes;
    };

    Result analyzeAll(const std::vector<PlottedFunction*>& curves, const Viewport& view) const;
    void print(std::ostream& out, const std::vector<PlottedFunction*>& curves,
               const Result& result, const Viewport& view) const;
    void printSlopes(std::ostream& out, const std::vector<PlottedFunction*>& curves, double x) const;
};

class AutoScaler {
public:
    static Viewport fit(const std::vector<PlottedFunction*>& curves, const Viewport& current, bool fitX);
};

#endif
