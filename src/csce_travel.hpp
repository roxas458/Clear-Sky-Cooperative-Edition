#pragma once
#include <charconv>
#include <chrono>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>

namespace csce_travel {
using Clock = std::chrono::steady_clock;
struct Vote {
    uint64_t serial = 0;
    std::string source, exit;
    Clock::time_point deadline{};
    bool granted = false;
};

struct Council {
    std::map<unsigned, Vote> votes;

    // A changed roster invalidates consent. Grants already made must survive
    // the other players unloading their levels and closing their connections.
    void changed(unsigned id) {
        for (auto& entry : votes) {
            if (!entry.second.granted || entry.first == id)
                entry.second.exit.clear();
        }
    }
    void leave(unsigned id) {
        changed(id);
        votes.erase(id);
    }

    template<class Players>
    std::string process(unsigned id, unsigned host, const Players& players, std::istream& in,
                        Clock::time_point now = Clock::now(), bool campaign_allowed = true) {
        std::string op, extra, token;
        uint64_t serial = 0;
        if (!(in >> op >> token)) return "ERR travel_request";
        const auto end = token.data() + token.size();
        const auto parsed = std::from_chars(token.data(), end, serial);
        if (parsed.ec != std::errc{} || parsed.ptr != end || !serial)
            return "ERR travel_request";

        Vote& vote = votes[id];
        if (op == "BEGIN") {
            std::string source, exit;
            if (!(in >> source >> exit) || in >> extra || source != players.at(id).level ||
                exit.size() > 200 || exit.find_first_not_of(
                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos)
                return "ERR travel_exit";
            if (!host) return "ERR travel_host";
            if (!players.at(id).alive) return "ERR travel_dead";
            if (serial > vote.serial)
                vote = {serial, source, exit, now + std::chrono::seconds(45), false};
            else if (vote.source != source || vote.exit != exit)
                return "ERR travel_stale";
        } else if ((op != "POLL" && op != "CANCEL") || in >> extra) {
            return "ERR travel_request";
        }
        if (serial != vote.serial || vote.exit.empty() || now >= vote.deadline)
            return "ERR travel_stale";
        if (op == "CANCEL") {
            vote.exit.clear();
            return "OK CANCEL";
        }
        if (vote.granted) return "TRAVEL GO";
        if (!host || !players.count(host)) return "ERR travel_host";
        unsigned ready = 0;
        for (const auto& member : players) {
            const auto other = votes.find(member.first);
            if (other != votes.end() && !other->second.granted && other->second.deadline > now &&
                other->second.source == vote.source && other->second.exit == vote.exit &&
                member.second.level == vote.source && member.second.alive &&
                member.second.presence_at <= now &&
                now - member.second.presence_at <= std::chrono::seconds(3))
                ++ready;
        }
        if (ready != players.size())
            return "TRAVEL WAIT " + std::to_string(ready) + "/" + std::to_string(players.size());
        if(!campaign_allowed)return "TRAVEL WAIT CAMPAIGN";
        for (const auto& member : players) {
            auto& accepted = votes.at(member.first);
            accepted.granted = true;
            accepted.deadline = now + std::chrono::seconds(45);
        }
        return "TRAVEL GO";
    }
};
}
