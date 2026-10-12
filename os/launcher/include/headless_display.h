#pragma once
#include "display.h"
class HeadlessDisplayDriver : public DisplayDriver {
  public:
    bool init(int = 1) override {
        return true;
    }
    void flush(const uint32_t *) override {}
    bool pollEvents() override {
        return true;
    }
    void close() override {}
};
