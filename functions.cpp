#include "functions.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>


namespace { double realPower(double base, double exponent); }



ExpressionParser::ExpressionParser(
    const std::string& text, double x) {

    expression = text;
    pos = 0;
    xValue = x;
}


void ExpressionParser::skipSpaces() {
    while (pos < expression.size() &&
           std::isspace(
               static_cast<unsigned char>(expression[pos]))) {
        ++pos;
    }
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
        if (match('+')) {
            value += parseTerm();
        }
        else if (match('-')) {
            value -= parseTerm();
        }
        else {
            break;
        }

        if (!std::isfinite(value)) {
            throw DomainError(
                "Mathematical result is out of range");
        }
    }

    return value;
}



double ExpressionParser::parseTerm() {
    double value = parseUnary();

    while (true) {
        skipSpaces();

        if (pos + 1 < expression.size() &&
            expression[pos] == '*' &&
            expression[pos + 1] == '*') {
            break;
        }

        if (match('*')) {
            value *= parseUnary();
        }
        else if (match('/')) {
            double divisor = parseUnary();

            if (divisor == 0.0) {
                throw DomainError("Division by zero");
            }

            value /= divisor;
        }
        else if (match('%')) {
            double divisor = parseUnary();

            if (divisor == 0.0) {
                throw DomainError("Modulus by zero");
            }

            value = std::fmod(value, divisor);
        }
        else {

            skipSpaces();

            if (pos >= expression.size()) {
                break;
            }

            char c = expression[pos];

            bool beginsPrimary =
                c == '(' ||
                c == '.' ||
                std::isdigit(static_cast<unsigned char>(c)) ||
                std::isalpha(static_cast<unsigned char>(c));

            if (beginsPrimary) {
                value *= parseUnary();
            }
            else {
                break;
            }
        }

        if (!std::isfinite(value)) {
            throw DomainError(
                "Mathematical result is out of range");
        }
    }

    return value;
}



double ExpressionParser::parseUnary() {
    if (match('+')) {
        return parseUnary();
    }

    if (match('-')) {
        return -parseUnary();
    }

    return parsePower();
}



double ExpressionParser::parsePower() {
    double base = parsePrimary();

    skipSpaces();

    bool hasExponent = false;

    
    if (pos < expression.size() &&
        expression[pos] == '^') {

        ++pos;
        hasExponent = true;
    }

    
    else if (pos + 1 < expression.size() &&
             expression[pos] == '*' &&
             expression[pos + 1] == '*') {

        pos += 2;
        hasExponent = true;
    }

    if (hasExponent) {
        
        
        double exponent = parseUnary();

        base = realPower(base, exponent);

        if (!std::isfinite(base)) {
            throw DomainError(
                "Invalid exponentiation");
        }
    }

    return base;
}



std::string ExpressionParser::parseName() {
    skipSpaces();

    std::string name;

    while (pos < expression.size() &&
           std::isalnum(
               static_cast<unsigned char>(expression[pos]))) {

        name += expression[pos++];
    }

    return name;
}

namespace {

struct UnaryFunc {
    const char* name;
    double (*fn)(double);
    bool (*domainOk)(double);
    const char* domainMsg;
};
bool anyValue(double) { return true; }
bool inUnit(double a) { return a >= -1 && a <= 1; }
bool positive(double a) { return a > 0; }
bool nonNegative(double a) { return a >= 0; }
bool nonZeroSin(double a) { return std::fabs(std::sin(a)) > 1e-15; }
bool nonZeroCos(double a) { return std::fabs(std::cos(a)) > 1e-15; }

const UnaryFunc kFuncs[] = {
    {"sin",  [](double a) { return std::sin(a); },  anyValue, ""},
    {"cos",  [](double a) { return std::cos(a); },  anyValue, ""},
    {"tan",  [](double a) { return std::tan(a); },  anyValue, ""},
    {"cot",  [](double a) { return std::cos(a) / std::sin(a); }, nonZeroSin, "cot undefined here"},
    {"sec",  [](double a) { return 1.0 / std::cos(a); }, nonZeroCos, "sec undefined here"},
    {"csc",  [](double a) { return 1.0 / std::sin(a); }, nonZeroSin, "csc undefined here"},
    {"asin", [](double a) { return std::asin(a); }, inUnit, "asin argument must be in [-1, 1]"},
    {"acos", [](double a) { return std::acos(a); }, inUnit, "acos argument must be in [-1, 1]"},
    {"atan", [](double a) { return std::atan(a); }, anyValue, ""},
    {"sinh", [](double a) { return std::sinh(a); }, anyValue, ""},
    {"cosh", [](double a) { return std::cosh(a); }, anyValue, ""},
    {"tanh", [](double a) { return std::tanh(a); }, anyValue, ""},
    {"ln",   [](double a) { return std::log(a); },  positive, "ln requires a positive argument"},
    {"log",  [](double a) { return std::log10(a); }, positive, "log requires a positive argument"},
    {"log10",[](double a) { return std::log10(a); }, positive, "log requires a positive argument"},
    {"exp",  [](double a) { return std::exp(a); },  anyValue, ""},
    {"sqrt", [](double a) { return std::sqrt(a); }, nonNegative, "sqrt requires a non-negative argument"},
    {"cbrt", [](double a) { return std::cbrt(a); }, anyValue, ""},
    {"abs",  [](double a) { return std::fabs(a); }, anyValue, ""},
    {"floor",[](double a) { return std::floor(a); }, anyValue, ""},
    {"ceil", [](double a) { return std::ceil(a); }, anyValue, ""},
    {"sign", [](double a) { return static_cast<double>((a > 0) - (a < 0)); }, anyValue, ""},
};


double realPower(double base, double exponent) {
    if (base >= 0 || exponent == std::floor(exponent)) return std::pow(base, exponent);
    for (int q = 3; q <= 15; q += 2) {
        double p = exponent * q, pr = std::round(p);
        if (std::fabs(p - pr) < 1e-9 * q) {
            double r = std::pow(-base, exponent);
            return (static_cast<long long>(pr) % 2 != 0) ? -r : r;
        }
    }
    return std::pow(base, exponent);   
}
}  

double ExpressionParser::parseFunction(const std::string& name) {
    if (!match('(')) {
        throw ParseError("Expected '(' after function name: " + name);
    }
    double a = parseExpression();

    if (name == "mod") {                      
        if (!match(',')) throw ParseError("Expected ',' between mod arguments");
        double b = parseExpression();
        if (!match(')')) throw ParseError("Missing closing parenthesis in mod()");
        if (b == 0.0) throw DomainError("Modulus by zero");
        return std::fmod(a, b);
    }
    if (!match(')')) throw ParseError("Missing closing parenthesis for " + name);

    for (const UnaryFunc& f : kFuncs) {
        if (name == f.name) {
            if (!f.domainOk(a)) throw DomainError(f.domainMsg);
            double r = f.fn(a);                
            if (!std::isfinite(r)) throw DomainError("Mathematical result is out of range");
            return r;
        }
    }
    throw ParseError("Unknown function: " + name);
}

double ExpressionParser::parsePrimary() {
    skipSpaces();

    if (pos >= expression.size()) {
        throw ParseError(
            "Unexpected end of expression");
    }

    
    if (match('(')) {
        double value = parseExpression();

        if (!match(')')) {
            throw ParseError(
                "Missing closing parenthesis");
        }

        return value;
    }

    
    if (expression[pos] == 'x' &&
        (pos + 1 == expression.size() ||
         !std::isalnum(
             static_cast<unsigned char>(expression[pos + 1])))) {

        ++pos;
        return xValue;
    }

    
    if (expression.compare(pos, 2, "pi") == 0 &&
        (pos + 2 == expression.size() ||
         !std::isalnum(
             static_cast<unsigned char>(expression[pos + 2])))) {

        pos += 2;
        return PI;
    }

    
    if (expression[pos] == 'e' &&
        (pos + 1 == expression.size() ||
         !std::isalnum(
             static_cast<unsigned char>(expression[pos + 1])))) {

        ++pos;
        return std::exp(1.0);
    }

    
    if (std::isalpha(
            static_cast<unsigned char>(expression[pos]))) {

        std::string name = parseName();

        return parseFunction(name);
    }

    
    if (std::isdigit(
            static_cast<unsigned char>(expression[pos])) ||
        expression[pos] == '.') {

        std::size_t consumed = 0;

        double value = std::stod(
            expression.substr(pos), &consumed);

        if (consumed == 0) {
            throw ParseError(
                "Invalid numeric literal");
        }

        pos += consumed;

        return value;
    }

    throw ParseError(
        std::string("Unexpected character: ") +
        expression[pos]);
}



double ExpressionParser::evaluate() {
    double result = parseExpression();

    skipSpaces();

    if (pos != expression.size()) {
        throw ParseError(
            "Unexpected text near: " + expression.substr(pos));
    }

    if (!std::isfinite(result)) {
        throw DomainError("Result is not finite");
    }

    return result;
}


double evaluateExpression(
    const std::string& expression, double x) {

    ExpressionParser parser(expression, x);

    return parser.evaluate();
}


double evaluateExpression(const std::string& expression) {
    return evaluateExpression(expression, 0.0);
}

