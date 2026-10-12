#pragma once
#include "display.h"
#include <linux/fb.h>
#include <string>
#include <vector>

class FramebufferDisplayDriver : public DisplayDriver {
  public:
    explicit FramebufferDisplayDriver(const std::string &fbDevice = "/dev/fb0",
                                      const std::string &evDevice = "/dev/input/event0");
    ~FramebufferDisplayDriver() override;

    bool init(int scale = 1) override;
    void flush(const uint32_t *buffer) override;
    bool pollEvents() override;
    void close() override;

  private:
    void openInputDevices();

    std::string fbPath;
    std::string evPath;
    int fbFd{-1};
    uint8_t *fbp{nullptr};
    size_t screensize{0};
    struct fb_var_screeninfo vinfo{};
    struct fb_fix_screeninfo finfo{};

    std::vector<int> inputFds;
    int fifoFd{-1};
    std::string fifoPath;
    bool fifoOwned = false;
    std::string fifoBuffer;
};
