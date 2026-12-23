// Deterministic Gomocup transcript for both the reference and managed session.
#include <iostream>
#include <string>

int main()
{
    std::string block;
    for (std::string line; std::getline(std::cin, line);) {
        if (line == "END") return 0;
        if (line.starts_with("START ")) {
            std::cerr << "diagnostic\n";
            std::cout << "OK\n";
        } else if (line == "BOARD" || line == "YXBOARD" || line == "YXANALZ"
                   || line == "yxquerydatabaseallt") {
            block = line;
        } else if (line == "DONE" && block == "yxquerydatabaseallt") {
            std::cout << "MESSAGE DATABASE REFRESH\nMESSAGE DATABASE bad row\n"
                         "MESSAGE DATABASE 2 3 22083 -6 5 1 1 win  in 4\nMESSAGE DATABASE DONE\n";
        } else if (line == "BEGIN" || (line == "DONE" && block == "BOARD")) {
            std::cout << "3,2\n";
        } else if (line.starts_with("YXNBEST ") || (line == "DONE" && block == "YXANALZ")) {
            std::cout << "MESSAGE REALTIME BEST 1,4\nINFO PV 0\nINFO NUMPV 1\n"
                         "MESSAGE multipv 1 depth 6-8 n 112 v 9 pv 1,4\n"
                         "INFO DEPTH 6\nINFO TOTALNODES 115\nINFO NODES 11\n"
                         "INFO EVAL 10\nINFO WINRATE 0.61\nINFO BESTLINE 1,4 A1\n"
                         "INFO PV DONE\n1,4\n";
        }
        std::cout.flush();
    }
}
