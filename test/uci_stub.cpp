#include <cstdlib>
#include <iostream>
#include <string>

int main()
{
    const std::string initial = "position fen rnbakabnr/9/1c5c1/p1p1p1p1p/9/9/P1P1P1P1P/1C5C1/9/RNBAKABNR ";
    std::string line;
    std::string position;
    int skill = -1;

    while (std::getline(std::cin, line))
    {
        if (line == "uci")
        {
            std::cout << "id name lesson-fixture\n" << std::flush;
            if (!std::getenv("SCARA_TEST_SKIP_UCIOK")) std::cout << "uciok\n" << std::flush;
        }
        if (line == "isready") std::cout << "readyok\n" << std::flush;
        if (line.find("setoption name Skill Level value ") == 0) skill = std::stoi(line.substr(33));
        if (line.find("position ") == 0) position = line;
        if (line == "go perft 1")
        {
            if (position == initial + "w - - 0 1" || position == initial + "b - - 0 1 moves a6a5")
                std::cout << "a3a4: 1\n\nNodes searched: 1\n" << std::flush;
            else if (position == initial + "b - - 0 1" || position == initial + "w - - 0 1 moves a3a4")
                std::cout << "a6a5: 1\n\nNodes searched: 1\n" << std::flush;
            else if (position == initial + "w - - 0 1 moves a3a4 a6a5")
                std::cout << "c3c4: 1\n\nNodes searched: 1\n" << std::flush;
            else
                std::cout << "Nodes searched: 0\n" << std::flush;
        }
        if (line == "go movetime 100" && skill == 12) std::cout << "info depth 1\nbestmove a3a4\n" << std::flush;
        if (line == "quit") return 0;
    }
}
