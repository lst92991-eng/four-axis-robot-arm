#include <cstdlib>
#include <iostream>
#include <string>
int main()
{
    std::string line;
    while (std::getline(std::cin, line))
    {
        if (line == "uci")
        {
            std::cout << "id name lesson-fixture\n" << std::flush;
            if (!std::getenv("SCARA_TEST_SKIP_UCIOK")) std::cout << "uciok\n" << std::flush;
        }
        if (line == "isready") std::cout << "readyok\n" << std::flush;
        if (line == "go perft 1") std::cout << "a3a4: 1\n\nNodes searched: 1\n" << std::flush;
        if (line.find("go movetime ") == 0) std::cout << "info depth 1\nbestmove a3a4\n" << std::flush;
        if (line == "quit") return 0;
    }
}
