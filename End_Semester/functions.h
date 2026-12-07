
#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include <string>
#include "common.h"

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
    std::string parseName();
    double parseFunction(const std::string&);

public:
    ExpressionParser(const std::string&, double);
    double evaluate();          
};

double evaluateExpression(const std::string&);
double evaluateExpression(const std::string&, double);

#endif
