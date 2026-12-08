int cst_travel_begin(const char* route) {
    try {
        if (!route) return 0;
        const std::string value(route);
        if (value.empty() || value.size() > 250 ||
            value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ") != std::string::npos)
            return 0;
        std::lock_guard<std::mutex> lock(data);
        if (stop || !current_host || !current_self || hide_pending) return 0;
        travel.reset();
        travel.begin = "TRAVEL BEGIN " + std::to_string(travel.serial) + " " + value;
        travel.status = "TRAVEL WAIT";
        travel.polling = true;
        return 1;
    } catch (...) { return 0; }
}
void cst_travel_cancel() {
    std::lock_guard<std::mutex> lock(data);
    travel.cancel = travel.polling || !travel.status.empty();
    travel.polling = false;
    travel.begin.clear();
    travel.status.clear();
}
int cst_travel_status(char* output, unsigned capacity) {
    try {
        std::lock_guard<std::mutex> lock(data);
        return copy_world(travel.status, output, capacity);
    } catch (...) { return -1; }
}
