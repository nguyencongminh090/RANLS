// Deterministic Gomocup transcript for both the reference and managed session.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <string>

namespace {
bool put(std::FILE *stream, const std::string &data)
{
    return std::fwrite(data.data(), 1, data.size(), stream) == data.size()
        && std::fflush(stream) == 0;
}

// ENG-04: two lines in one write, then END, then output nobody asked for.
// "drain" leaves a marker only if every byte was accepted. "forever" ignores
// END and writes until it is killed or the pipe breaks.
int afterEnd(const std::string &mode, const std::string &streams, const char *marker)
{
    const bool out = streams != "err", err = streams != "out";
    if (out) put(stdout, "ready\nsecond\n");
    if (err) put(stderr, "ready\nsecond\n");
    for (std::string line; std::getline(std::cin, line) && line != "END";) {}
    // Over the reader's 1 MiB line limit, with no terminator.
    const std::string burst = "5,2\nINFO PV DONE\n" + std::string(2 * 1024 * 1024, 'x');
    if (mode == "forever") {
        std::thread other([&] { while (put(stderr, burst)) {} });
        while (put(stdout, burst)) {}
        other.join();
        return 1;
    }
    bool errorsSent = true;
    std::thread other([&] { if (err) errorsSent = put(stderr, burst); });
    const bool linesSent = !out || put(stdout, burst);
    other.join();
    if (!linesSent || !errorsSent) return 1;
    std::ofstream(marker) << "done";
    return 0;
}
} // namespace

int main(int argc, char **argv)
{
    using namespace std::chrono_literals;
    const std::string mode = argc > 1 ? argv[1] : "";
    if (argc > 1) {
        if (mode == "drain" && argc == 4) return afterEnd(mode, argv[2], argv[3]);
        if (mode == "forever") return afterEnd(mode, "both", nullptr);
        if (mode == "pipes" && argc == 3) {
            const auto cwd = std::filesystem::current_path().filename().u8string();
            std::cout << argv[2] << " in " << std::string(cwd.begin(), cwd.end());
            std::cout.flush();
            for (int i = 0; i < 2000; ++i) std::cerr << std::string(96, 'e') << '\n';
            std::cerr << "done\n";
#ifndef _WIN32
            std::cout << '\r'; // Windows text mode already writes CRLF
#endif
            std::cout << "\npart" << std::flush;
            std::string line;
            std::getline(std::cin, line);
            std::cout << "ial"; // EOF without terminator
            return 0;
        }
        if (mode == "blocked") {
            std::this_thread::sleep_for(10s);
            return 0;
        }
        if (mode == "broken") {
            std::string line;
            std::getline(std::cin, line);
            std::fclose(stdin);
            std::this_thread::sleep_for(10s);
            return 0;
        }
    }
    bool first = true;
    std::string block;
    for (std::string line; std::getline(std::cin, line);) {
        if (line == "END" || line == "CRASH") return 0;
        if (mode == "hold") continue;
        if (mode == "late" && first && (line.starts_with("YXNBEST") || line == "BEGIN" ||
                                        (line == "DONE" && block == "BOARD"))) continue;
        if (line == "STOP" || line == "YXSTOP") {
            if (mode == "late" && first) {
                first = false;
                std::this_thread::sleep_for(35ms);
                std::cout << "5,2\n" << std::flush;
            }
            continue;
        }
        if (line.starts_with("EVALUATE ")) {
            std::cout << "VALUE " << line.substr(9) << "\n" << std::flush;
            continue;
        }
        if (line == "FRAME") {
            std::cout << "BEGIN-REPORT\nRESULT 123\nEND-REPORT\n" << std::flush;
            continue;
        }
        if (line.starts_with("START ")) {
            std::cerr << "\ndiagnostic\n";
            std::cout << "\nOK\n\n"; // some engines pad their replies with blank lines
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
