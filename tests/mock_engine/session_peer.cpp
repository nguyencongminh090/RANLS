// Deterministic Gomocup transcript for both the reference and managed session.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <string>

#ifndef _WIN32
#include <csignal>
#include <unistd.h>
#endif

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

// ENG-05: the ways a child can end, or stop being reachable.
int endings(const std::string &mode, const char *argument)
{
    using namespace std::chrono_literals;
    if (mode == "linger") { // closes its output well before it is finished
        put(stdout, "ready\n");
        std::fclose(stdout);
        std::this_thread::sleep_for(400ms);
        std::ofstream(argument) << "done";
        return 3;
    }
    if (mode == "deaf") { // closes its output and stays
        std::fclose(stdout);
        std::this_thread::sleep_for(30s);
        return 0;
    }
    if (mode == "exit") return std::stoi(argument);
    if (mode == "lastword") { // the GUI's write fails before the reply arrives
        std::fclose(stdin);
        put(stdout, "ready\n");
        std::this_thread::sleep_for(300ms);
        put(stdout, "5,2\npart");
        return 0;
    }
    if (mode == "finalmove") { // answers and leaves in the same breath
        std::string block;
        for (std::string line; std::getline(std::cin, line);) {
            if (line == "BOARD") block = line;
            else if (line == "BEGIN" || (line == "DONE" && block == "BOARD")) break;
        }
        put(stdout, "3,2");
        return 0;
    }
#ifndef _WIN32
    if (mode == "signal") {
        std::raise(SIGTERM);
        return 0;
    }
    if (mode == "orphan") { // a descendant keeps both pipes open
        put(stdout, "5,2\npart");
        if (::fork() == 0) {
            ::sleep(3);
            ::_exit(0);
        }
        ::_exit(3);
    }
#endif
    if (mode == "noerr") { // stderr alone closing is not an exit
        std::fclose(stderr);
        for (std::string line; std::getline(std::cin, line) && line != "END";) put(stdout, line + "\n");
        return 0;
    }
    return -1;
}

// ENG-06: a database engine that behaves like Rapfi. It records what it reads,
// drops every command except STOP and END while it thinks, and answers ABOUT and
// save requests in order. bad.db does not load and new.db does not exist yet.
// Options: save=<ms>, load=<ms>, version=<text>, lossy, hang, hang=<command>,
// die, failsave, plain, slowstop.
int database(int argc, char **argv)
{
    using namespace std::chrono_literals;
    std::ofstream record(argv[2], std::ios::app);
    bool lossy = false, die = false, failsave = false, plain = false, slowstop = false;
    int saveMs = 0, loadMs = 0;
    std::string version = "0.43.02", hang; // reads nothing more after this command
    for (int i = 3; i < argc; ++i) {
        const std::string option = argv[i];
        if (option.starts_with("version=")) version = option.substr(8);
        if (option.starts_with("save=")) saveMs = std::stoi(option.substr(5));
        if (option.starts_with("load=")) loadMs = std::stoi(option.substr(5));
        slowstop |= option == "slowstop";
        lossy |= option == "lossy";
        if (option == "hang") hang = "STOP";
        if (option.starts_with("hang=")) hang = option.substr(5);
        die |= option == "die";
        failsave |= option == "failsave";
        plain |= option == "plain";
    }
    const auto say = [](const std::string &line) { std::cout << line << std::endl; };
    if (!plain) say("MESSAGE Rapfi " + version + " (fixture)");
    bool thinking = false, lose = false, hung = false;
    std::string block;
    for (std::string line; std::getline(std::cin, line);) {
        const bool stop = line == "STOP" || line == "YXSTOP";
        if (hung) continue;
        if (line != "END" && !stop && (thinking || lose)) {
            record << "dropped " << line << std::endl;
            lose = false;
            continue;
        }
        record << line << std::endl;
        if (line == "END") return 0;
        if (!hang.empty() && line.starts_with(hang)) { hung = true; continue; }
        if (stop) {
            if (die) return 3;
            if (slowstop) std::this_thread::sleep_for(200ms);
            if (thinking) say("5,2");
            thinking = false;
            lose = lossy; // the first line after the move is lost, as on Rapfi 0.43
        } else if (line == "ABOUT") {
            if (!plain) say("name=\"Rapfi\", version=\"" + version + "\", author=\"fixture\"");
        } else if (line.starts_with("START ")) {
            say("OK");
        } else if (line.starts_with("YXSETDATABASE ")) {
            // Copied from Rapfi 0.43.01, 0.43.02 and 0.44.01. They name every
            // database they open and say no more about a new file.
            const auto path = line.substr(14);
            say("MESSAGE Opening yixin database at " + path + " ...");
            std::this_thread::sleep_for(std::chrono::milliseconds(loadMs));
            if (path == "new.db") continue;
            say("MESSAGE DATABASE LOAD START " + path);
            if (path == "bad.db") {
                say("ERROR Failed to create yixin database: Failed to open LZ4 compressed YXDB file bad.db");
                continue;
            }
            say("MESSAGE DATABASE LOAD DONE");
            say("MESSAGE Loaded Yixin database (2 records) using 0 ms.");
        } else if (line.starts_with("YXDBMERGE ") || line.starts_with("YXDBSPLIT ")) {
            // Both name their file with the same line as a switch. A split
            // always makes a new file, and 0.43 makes one for a merge too.
            const auto path = line.substr(10);
            say("MESSAGE Opening yixin database at " + path + " ...");
            say("MESSAGE DATABASE SAVE START " + path);
            say("MESSAGE DATABASE SAVE DONE");
        } else if (line == "BOARD" || line == "YXBOARD") {
            block = line;
        } else if (line.starts_with("YXNBEST ") || line == "BEGIN" ||
                   (line == "DONE" && block == "BOARD")) {
            thinking = true;
        } else if (line == "YXSAVEDATABASE") {
            say("MESSAGE DATABASE SAVE START fixture.db");
            std::this_thread::sleep_for(std::chrono::milliseconds(saveMs));
            if (failsave) say("ERROR Failed to open YXDB file at fixture.db");
            say("MESSAGE Saved database file using " + std::to_string(saveMs) + " ms.");
        }
        if (line == "DONE") block.clear();
    }
    return 0;
}

// PROTO-14: an engine that keeps a board and refuses BEGIN while it has stones.
// The arguments name the commands that empty it. Rapfi does that for START,
// RESTART and BOARD, the official Gomocup example for RESTART alone. Other
// engines may not know RESTART, because it is optional. Each move is "n,0" with
// the number of stones it was played on, so 0,0 means an empty board.
int stones(int argc, char **argv)
{
    const auto empties = [=](const std::string &command) {
        return std::find(argv + 2, argv + argc, command) != argv + argc;
    };
    int onBoard = 0;
    bool block = false;
    const auto move = [&onBoard] { std::cout << onBoard++ << ",0" << std::endl; };
    for (std::string line; std::getline(std::cin, line) && line != "END";) {
        const auto verb = line.substr(0, line.find(' '));
        if (block) {
            if (line != "DONE") { ++onBoard; continue; }
            block = false;
            move();
        } else if (verb == "START" || verb == "RESTART" || verb == "BOARD") {
            if (empties(verb)) onBoard = 0;
            if (verb == "BOARD") block = true;
            else std::cout << (verb == "START" || empties(verb) ? "OK" : "UNKNOWN command") << std::endl;
        } else if (verb == "BEGIN") {
            if (onBoard) std::cout << "ERROR Board is not empty." << std::endl;
            else move();
        } else if (verb == "TURN") {
            ++onBoard;
            move();
        }
    }
    return 0;
}
} // namespace

int main(int argc, char **argv)
{
    using namespace std::chrono_literals;
    const std::string mode = argc > 1 ? argv[1] : "";
    if (argc > 1) {
        if (mode == "db" && argc > 2) return database(argc, argv);
        if (mode == "stones") return stones(argc, argv);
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
        if (const int code = endings(mode, argc > 2 ? argv[2] : ""); code >= 0) return code;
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
        if (line == "DONE") block.clear();
        std::cout.flush();
    }
}
