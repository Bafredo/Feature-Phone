#pragma once
#include <cstdint>
#include <functional>
#include "app.h"

class DisplayDriver {
public:
    virtual ~DisplayDriver() = default;

    virtual bool init(int scale = 2) = 0;
    virtual void flush(const uint32_t* buffer) = 0;
    virtual bool pollEvents() = 0; // Returns false when window close requested
    virtual void close() = 0;

    void setKeyCallback(std::function<void(PhoneKey key, bool isPressed)> cb) {
        keyCallback = cb;
    }

protected:
    std::function<void(PhoneKey key, bool isPressed)> keyCallback;
};
