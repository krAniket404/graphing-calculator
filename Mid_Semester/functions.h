#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include <cstddef>
#include <iosfwd>
#include <stdexcept>
#include <string>

// Terminal grid dimensions. Rows increase downward; columns increase rightward.
constexpr int ROWS = 50;
constexpr int COLS = 100;
constexpr double DEFAULT_X_SCALE = 5.0; // screen columns per x-unit
constexpr double DEFAULT_Y_SCALE = 2.0; // screen rows per y-unit

// Thrown when the text is not a valid expression (bad syntax, unknown name,
// wrong argument count). The message includes the 1-based character position.
struct ParseError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Thrown when a syntactically valid expression has no real value for the given
// x (division by zero, sqrt of a negative, tan at a pole, overflow, ...).
struct MathError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

class ExpressionParser {
private:
    std::string expression;
    std::size_t pos;
    double xValue;

    void skipSpaces();
    bool match(char c);
    double parseExpression();
    double parseTerm();
    double parseUnary();
    double parsePower();
    double parsePrimary();
    double parseNumber();
    std::string parseName();
    double parseFunction(const std::string& name);

public:
    ExpressionParser(const std::string& text, double x);
    double evaluate();
};

class Graph {
private:
    char screen[ROWS][COLS];
    bool isGraph[ROWS][COLS];
    std::string expression;

    void initialize();
    void drawAxes();
    void putGraphPoint(int row, int col);
    void drawLine(int row1, int col1, int row2, int col2);
    // Draws the segment (col1,row1)-(col2,row2), clipped to the visible rows.
    // Row values are real-valued and may lie outside the screen.
    void drawClippedLine(double row1, int col1, double row2, int col2);

public:
    Graph();
    const std::string& getExpression() const { return expression; }
    // Throws ParseError / MathError / std::invalid_argument. On failure the
    // graph is left exactly as it was before the call.
    void plot(const std::string& expression);
    // xScale = screen columns per x-unit; yScale = screen rows per y-unit.
    void plot(const std::string& expression, double xScale, double yScale);

    friend std::istream& operator>>(std::istream& in, Graph& graph);
    friend std::ostream& operator<<(std::ostream& out, const Graph& graph);
    friend void plotGraph(const std::string& expression, Graph& graph, double xScale, double yScale);
};

void plotGraph(const std::string& expression, Graph& graph, double xScale, double yScale);
void plotGraph(const std::string& expression, Graph& graph);

// The two-argument form appends "(at x = ...)" to MathError messages.
double evaluateExpression(const std::string& expression, double x);
double evaluateExpression(const std::string& expression);

#endif
