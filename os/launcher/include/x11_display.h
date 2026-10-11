#pragma once
#include "display.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <vector>

class X11DisplayDriver : public DisplayDriver {
public:
    X11DisplayDriver();
    ~X11DisplayDriver() override;

    bool init(int scale = 2) override;
    void flush(const uint32_t* buffer) override;
    bool pollEvents() override;
    void close() override;

private:
    PhoneKey mapKeySym(KeySym sym);

    Display* display{nullptr};
    Window window{0};
    GC gc{0};
    XImage* ximage{nullptr};
    Atom wmDeleteMessage{0};

    int scaleFactor{2};
    int windowWidth{480};
    int windowHeight{640};
    std::vector<uint32_t> scaledBuffer;
};
