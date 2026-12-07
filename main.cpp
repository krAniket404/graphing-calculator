
#include "session.h"

#include <cstdlib>
#include <unistd.h>

int main(int argc, char** argv) {
    Ansi::enabled = isatty(STDOUT_FILENO) && !std::getenv("NO_COLOR");

    Session session;
    std::cout << "Function grapher: plots several graphs, finds roots, intercepts, slopes,\n"
                 "asymptotes, discontinuities, intersections and the angles between graphs.\n"
                 "Operators: + - * / % ^   functions: sin cos tan asin acos atan sinh cosh tanh\n"
                 "ln log exp sqrt cbrt abs floor ceil sign cot sec csc mod(a,b)   constants: pi e\n\n";
    try {
        std::vector<std::string> given(argv + 1, argv + argc);
        int count = 0;
        if (given.empty()) {
            while (true) {
                std::cout << "How many graphs do you want to plot (1-" << Session::MAX_GRAPHS << ")? " << std::flush;
                std::string line;
                if (!std::getline(std::cin, line)) throw EndOfInput();
                std::istringstream is(line);
                if (is >> count && count >= 1 && count <= static_cast<int>(Session::MAX_GRAPHS)) break;
                std::cout << "  Please enter a number from 1 to " << Session::MAX_GRAPHS << ".\n";
            }
        }
        for (int i = 0; i < (given.empty() ? count : static_cast<int>(given.size())); ++i) {
            while (true) {
                std::string expr;
                if (!given.empty()) expr = given[i];
                else {
                    std::cout << "Enter y = f(x) for graph " << i + 1 << ": " << std::flush;
                    if (!std::getline(std::cin, expr)) throw EndOfInput();
                }
                try { session.addGraph(expr); break; }
                catch (const InputError& e) {
                    std::cout << "  " << e.what() << "\n";
                    if (!given.empty()) return 1;
                }
            }
        }
        session.refresh();
        session.show(std::cout);
        session.run();
    } catch (const EndOfInput&) {
        std::cout << "\nGoodbye.\n";
    }
    return 0;
}
