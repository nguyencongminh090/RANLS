#include "vendor/doctest.h"
#include "command/command_dispatcher.h"
#include "engine/engine_controller.h"
#include "session_files.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

TEST_CASE("PROTO-11: profile and .ptc commands share help, validation and one writer")
{
    session_test::Files files;
    const auto profile = files.dir / "console.ext";
    const auto ptc = files.dir / "console.ptc";
    std::ofstream(profile) << "command estimate name=EVALUATE args=int until=custom:value\n"
                              "doc estimate Evaluate an integer\n"
                              "parse value regex=\"^VALUE ([0-9]+)$\" fields=result:int\n";
    std::ofstream(ptc) << R"PTC(ptc_version = 1
extends = "gomocup"
[[command]]
name = "legacy"
group = "info"
send = "LEGACY"
[[command.on_reply]]
pattern = "OLD {n:int}"
action = """
log("old reply")
"""
)PTC";

    std::vector<std::string> sent, log, output, actions;
    GameState game;
    EngineProcess process;
    EngineController ctrl(game, process);
    CommandDispatcher dispatcher({
        .gameState = game,
        .controller = ctrl,
        .print = [&](const std::string &line) { output.push_back(line); },
        .clearConsole = [] {}
    });
    auto cfg = game.engineConfig();
    cfg.enginePath = MOCK_ENGINE_PATH;
    cfg.protocolProfilePath = session_test::utf8(profile);
    cfg.protocolExtensionPath = session_test::utf8(ptc);
    game.setEngineConfig(cfg);
    ctrl.signal_line_sent.connect([&](const auto &line) { sent.push_back(line); });
    ctrl.signal_engine_output.connect([&](auto, auto line) { log.push_back(line); });
    ctrl.signal_custom_action.connect([&](const auto &action) { actions.push_back(action.sink); });
    ctrl.startEngine();
    dispatcher.syncExtensionCommands();
    dispatcher.printHelp();
    CHECK(std::any_of(output.begin(), output.end(), [](const auto &line) {
        return line.find("!estimate") != line.npos && line.find("Evaluate an integer") != line.npos;
    }));
    dispatcher.executeLine("!estimate 5");
    dispatcher.executeLine("!legacy");
    CHECK(sent == std::vector<std::string>{"EVALUATE 5"});
    process.signal_line_received.emit("VALUE 5");
    CHECK(sent == std::vector<std::string>{"EVALUATE 5", "LEGACY"});
    CHECK(std::find(log.begin(), log.end(), "value result=5") != log.end());
    process.signal_line_received.emit("OLD 5");
    CHECK(actions == std::vector<std::string>{"log"});

    sent.clear();
    dispatcher.executeLine("!info set stop_verb INVALID");
    CHECK(sent.empty());
    CHECK(game.engineConfig().customParams.count("stop_verb") == 0);
    dispatcher.executeLine("!db comment h3 a useful note");
    CHECK(sent == std::vector<std::string>{
        "YXEDITTEXTDATABASE \"a useful note\"", "12,7", "DONE", "yxquerydatabaseallt", "DONE"});
}
