#include "../common/runtime.h"
#include <iostream>
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    std::string service = argv[1];
    if (service != "telephonyd" && service != "wifid" && service != "alarmd")
        return 2;
    int fd = phone::connectSocket(phone::socketPath(service));
    if (fd < 0)
        return 1;
    auto req = phone::Json::obj();
    req["version"] = 1;
    req["id"] = "diagnostic";
    req["action"] = service == "wifid" ? "get_status" : "get_state";
    if (!phone::sendAll(fd, req.dump() + "\n")) {
        close(fd);
        return 1;
    }
    auto deadline = phone::nowMs() + 5000;
    std::string buffer;
    int code = 1;
    while (phone::nowMs() < deadline) {
        pollfd p{fd, POLLIN, 0};
        if (poll(&p, 1, 100) <= 0)
            continue;
        char bytes[4096];
        auto n = recv(fd, bytes, sizeof(bytes), MSG_DONTWAIT);
        if (n <= 0)
            break;
        buffer.append(bytes, size_t(n));
        if (buffer.size() > 16384)
            break;
        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            auto line = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);
            try {
                auto e = phone::Json::parse(line, 16384);
                std::cout << e.dump() << '\n';
                if (e.at("id").str() == "diagnostic" && e.at("event").str() == "result") {
                    code = e.at("ok").flag() ? 0 : 1;
                    close(fd);
                    return code;
                }
            } catch (const std::exception &) {
                close(fd);
                return 1;
            }
        }
    }
    close(fd);
    return code;
}
