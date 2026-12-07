#include "functions.h"

#include <exception>
#include <iostream>
#include <string>

int main() {
    Graph graph;
    std::cout << "ASCII Terminal Graphing Calculator (angles in radians)\n"
              << "Operators : + - * / % ^ (or **), implicit product (2x, 2(x+1))\n"
              << "Functions : sin cos tan asin acos atan ln log(=log10) exp sqrt abs mod(a,b)\n"
              << "Constants : pi, e      Variable: x\n"
              << "Enter a function of x (examples: x^2+sin(x), tan(x), 1/x): ";

    std::string line;
    if (!std::getline(std::cin, line)) {
        std::cerr << "Error: no input was received.\n";
        return 1;
    }

    try {
        graph.plot(line);
    } catch (const ParseError& error) {
        std::cerr << "Syntax error: " << error.what() << '\n';
        return 1;
    } catch (const MathError& error) {
        std::cerr << "Math error: " << error.what() << '\n';
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }

    std::cout << "\ny = " << graph.getExpression() << "\n\n" << graph;

    const double xMin = -(COLS / 2) / DEFAULT_X_SCALE;
    const double xMax = (COLS - 1 - COLS / 2) / DEFAULT_X_SCALE;
    const double yMax = (ROWS / 2) / DEFAULT_Y_SCALE;
    const double yMin = -(ROWS - 1 - ROWS / 2) / DEFAULT_Y_SCALE;
    std::cout << "\nScale: 1 column = " << 1.0 / DEFAULT_X_SCALE << " x-units; 1 row = "
              << 1.0 / DEFAULT_Y_SCALE << " y-units.\n"
              << "Visible window: x in [" << xMin << ", " << xMax << "], y in ["
              << yMin << ", " << yMax << "].\n"
              << "Gaps in the curve mark points where the function is undefined or discontinuous.\n";
    return 0;
}
