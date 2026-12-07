#include "functions.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {
constexpr double PI = 3.14159265358979323846;
constexpr double E = 2.71828182845904523536;

// |cos(a)| below this means a is numerically an odd multiple of pi/2, where
// tan is undefined. (std::tan(pi/2) would otherwise return ~1.6e16.)
constexpr double TAN_POLE_TOLERANCE = 1e-10;

// Plotter tuning.
constexpr double SCREEN_LIMIT = 1e9;     // clamp for huge row values (keeps arithmetic safe)
constexpr int CONTINUITY_STEPS = 32;     // sub-samples between two neighbouring columns
constexpr double JUMP_ROWS = 2.0;        // a single sub-step larger than this may be a break

bool isFiniteValue(double value) { return std::isfinite(value); }

bool beginsPrimary(char c) {
    // Implicit multiplication is allowed before '(' or a named factor,
    // but not between adjacent numeric literals (e.g. 2.3.4 or x2).
    return c == '(' || std::isalpha(static_cast<unsigned char>(c));
}

bool isKnownFunction(const std::string& name) {
    static const char* const names[] = {"sin", "cos", "tan", "asin", "acos", "atan", "ln",
                                        "log", "log10", "exp", "sqrt", "abs", "mod"};
    for (const char* n : names)
        if (name == n) return true;
    return false;
}

std::string formatNumber(double value) {
    std::ostringstream out;
    out << std::setprecision(6) << value;
    return out.str();
}

[[noreturn]] void throwSyntax(const std::string& message, std::size_t position) {
    throw ParseError(message + " (at position " + std::to_string(position + 1) + ")");
}

[[noreturn]] void throwMath(const std::string& message) { throw MathError(message); }

std::string describeChar(char c) {
    return std::string("'") + c + "'";
}

// Converts a y value to a (possibly off-screen) real-valued screen row.
double toScreenValue(double y, double yScale, int centerRow) {
    return std::clamp(centerRow - y * yScale, -SCREEN_LIMIT, SCREEN_LIMIT);
}

bool isVisibleRow(double s) { return s > -0.5 && s < ROWS - 0.5; }

int toRow(double s) {
    return std::clamp(static_cast<int>(std::lround(s)), 0, ROWS - 1);
}

// Decides whether the curve between two neighbouring sampled columns is one
// continuous stroke. The interval is sub-sampled; a domain error anywhere in it,
// or one dominant jump (a pole such as 1/(x-1.1), tan(x), or a step such as
// mod(x,2)), means the curve must NOT be joined. A steep but smooth curve spreads
// its change over many sub-steps and is joined. This remains a numerical test,
// not a proof of continuity.
bool isContinuousBetween(const std::string& expression, double x0, double x1,
                         double yScale, int centerRow) {
    try {
        double previous = toScreenValue(evaluateExpression(expression, x0), yScale, centerRow);
        double total = 0.0, maxJump = 0.0;
        for (int i = 1; i <= CONTINUITY_STEPS; ++i) {
            const double x = (i == CONTINUITY_STEPS) ? x1 : x0 + (x1 - x0) * i / CONTINUITY_STEPS;
            const double current = toScreenValue(evaluateExpression(expression, x), yScale, centerRow);
            const double jump = std::abs(current - previous);
            total += jump;
            maxJump = std::max(maxJump, jump);
            previous = current;
        }
        return !(maxJump > JUMP_ROWS && maxJump > 0.5 * total);
    } catch (const MathError&) {
        return false; // undefined somewhere between the columns: leave a gap
    }
}
} // namespace

// ---------------------------------------------------------------- parser ----

ExpressionParser::ExpressionParser(const std::string& text, double x)
    : expression(text), pos(0), xValue(x) {}

void ExpressionParser::skipSpaces() {
    while (pos < expression.size() &&
           std::isspace(static_cast<unsigned char>(expression[pos]))) ++pos;
}

bool ExpressionParser::match(char c) {
    skipSpaces();
    if (pos < expression.size() && expression[pos] == c) {
        ++pos;
        return true;
    }
    return false;
}

double ExpressionParser::parseExpression() {
    double value = parseTerm();
    while (true) {
        if (match('+')) value += parseTerm();
        else if (match('-')) value -= parseTerm();
        else break;
        if (!isFiniteValue(value)) throwMath("Arithmetic overflow: the result is too large to represent");
    }
    return value;
}

// Explicit multiplication/division/modulo and unambiguous implicit multiplication
// (2x, 2(x+1), (x+1)(x-1)).
double ExpressionParser::parseTerm() {
    double value = parseUnary();
    while (true) {
        skipSpaces();
        if (pos + 1 < expression.size() && expression[pos] == '*' && expression[pos + 1] == '*') break;

        if (match('*')) value *= parseUnary();
        else if (match('/')) {
            const double divisor = parseUnary();
            if (divisor == 0.0) throwMath("Division by zero");
            value /= divisor;
        } else if (match('%')) {
            const double divisor = parseUnary();
            if (divisor == 0.0) throwMath("Remainder by zero");
            value = std::fmod(value, divisor); // C semantics: result has the sign of the dividend
        } else {
            if (pos < expression.size() && beginsPrimary(expression[pos])) value *= parseUnary();
            else break;
        }
        if (!isFiniteValue(value)) throwMath("Arithmetic overflow: the result is too large to represent");
    }
    return value;
}

// Unary signs have lower precedence than powers: -2^2 == -(2^2).
double ExpressionParser::parseUnary() {
    if (match('+')) return parseUnary();
    if (match('-')) return -parseUnary();
    return parsePower();
}

// Powers are right-associative: 2^3^2 == 2^(3^2). parseUnary on the
// exponent also permits expressions such as 2^-2.
double ExpressionParser::parsePower() {
    double base = parsePrimary();
    skipSpaces();
    bool hasPower = false;
    if (pos < expression.size() && expression[pos] == '^') {
        ++pos;
        hasPower = true;
    } else if (pos + 1 < expression.size() && expression[pos] == '*' && expression[pos + 1] == '*') {
        pos += 2;
        hasPower = true;
    }
    if (hasPower) {
        const double exponent = parseUnary();
        if (base == 0.0 && exponent < 0.0)
            throwMath("0 cannot be raised to a negative power (division by zero)");
        if (base < 0.0 && exponent != std::floor(exponent))
            throwMath("A negative base cannot be raised to a non-integer power (the result is not a real number)");
        base = std::pow(base, exponent);
        if (!isFiniteValue(base)) throwMath("Exponentiation result is too large to represent");
    }
    return base;
}

std::string ExpressionParser::parseName() {
    skipSpaces();
    const std::size_t start = pos;
    while (pos < expression.size() &&
           std::isalpha(static_cast<unsigned char>(expression[pos]))) ++pos;
    return expression.substr(start, pos - start);
}

// Decimal literal: digits [. digits] [e|E [+|-] digits]. Scanned by hand so that
// strtod/stod extras (hex such as 0x1F, "inf", "nan") are never accepted.
double ExpressionParser::parseNumber() {
    const std::size_t start = pos;
    std::size_t i = pos;
    const std::size_t n = expression.size();
    auto digit = [&](std::size_t k) {
        return k < n && std::isdigit(static_cast<unsigned char>(expression[k]));
    };
    std::size_t digits = 0;
    while (digit(i)) { ++i; ++digits; }
    if (i < n && expression[i] == '.') {
        ++i;
        while (digit(i)) { ++i; ++digits; }
    }
    if (digits == 0) throwSyntax("Invalid number: a '.' must be next to at least one digit", start);
    if (i < n && (expression[i] == 'e' || expression[i] == 'E')) {
        std::size_t j = i + 1;
        if (j < n && (expression[j] == '+' || expression[j] == '-')) ++j;
        if (digit(j)) {                     // otherwise 'e' is the constant: 2e == 2*e
            while (digit(j)) ++j;
            i = j;
        }
    }
    const double value = std::strtod(expression.substr(start, i - start).c_str(), nullptr);
    if (!isFiniteValue(value)) throwSyntax("Number is too large to represent", start);
    pos = i;
    return value;
}

double ExpressionParser::parseFunction(const std::string& name) {
    const std::size_t open = pos;
    match('(');                              // caller guarantees '(' is next
    skipSpaces();
    if (pos < expression.size() && expression[pos] == ')')
        throwSyntax(name + "() needs an argument", pos);

    const double a = parseExpression();
    auto closeParen = [&]() {
        if (!match(')')) throwSyntax("Missing ')' to close the '(' opened after " + name, open);
    };

    if (name == "mod") {
        if (!match(',')) throwSyntax("mod() requires two arguments, e.g. mod(x, 2)", pos);
        const double b = parseExpression();
        closeParen();
        if (b == 0.0) throwMath("Remainder by zero in mod()");
        return std::fmod(a, b);              // finite: a and b are finite, b != 0
    }

    skipSpaces();
    if (pos < expression.size() && expression[pos] == ',')
        throwSyntax(name + "() takes exactly one argument", pos);
    closeParen();

    double result = 0.0;
    if (name == "sin") result = std::sin(a);
    else if (name == "cos") result = std::cos(a);
    else if (name == "tan") {
        // Poles are rejected exactly like 1/0 is, so tan is consistent with every
        // other undefined point instead of returning a huge finite number.
        if (std::abs(std::cos(a)) < TAN_POLE_TOLERANCE)
            throwMath("tan() is undefined at odd multiples of pi/2");
        result = std::tan(a);
    }
    else if (name == "asin") {
        if (a < -1.0 || a > 1.0) throwMath("asin() argument must be in [-1, 1]");
        result = std::asin(a);
    }
    else if (name == "acos") {
        if (a < -1.0 || a > 1.0) throwMath("acos() argument must be in [-1, 1]");
        result = std::acos(a);
    }
    else if (name == "atan") result = std::atan(a);
    else if (name == "ln") {
        if (a <= 0.0) throwMath("ln() requires a positive argument");
        result = std::log(a);
    }
    else if (name == "log" || name == "log10") {
        if (a <= 0.0) throwMath(name + "() requires a positive argument");
        result = std::log10(a);
    }
    else if (name == "exp") result = std::exp(a);
    else if (name == "sqrt") {
        if (a < 0.0) throwMath("sqrt() requires a non-negative argument");
        result = std::sqrt(a);
    }
    else if (name == "abs") result = std::fabs(a);

    if (!isFiniteValue(result)) throwMath(name + "() result is too large to represent");
    return result;
}

double ExpressionParser::parsePrimary() {
    skipSpaces();
    if (pos >= expression.size())
        throwSyntax("The expression ended unexpectedly; an operand is missing", expression.size());

    if (expression[pos] == '(') {
        const std::size_t open = pos;
        ++pos;
        const double value = parseExpression();
        if (!match(')')) throwSyntax("Missing ')' to close the '(' ", open);
        return value;
    }

    const char c = expression[pos];
    if (std::isalpha(static_cast<unsigned char>(c))) {
        const std::size_t start = pos;
        const std::string name = parseName();
        if (name == "x") return xValue;
        if (name == "pi") return PI;
        if (name == "e") return E;

        skipSpaces();
        const bool called = pos < expression.size() && expression[pos] == '(';
        if (!isKnownFunction(name)) {
            std::string hint;
            for (const char* prefix : {"pi", "x", "e"}) {
                const std::string p = prefix;
                if (name.size() > p.size() && name.compare(0, p.size(), p) == 0 &&
                    isKnownFunction(name.substr(p.size())))
                    hint = "; did you mean " + p + "*" + name.substr(p.size()) + "(...)?";
            }
            if (called) throwSyntax("Unknown function '" + name + "'" + hint, start);
            throwSyntax("Unknown name '" + name + "'; only x, pi and e are variables/constants" + hint, start);
        }
        if (!called) throwSyntax("Function '" + name + "' must be followed by '(', e.g. " + name + "(x)", start);
        return parseFunction(name);
    }

    if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') return parseNumber();

    throwSyntax("Unexpected " + describeChar(c) + " where a number, x, a function or '(' was expected", pos);
}

double ExpressionParser::evaluate() {
    if (expression.find_first_not_of(" \t\n\r") == std::string::npos)
        throw ParseError("Expression is empty");
    const double result = parseExpression();
    skipSpaces();
    if (pos != expression.size()) {
        if (expression[pos] == ')') throwSyntax("Unmatched ')'", pos);
        throwSyntax("Unexpected " + describeChar(expression[pos]) +
                    "; an operator (+ - * / ^ %) is probably missing", pos);
    }
    if (!isFiniteValue(result)) throwMath("Result is not finite");
    return result;
}

double evaluateExpression(const std::string& expression, double x) {
    try {
        return ExpressionParser(expression, x).evaluate();
    } catch (const MathError& error) {
        throw MathError(std::string(error.what()) + " (at x = " + formatNumber(x) + ")");
    }
}
double evaluateExpression(const std::string& expression) {
    return ExpressionParser(expression, 0.0).evaluate();
}

// ----------------------------------------------------------------- graph ----

Graph::Graph() { initialize(); }

void Graph::initialize() {
    for (int row = 0; row < ROWS; ++row) {
        for (int col = 0; col < COLS; ++col) {
            screen[row][col] = ' ';
            isGraph[row][col] = false;
        }
    }
}

void Graph::drawAxes() {
    const int centerRow = ROWS / 2;
    const int centerCol = COLS / 2;
    for (int col = 0; col < COLS; ++col) screen[centerRow][col] = '-';
    for (int row = 0; row < ROWS; ++row) screen[row][centerCol] = '|';
    screen[centerRow][centerCol] = '+';
}

void Graph::putGraphPoint(int row, int col) {
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return;
    // Keep axis glyphs visible where the curve crosses an axis.
    if (row == ROWS / 2 && col == COLS / 2) screen[row][col] = '+';
    else if (row == ROWS / 2) screen[row][col] = '-';
    else if (col == COLS / 2) screen[row][col] = '|';
    else screen[row][col] = '#';
    isGraph[row][col] = true;
}

// Bresenham's algorithm draws a connected, one-cell-wide line.
void Graph::drawLine(int row1, int col1, int row2, int col2) {
    int x0 = col1, y0 = row1, x1 = col2, y1 = row2;
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    while (true) {
        putGraphPoint(y0, x0);
        if (x0 == x1 && y0 == y1) break;
        const int twiceError = 2 * error;
        if (twiceError >= dy) { error += dy; x0 += sx; }
        if (twiceError <= dx) { error += dx; y0 += sy; }
    }
}

void Graph::drawClippedLine(double row1, int col1, double row2, int col2) {
    const double lo = 0.0, hi = ROWS - 1;
    if ((row1 < lo && row2 < lo) || (row1 > hi && row2 > hi)) return; // entirely off-screen
    const double dy = row2 - row1;
    double t0 = 0.0, t1 = 1.0;
    if (dy != 0.0 && isFiniteValue(dy)) {
        const double ta = (lo - row1) / dy, tb = (hi - row1) / dy;
        t0 = std::max(0.0, std::min(ta, tb));
        t1 = std::min(1.0, std::max(ta, tb));
        if (t0 > t1) return;
    } else if (row1 < lo || row1 > hi) {
        return;
    }
    const double c0 = col1 + t0 * (col2 - col1), c1 = col1 + t1 * (col2 - col1);
    drawLine(toRow(row1 + t0 * dy), static_cast<int>(std::lround(c0)),
             toRow(row1 + t1 * dy), static_cast<int>(std::lround(c1)));
}

void Graph::plot(const std::string& text) { plot(text, DEFAULT_X_SCALE, DEFAULT_Y_SCALE); }
void Graph::plot(const std::string& text, double xScale, double yScale) {
    plotGraph(text, *this, xScale, yScale);
}

void plotGraph(const std::string& expression, Graph& graph, double xScale, double yScale) {
    if (!isFiniteValue(xScale) || !isFiniteValue(yScale) || xScale <= 0.0 || yScale <= 0.0)
        throw std::invalid_argument("Scales must be positive and finite");
    if (expression.find_first_not_of(" \t\n\r") == std::string::npos)
        throw ParseError("Expression is empty");

    // Draw into a scratch graph so a failed plot never leaves `graph` half-drawn.
    Graph work;
    work.expression = expression;
    work.drawAxes();

    const int centerRow = ROWS / 2;
    const int centerCol = COLS / 2;
    const double xMin = -centerCol / xScale;
    const double xMax = (COLS - 1 - centerCol) / xScale;

    struct Sample { bool valid = false; double x = 0.0, s = 0.0; };
    Sample previous;
    int evaluated = 0;
    std::string firstMathError;

    for (int col = 0; col < COLS; ++col) {
        Sample current;
        current.x = (col - centerCol) / xScale;
        try {
            const double y = evaluateExpression(expression, current.x);
            current.s = toScreenValue(y, yScale, centerRow);
            current.valid = true;
            ++evaluated;
        } catch (const MathError& error) {
            // Undefined at this x: leave a gap. (Syntax errors are NOT caught: they
            // propagate immediately with their precise message.)
            if (firstMathError.empty()) firstMathError = error.what();
        }

        if (current.valid) {
            if (previous.valid &&
                isContinuousBetween(expression, previous.x, current.x, yScale, centerRow))
                work.drawClippedLine(previous.s, col - 1, current.s, col);
            else if (isVisibleRow(current.s))
                work.putGraphPoint(toRow(current.s), col);
        }
        previous = current;
    }

    if (evaluated == 0) {
        throw MathError("The expression has no real value anywhere in the visible x range [" +
                        formatNumber(xMin) + ", " + formatNumber(xMax) + "]: " + firstMathError);
    }
    bool drewAnything = false;
    for (int row = 0; row < ROWS && !drewAnything; ++row)
        for (int col = 0; col < COLS; ++col)
            if (work.isGraph[row][col]) { drewAnything = true; break; }
    if (!drewAnything) {
        const double yMax = centerRow / yScale;
        const double yMin = -(ROWS - 1 - centerRow) / yScale;
        throw MathError("The expression is defined, but all its values lie outside the visible y range [" +
                        formatNumber(yMin) + ", " + formatNumber(yMax) + "]");
    }
    graph = work;
}

void plotGraph(const std::string& expression, Graph& graph) {
    plotGraph(expression, graph, DEFAULT_X_SCALE, DEFAULT_Y_SCALE);
}

std::istream& operator>>(std::istream& in, Graph& graph) {
    std::string expression;
    if (std::getline(in >> std::ws, expression)) {
        try { graph.plot(expression); }
        catch (const std::exception& error) {
            in.setstate(std::ios::failbit);
            std::cerr << "Could not plot expression: " << error.what() << '\n';
        }
    }
    return in;
}

std::ostream& operator<<(std::ostream& out, const Graph& graph) {
    for (int row = 0; row < ROWS; ++row) {
        for (int col = 0; col < COLS; ++col) {
            if (graph.isGraph[row][col]) out << "\033[31m" << graph.screen[row][col] << "\033[0m";
            else out << graph.screen[row][col];
        }
        out << '\n';
    }
    return out;
}
