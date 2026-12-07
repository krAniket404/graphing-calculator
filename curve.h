#ifndef CURVE_H
#define CURVE_H

#include <atomic>
#include "canvas.h"
#include "report.h"

class Curve {
    static std::atomic<int> live_;
public:
    Curve();
    Curve(const Curve&);
    virtual ~Curve();

    virtual double value(double x) const = 0;
    virtual std::string label() const = 0;

    bool tryValue(double x, double& y) const noexcept;
    double operator()(double x) const { return value(x); }   

    static int liveCount() { return live_.load(); }
    friend std::ostream& operator<<(std::ostream& out, const Curve& c) { return out << c.label(); }
};

class ExpressionCurve : public Curve {              
protected:
    std::string expr_;                              
    static std::string normalize(const std::string&);
public:
    explicit ExpressionCurve(const std::string& text);
    ExpressionCurve(const ExpressionCurve&) = default;
    ~ExpressionCurve() override;

    double value(double x) const override;
    std::string label() const override { return "y = " + expr_; }
    const std::string& expression() const { return expr_; }

    friend std::istream& operator>>(std::istream& in, ExpressionCurve& c);   
};

class Drawable {
public:
    virtual ~Drawable() {}
    virtual void draw(Canvas& canvas) const = 0;
};

class Analyzable {
public:
    virtual ~Analyzable() {}
    virtual CurveReport analyze(const Viewport& view) const = 0;
};

class PlottedFunction : public ExpressionCurve, public Drawable, public Analyzable {
    int style_;
    friend class Analyzer;                           
public:
    PlottedFunction(const std::string& expr, int style);
    ~PlottedFunction() override;

    PlottedFunction& setStyle(int s) { style_ = s; return *this; }   
    int style() const { return style_; }
    char glyph() const { return styleOf(style_).glyph; }
    const char* colorName() const { return styleOf(style_).name; }

    void draw(Canvas& canvas) const override;                     
    void drawFeatures(Canvas& canvas, const CurveReport& r) const;  
    CurveReport analyze(const Viewport& view) const override;
};

#endif
