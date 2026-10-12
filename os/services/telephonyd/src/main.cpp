#include "at_channel.h"
#include "ipc_server.h"
#include "serial_device.h"
#include "telephony_engine.h"
#include <chrono>
#include <csignal>
#include <iostream>
#include <memory>
#include <thread>

static std::atomic<bool> g_shutdownRequested{false};

void signalHandler(int /*signum*/) {
    g_shutdownRequested = true;
}

int main(int argc, char *argv[]) {
    std::string devicePath = "/dev/ttyAMA0";
    int baudRate = 115200;
    std::string socketPath = phone::socketPath("telephonyd");
    bool useMock = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--mock") {
            useMock = true;
        } else if (arg == "--device" && i + 1 < argc) {
            devicePath = argv[++i];
        } else if (arg == "--baud" && i + 1 < argc) {
            baudRate = std::atoi(argv[++i]);
        } else if (arg == "--socket" && i + 1 < argc) {
            socketPath = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            std::cout
                << "Usage: telephonyd [options]\n"
                << "Options:\n"
                << "  --mock               Use internal simulated SIM800C modem\n"
                << "  --device <path>      Serial device path (default: /dev/ttyAMA0)\n"
                << "  --baud <rate>        Baud rate (default: 115200)\n"
                << "  --socket <path>      UNIX domain socket (default: /run/telephonyd.sock)\n";
            return 0;
        }
    }

    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    std::cout << "========================================================\n"
              << "  telephonyd: SIM800C Telephony & STK Daemon\n"
              << "========================================================\n";

    std::shared_ptr<ISerialDevice> serial;
    std::shared_ptr<MockModemDevice> mockModem;

    if (useMock) {
        mockModem = std::make_shared<MockModemDevice>();
        serial = mockModem;
        std::cout << "[telephonyd] Running with MOCK SIM800C modem\n";
    } else {
        serial = std::make_shared<UartDevice>(devicePath, baudRate);
        std::cout << "[telephonyd] Using real serial device: " << devicePath << " (" << baudRate
                  << ")\n";
    }

    auto atChannel = std::make_shared<AtChannel>(serial);
    auto ipcServer = std::make_shared<IpcServer>(socketPath);
    auto engine = std::make_shared<TelephonyEngine>(atChannel, ipcServer, useMock);

    if (!engine->init()) {
        std::cerr << "[telephonyd] Initialization failed.\n";
        return 1;
    }

    if (!engine->start()) {
        std::cerr << "IPC startup failed\n";
        return 1;
    }
    std::cout << "[telephonyd] Daemon operational. Press Ctrl+C to terminate.\n";

    while (!g_shutdownRequested) {
        if (!atChannel->healthy()) {
            engine->stop();
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }

    std::cout << "\n[telephonyd] Shutting down gracefully...\n";
    engine->stop();
    std::cout << "[telephonyd] Shutdown complete.\n";

    return 0;
}
