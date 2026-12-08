// Included in bridge.cpp after exchange(). All shared state uses the data mutex.
struct TravelClient {
    uint64_t serial = 0;
    std::string begin, status;
    bool polling = false;
    bool cancel = false;

    void reset() {
        ++serial;
        begin.clear();
        status.clear();
        polling = cancel = false;
    }
} travel;

bool exchange_travel(Sock fd) {
    std::string command, reply;
    uint64_t serial;
    {
        std::lock_guard<std::mutex> lock(data);
        serial = travel.serial;
        if (travel.cancel) {
            command = "TRAVEL CANCEL " + std::to_string(serial);
            travel.cancel = false;
        } else if (!travel.begin.empty()) {
            command.swap(travel.begin);
        } else if (travel.polling) {
            command = "TRAVEL POLL " + std::to_string(serial);
        } else {
            return true;
        }
    }
    if (!exchange(fd, command, reply)) return false;
    std::lock_guard<std::mutex> lock(data);
    if (serial == travel.serial && travel.polling) {
        travel.status = reply;
        travel.polling = reply.rfind("TRAVEL WAIT ", 0) == 0;
    }
    return true;
}
