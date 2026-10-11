#include "fb_display.h"
#include "theme.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/input.h>
#ifdef KEY_END
#undef KEY_END
#endif
#ifdef KEY_PHONE
#undef KEY_PHONE
#endif
#include <iostream>
#include <cstring>
#include <glob.h>
#include <sys/stat.h>

FramebufferDisplayDriver::FramebufferDisplayDriver(const std::string& fbDevice,
                                                   const std::string& evDevice)
    : fbPath(fbDevice), evPath(evDevice) {}

FramebufferDisplayDriver::~FramebufferDisplayDriver() {
    close();
}

bool FramebufferDisplayDriver::init(int /*scale*/) {
    fbFd = ::open(fbPath.c_str(), O_RDWR);
    if (fbFd < 0) {
        // Fallback to /dev/fb1 if fb0 fails
        fbPath = "/dev/fb1";
        fbFd = ::open(fbPath.c_str(), O_RDWR);
        if (fbFd < 0) {
            std::cerr << "[FB] Cannot open framebuffer device (" << fbPath << ")" << std::endl;
            return false;
        }
    }

    if (ioctl(fbFd, FBIOGET_FSCREENINFO, &finfo) == -1) {
        std::cerr << "[FB] Reading fixed screen info failed" << std::endl;
        close();
        return false;
    }

    if (ioctl(fbFd, FBIOGET_VSCREENINFO, &vinfo) == -1) {
        std::cerr << "[FB] Reading variable screen info failed" << std::endl;
        close();
        return false;
    }

    screensize = finfo.line_length * vinfo.yres;
    if (screensize == 0) {
        screensize = vinfo.xres * vinfo.yres * (vinfo.bits_per_pixel / 8);
    }

    fbp = static_cast<uint8_t*>(mmap(nullptr, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fbFd, 0));
    if (fbp == MAP_FAILED) {
        std::cerr << "[FB] Failed to mmap framebuffer" << std::endl;
        close();
        return false;
    }

    std::cout << "[FB] Initialized " << fbPath << ": " << vinfo.xres << "x" << vinfo.yres
              << ", " << vinfo.bits_per_pixel << " bpp, line_length=" << finfo.line_length << std::endl;

    openInputDevices();
    return true;
}

void FramebufferDisplayDriver::openInputDevices() {
    glob_t globBuf;
    if (glob("/dev/input/event*", 0, nullptr, &globBuf) == 0) {
        for (size_t i = 0; i < globBuf.gl_pathc; i++) {
            int fd = ::open(globBuf.gl_pathv[i], O_RDONLY | O_NONBLOCK);
            if (fd >= 0) {
                inputFds.push_back(fd);
                std::cout << "[FB Input] Monitoring " << globBuf.gl_pathv[i] << std::endl;
            }
        }
        globfree(&globBuf);
    }

    // Interactive FIFO pipe for terminal / QEMU control
    const char* fifoPath = "/tmp/phone_input";
    ::unlink(fifoPath);
    ::mkfifo(fifoPath, 0666);
    fifoFd = ::open(fifoPath, O_RDWR | O_NONBLOCK);
    if (fifoFd >= 0) {
        std::cout << "[FB Input] Keypad FIFO ready at " << fifoPath << std::endl;
    }
}

void FramebufferDisplayDriver::flush(const uint32_t* buffer) {
    if (!fbp || !buffer) return;

    int w = std::min(static_cast<int>(vinfo.xres), Theme::SCREEN_WIDTH);
    int h = std::min(static_cast<int>(vinfo.yres), Theme::SCREEN_HEIGHT);

    if (vinfo.bits_per_pixel == 16) {
        // Convert ARGB8888 -> RGB565
        uint16_t* dst = reinterpret_cast<uint16_t*>(fbp);
        int stridePixels = finfo.line_length / 2;

        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                uint32_t pixel = buffer[y * Theme::SCREEN_WIDTH + x];
                uint16_t r = (pixel >> 19) & 0x1F;
                uint16_t g = (pixel >> 10) & 0x3F;
                uint16_t b = (pixel >> 3) & 0x1F;
                dst[y * stridePixels + x] = (r << 11) | (g << 5) | b;
            }
        }
    } else if (vinfo.bits_per_pixel == 32) {
        // Direct 32-bit copy
        int strideBytes = finfo.line_length;
        for (int y = 0; y < h; y++) {
            std::memcpy(fbp + y * strideBytes, buffer + y * Theme::SCREEN_WIDTH, w * 4);
        }
    }
}

static PhoneKey mapLinuxKey(uint16_t code) {
    switch (code) {
        case KEY_UP: return PhoneKey::NAV_UP;
        case KEY_DOWN: return PhoneKey::NAV_DOWN;
        case KEY_LEFT: return PhoneKey::NAV_LEFT;
        case KEY_RIGHT: return PhoneKey::NAV_RIGHT;
        case KEY_ENTER: case KEY_KPENTER: return PhoneKey::NAV_CENTER;

        case KEY_F1: case KEY_Q: return PhoneKey::SOFTKEY_LEFT;
        case KEY_F2: case KEY_ESC: case KEY_BACKSPACE: return PhoneKey::SOFTKEY_RIGHT;

        case 169 /* KEY_PHONE */: case KEY_C: return PhoneKey::KEY_CALL;
        case 247 /* KEY_HANGUP */: case KEY_E: case 107 /* KEY_END */: return PhoneKey::KEY_END;

        case KEY_0: case KEY_KP0: return PhoneKey::NUM_0;
        case KEY_1: case KEY_KP1: return PhoneKey::NUM_1;
        case KEY_2: case KEY_KP2: return PhoneKey::NUM_2;
        case KEY_3: case KEY_KP3: return PhoneKey::NUM_3;
        case KEY_4: case KEY_KP4: return PhoneKey::NUM_4;
        case KEY_5: case KEY_KP5: return PhoneKey::NUM_5;
        case KEY_6: case KEY_KP6: return PhoneKey::NUM_6;
        case KEY_7: case KEY_KP7: return PhoneKey::NUM_7;
        case KEY_8: case KEY_KP8: return PhoneKey::NUM_8;
        case KEY_9: case KEY_KP9: return PhoneKey::NUM_9;

        case KEY_KPASTERISK: return PhoneKey::KEY_STAR;
        case KEY_GRAVE: case KEY_SLASH: return PhoneKey::KEY_HASH;
        default: return PhoneKey::UNKNOWN;
    }
}

bool FramebufferDisplayDriver::pollEvents() {
    for (int fd : inputFds) {
        struct input_event ev{};
        while (::read(fd, &ev, sizeof(ev)) == sizeof(ev)) {
            if (ev.type == EV_KEY && keyCallback) {
                PhoneKey pk = mapLinuxKey(ev.code);
                if (pk != PhoneKey::UNKNOWN) {
                    bool isPressed = (ev.value != 0); // 1 = press, 2 = autorepeat
                    keyCallback(pk, isPressed);
                }
            }
        }
    }

    if (fifoFd >= 0 && keyCallback) {
        char buf[64];
        ssize_t n = ::read(fifoFd, buf, sizeof(buf) - 1);
        if (n > 0) {
            for (ssize_t i = 0; i < n; i++) {
                char ch = buf[i];
                PhoneKey pk = PhoneKey::NAV_CENTER;
                bool match = false;

                // Escape sequence \033[A (Up), \033[B (Down), \033[C (Right), \033[D (Left)
                if (ch == 0x1B && i + 2 < n && buf[i + 1] == '[') {
                    char dir = buf[i + 2];
                    if (dir == 'A') { pk = PhoneKey::NAV_UP; match = true; }
                    else if (dir == 'B') { pk = PhoneKey::NAV_DOWN; match = true; }
                    else if (dir == 'C') { pk = PhoneKey::NAV_RIGHT; match = true; }
                    else if (dir == 'D') { pk = PhoneKey::NAV_LEFT; match = true; }
                    if (match) {
                        i += 2;
                    }
                }

                if (!match) {
                    switch (ch) {
                        case 'u': case 'U': case 'w': case 'W': pk = PhoneKey::NAV_UP; match = true; break;
                        case 'd': case 'D': case 's': case 'S': pk = PhoneKey::NAV_DOWN; match = true; break;
                        case 'l': case 'L': case 'a': case 'A': pk = PhoneKey::NAV_LEFT; match = true; break;
                        case 'r': case 'R': case 'f': case 'F': pk = PhoneKey::NAV_RIGHT; match = true; break;
                        case '\n': case '\r': case ' ': pk = PhoneKey::NAV_CENTER; match = true; break;
                        case 'q': case 'Q': pk = PhoneKey::SOFTKEY_LEFT; match = true; break;
                        case 'b': case 'B': case 0x7F: case 0x08: pk = PhoneKey::SOFTKEY_RIGHT; match = true; break;
                        case '0': pk = PhoneKey::NUM_0; match = true; break;
                        case '1': pk = PhoneKey::NUM_1; match = true; break;
                        case '2': pk = PhoneKey::NUM_2; match = true; break;
                        case '3': pk = PhoneKey::NUM_3; match = true; break;
                        case '4': pk = PhoneKey::NUM_4; match = true; break;
                        case '5': pk = PhoneKey::NUM_5; match = true; break;
                        case '6': pk = PhoneKey::NUM_6; match = true; break;
                        case '7': pk = PhoneKey::NUM_7; match = true; break;
                        case '8': pk = PhoneKey::NUM_8; match = true; break;
                        case '9': pk = PhoneKey::NUM_9; match = true; break;
                        case '*': pk = PhoneKey::KEY_STAR; match = true; break;
                        case '#': pk = PhoneKey::KEY_HASH; match = true; break;
                        case 'c': case 'C': case 'g': case 'G': pk = PhoneKey::KEY_CALL; match = true; break;
                        case 'e': case 'E': case 'x': case 'X': pk = PhoneKey::KEY_END; match = true; break;
                        default: break;
                    }
                }

                if (match) {
                    keyCallback(pk, true);
                    keyCallback(pk, false);
                }
            }
        }
    }
    return true; // Keep running
}

void FramebufferDisplayDriver::close() {
    if (fifoFd >= 0) {
        ::close(fifoFd);
        fifoFd = -1;
    }
    ::unlink("/tmp/phone_input");

    for (int fd : inputFds) {
        if (fd >= 0) ::close(fd);
    }
    inputFds.clear();

    if (fbp && fbp != MAP_FAILED) {
        munmap(fbp, screensize);
        fbp = nullptr;
    }
    if (fbFd >= 0) {
        ::close(fbFd);
        fbFd = -1;
    }
}
