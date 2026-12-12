// Members of the game-thread Hook. Retain the local object ID, never its pointer.
WorldSubmit travel_begin = nullptr;
Status travel_status = nullptr;
Stop travel_cancel = nullptr;
bool travel_enabled = false, travel_waiting = false;
u16 travel_gate = 0xffff;
u16 travel_graph = 0;
u32 travel_node = 0;
Fvector travel_destination{};
std::string travel_hud;

void end_travel() {
    if (travel_waiting && travel_cancel) travel_cancel();
    travel_waiting = false;
    travel_gate = 0xffff;
    travel_hud.clear();
}
bool offer_travel(u16 graph, u32 node, const Fvector& dest) {
    if (!travel_enabled) return false;
    if (!g_pGameLevel || !Level().cst_hud_world.ready() || !g_actor || g_actor->getDestroy() ||
        !g_actor->cst_incarnation() || Level().CurrentControlEntity()!=g_actor ||
        Level().CurrentEntity()!=g_actor || !g_actor->g_Alive() ||
        !travel_begin || !travel_status || !ai().get_game_graph()) return true;
    auto* actor = g_actor;
    CLevelChanger* match = nullptr;
    for (auto* gate : g_lchangers) {
        if (!gate || !gate->IsLevelChangerEnabled() || !gate->cst_destination(graph, node, dest) ||
            !gate->feel_touch_contact(actor)) continue;
        if (match) return true;
        match = gate;
    }
    if (!match) return true;
    if (travel_waiting && travel_gate == match->ID() &&
        match->cst_destination(travel_graph, travel_node, travel_destination)) return true;
    end_travel();
    const auto& guid = ai().game_graph().header().guid();
    const auto name = match->cName();
    const auto exit = csce_exit::token(name.c_str());
    std::string key = std::string(Level().name().c_str()) + " " + exit + "_" +
        std::to_string(guid.g[0]) + "_" + std::to_string(guid.g[1]) + "_" +
        std::to_string(graph) + "_" + std::to_string(node);
    if (!travel_begin(key.c_str())) {
        travel_hud = " | Travel: waiting for server";
        Msg("[CSCE travel] Connect to the host, then try the exit again.");
        return true;
    }
    travel_waiting = true;
    travel_gate = match->ID();
    travel_graph = graph;
    travel_node = node;
    travel_destination = dest;
    travel_hud = " | Travel: waiting for team";
    Msg("[CSCE travel] Waiting at %s. Stay in the exit to travel together.", exit.c_str());
    return true;
}
void travel_frame(CLevel& level, CActor& actor) {
    if (!travel_waiting) return;
    auto* gate = smart_cast<CLevelChanger*>(level.Objects.net_Find(travel_gate));
    // A native object ID can be reused while a slow client's poll is pending.
    if (!gate || gate->getDestroy() || !actor.g_Alive() || !gate->IsLevelChangerEnabled() ||
        !gate->cst_destination(travel_graph, travel_node, travel_destination) ||
        !gate->feel_touch_contact(&actor)) {
        end_travel();
        return;
    }
    char reply[96]{};
    if (travel_status && travel_status(reply, sizeof(reply)) > 0) {
        if (std::strcmp(reply, "TRAVEL GO") == 0) {
            end_travel();
            Msg("[CSCE travel] Team accepted exit %s", csce_exit::token(gate->cName().c_str()).c_str());
            gate->cst_cross();
            return;
        }
        if (std::strncmp(reply, "TRAVEL WAIT", 11) == 0) {
            travel_hud = std::string(" | ") + reply;
            return;
        }
    }
    end_travel();
    Msg("[CSCE travel] Request ended. Confirm the exit again to retry.");
}
