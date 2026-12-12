// Link against the instrumented bridge and pass this binary to party_soak.py
// with --cycle-tool. Run as its own process for leak checks on normal exit.
#include "bridge.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void cycle(unsigned port, unsigned generation) {
    require(cst_start("127.0.0.1", port, "Host"), "start");
    require(cst_pose_replica("marsh", static_cast<float>(generation), 0, 0, 0, 1, 0,
        "team", 1, 0, generation), "local pose");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (cst_world_role() != 2) {
        require(std::chrono::steady_clock::now() < deadline, "host join");
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    require(cst_world_enable(1), "world");
    require(cst_story_submit("STORYSCAN marsh 1 intro 1 intro 0 1 112"), "story");
    require(cst_dialogue_submit("1 1 7 2 marsh topic greeting - -"), "dialogue");
    require(cst_cutscene_submit("1 1 123 P1 marsh 1 2 3 0 0 1 0 1 0 75"), "camera");
    require(cst_travel_begin("marsh gate_123"), "travel");
    // Vary the unload point relative to the 50 ms bridge tick.
    std::this_thread::sleep_for(std::chrono::milliseconds(generation % 70));
    require(cst_clear_pose() && !cst_world_role(), "authority after unload");
    cst_stop();
    char buffer[256]{};
    require(cst_status(buffer, sizeof(buffer)) > 0 && !std::strcmp(buffer, "OFFLINE"), "shutdown");
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "expected local server port");
        const auto port = std::stoul(argv[1]);
        require(port && port <= 65535, "invalid port");
        for (unsigned i = 1; i <= 100; ++i)
            cycle(static_cast<unsigned>(port), i);
        std::cout << "PASS 100 bridge cycles with queued RPCs and actor unload\n";
    } catch (const std::exception& e) {
        cst_stop();
        std::cerr << "Bridge lifecycle failure during " << e.what() << '\n';
        return 1;
    }
}
