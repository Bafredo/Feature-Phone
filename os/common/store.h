#pragma once
#include "runtime.h"
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <sys/file.h>
#include <sys/stat.h>

namespace phone {
// One bounded, versioned JSON document per collection. Updates take a process
// lock and commit via fsync + atomic rename + directory fsync. No dependency on
// a host-only SQLite installation; the same format is used on ARM and desktop.
class Store {
    std::string root;
    int lockFd = -1;
    std::map<std::string, std::string> failures;
    std::mutex mutex;
    struct Guard {
        int fd;
        explicit Guard(int f) : fd(f) {
            if (f < 0 || flock(f, LOCK_EX) < 0)
                throw std::runtime_error("data lock unavailable");
        }
        ~Guard() {
            flock(fd, LOCK_UN);
        }
    };
    std::string path(const std::string &key) const {
        if (key.empty() ||
            key.find_first_not_of("abcdefghijklmnopqrstuvwxyz_-0123456789") != std::string::npos)
            throw std::runtime_error("invalid collection");
        return root + "/" + key + ".json";
    }
    Json load(const std::string &key, const Json &fallback) {
        if (std::filesystem::exists(root + "/RESTORE_IN_PROGRESS"))
            throw std::runtime_error(
                "Data restore incomplete; complete recovery before starting services");
        std::string file = path(key);
        struct stat st{};
        if (::stat(file.c_str(), &st) < 0) {
            if (errno == ENOENT)
                return fallback;
            throw std::runtime_error("data unavailable");
        }
        if (st.st_size > 1024 * 1024)
            throw std::runtime_error("collection too large");
        std::ifstream in(file);
        if (!in)
            throw std::runtime_error("cannot read data");
        std::string text((std::istreambuf_iterator<char>(in)), {});
        auto doc = Json::parse(text, 1024 * 1024);
        if (doc.at("schema").integer() != 1 || doc.at("data").type == Json::Null)
            throw std::runtime_error("unsupported data schema");
        if (doc.at("data").type != fallback.type)
            throw std::runtime_error("invalid collection type");
        return doc.at("data");
    }
    void save(const std::string &key, const Json &data) {
        auto doc = Json::obj();
        doc["schema"] = 1;
        doc["data"] = data;
        auto bytes = doc.dump() + "\n";
        if (bytes.size() > 1024 * 1024)
            throw std::runtime_error("collection full");
        auto target = path(key);
        auto tmp = target + ".tmp";
        int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (fd < 0)
            throw std::runtime_error("cannot save: storage unavailable or full");
        size_t offset = 0;
        bool ok = true;
        while (offset < bytes.size()) {
            auto n = ::write(fd, bytes.data() + offset, bytes.size() - offset);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0) {
                ok = false;
                break;
            }
            offset += size_t(n);
        }
        if (ok)
            ok = ::fsync(fd) == 0;
        ::close(fd);
        if (!ok || ::rename(tmp.c_str(), target.c_str()) < 0) {
            ::unlink(tmp.c_str());
            throw std::runtime_error("cannot commit data");
        }
        int dir = ::open(root.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (dir < 0)
            throw std::runtime_error("cannot sync data directory");
        ok = ::fsync(dir) == 0;
        ::close(dir);
        if (!ok)
            throw std::runtime_error("data durability unconfirmed");
    }

  public:
    std::string error;
    explicit Store(std::string dir = dataPath()) : root(std::move(dir)) {
        try {
            std::filesystem::create_directories(root);
            ::chmod(root.c_str(), 0700);
            lockFd =
                ::open((root + "/.lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
            if (lockFd < 0)
                throw std::runtime_error("data directory is not writable");
        } catch (const std::exception &e) {
            error = e.what();
        }
    }
    ~Store() {
        if (lockFd >= 0)
            ::close(lockFd);
    }
    Json read(const std::string &key, Json fallback = Json::list()) {
        std::lock_guard<std::mutex> lock(mutex);
        try {
            Guard g(lockFd);
            auto result = load(key, fallback);
            error.clear();
            failures.erase(key);
            return result;
        } catch (const std::exception &e) {
            error = e.what();
            failures[key] = error;
            return fallback;
        }
    }
    bool update(const std::string &key, const std::function<void(Json &)> &fn,
                Json fallback = Json::list()) {
        std::lock_guard<std::mutex> lock(mutex);
        try {
            Guard g(lockFd);
            auto data = load(key, fallback);
            fn(data);
            save(key, data);
            error.clear();
            failures.erase(key);
            return true;
        } catch (const std::exception &e) {
            error = e.what();
            failures[key] = error;
            return false;
        }
    }
    std::string health() {
        std::lock_guard<std::mutex> lock(mutex);
        return failures.empty() ? "" : failures.begin()->first + ": " + failures.begin()->second;
    }
    bool write(const std::string &key, const Json &data) {
        return update(key, [&](Json &current) { current = data; }, data);
    }
};
} // namespace phone
