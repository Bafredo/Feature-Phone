#include "x11_display.h"
#include "theme.h"
#include <iostream>
#include <cstring>

X11DisplayDriver::X11DisplayDriver() = default;

X11DisplayDriver::~X11DisplayDriver() {
    close();
}

bool X11DisplayDriver::init(int scale) {
    scaleFactor = scale;
    windowWidth = Theme::SCREEN_WIDTH * scaleFactor;
    windowHeight = Theme::SCREEN_HEIGHT * scaleFactor;

    display = XOpenDisplay(nullptr);
    if (!display) {
        std::cerr << "[X11] Failed to open X display!" << std::endl;
        return false;
    }

    int screen = DefaultScreen(display);
    window = XCreateSimpleWindow(
        display, RootWindow(display, screen),
        100, 100, windowWidth, windowHeight, 1,
        BlackPixel(display, screen), BlackPixel(display, screen)
    );

    // Set title and window manager properties
    XStoreName(display, window, "FeaturePhone Simulator (240x320) - Pure Black Edition");
    wmDeleteMessage = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &wmDeleteMessage, 1);

    // Select input events (Key press/release, structure/close)
    XSelectInput(display, window, ExposureMask | KeyPressMask | KeyReleaseMask | StructureNotifyMask);
    XMapWindow(display, window);

    gc = XCreateGC(display, window, 0, nullptr);

    // Allocate scaled buffer
    scaledBuffer.resize(windowWidth * windowHeight, 0);

    // Create XImage for fast blitting
    Visual* visual = DefaultVisual(display, screen);
    ximage = XCreateImage(
        display, visual, 24, ZPixmap, 0,
        reinterpret_cast<char*>(scaledBuffer.data()),
        windowWidth, windowHeight, 32, 0
    );

    if (!ximage) {
        std::cerr << "[X11] Failed to create XImage!" << std::endl;
        return false;
    }

    std::cout << "[X11] Initialized 240x320 simulator window (Scaled " << scaleFactor
              << "x: " << windowWidth << "x" << windowHeight << ")" << std::endl;
    return true;
}

void X11DisplayDriver::flush(const uint32_t* buffer) {
    if (!display || !window || !ximage) return;

    // Integer upscale from 240x320 to windowWidth x windowHeight
    for (int y = 0; y < Theme::SCREEN_HEIGHT; y++) {
        const uint32_t* srcRow = &buffer[y * Theme::SCREEN_WIDTH];
        for (int sy = 0; sy < scaleFactor; sy++) {
            uint32_t* dstRow = &scaledBuffer[(y * scaleFactor + sy) * windowWidth];
            for (int x = 0; x < Theme::SCREEN_WIDTH; x++) {
                uint32_t px = srcRow[x];
                for (int sx = 0; sx < scaleFactor; sx++) {
                    dstRow[x * scaleFactor + sx] = px;
                }
            }
        }
    }

    XPutImage(display, window, gc, ximage, 0, 0, 0, 0, windowWidth, windowHeight);
    XFlush(display);
}

PhoneKey X11DisplayDriver::mapKeySym(KeySym sym) {
    switch (sym) {
        // D-Pad / Navigation
        case XK_Up:        return PhoneKey::NAV_UP;
        case XK_Down:      return PhoneKey::NAV_DOWN;
        case XK_Left:      return PhoneKey::NAV_LEFT;
        case XK_Right:     return PhoneKey::NAV_RIGHT;
        case XK_Return:
        case XK_KP_Enter:
        case XK_space:     return PhoneKey::NAV_CENTER;

        // Softkeys
        case XK_F1:
        case XK_q:         return PhoneKey::SOFTKEY_LEFT;
        case XK_F2:
        case XK_BackSpace:
        case XK_Escape:    return PhoneKey::SOFTKEY_RIGHT;

        // Call / End buttons
        case XK_c:
        case XK_C:         return PhoneKey::KEY_CALL;
        case XK_e:
        case XK_E:         return PhoneKey::KEY_END;

        // Numeric Keypad
        case XK_0: case XK_KP_0: return PhoneKey::NUM_0;
        case XK_1: case XK_KP_1: return PhoneKey::NUM_1;
        case XK_2: case XK_KP_2: return PhoneKey::NUM_2;
        case XK_3: case XK_KP_3: return PhoneKey::NUM_3;
        case XK_4: case XK_KP_4: return PhoneKey::NUM_4;
        case XK_5: case XK_KP_5: return PhoneKey::NUM_5;
        case XK_6: case XK_KP_6: return PhoneKey::NUM_6;
        case XK_7: case XK_KP_7: return PhoneKey::NUM_7;
        case XK_8: case XK_KP_8: return PhoneKey::NUM_8;
        case XK_9: case XK_KP_9: return PhoneKey::NUM_9;
        case XK_asterisk: case XK_KP_Multiply: return PhoneKey::KEY_STAR;
        case XK_numbersign: return PhoneKey::KEY_HASH;

        default:           return PhoneKey::UNKNOWN;
    }
}

bool X11DisplayDriver::pollEvents() {
    if (!display) return false;

    while (XPending(display)) {
        XEvent ev;
        XNextEvent(display, &ev);

        if (ev.type == ClientMessage) {
            if (static_cast<Atom>(ev.xclient.data.l[0]) == wmDeleteMessage) {
                return false; // Close requested
            }
        } else if (ev.type == KeyPress || ev.type == KeyRelease) {
            KeySym sym = XLookupKeysym(&ev.xkey, 0);
            PhoneKey pk = mapKeySym(sym);
            if (pk != PhoneKey::UNKNOWN && keyCallback) {
                keyCallback(pk, ev.type == KeyPress);
            }
        }
    }
    return true;
}

void X11DisplayDriver::close() {
    if (ximage) {
        ximage->data = nullptr; // Prevent XDestroyImage from freeing scaledBuffer
        XDestroyImage(ximage);
        ximage = nullptr;
    }
    if (gc && display) {
        XFreeGC(display, gc);
        gc = 0;
    }
    if (window && display) {
        XDestroyWindow(display, window);
        window = 0;
    }
    if (display) {
        XCloseDisplay(display);
        display = nullptr;
    }
}
