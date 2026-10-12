#include "serial_device.h"
#include "../../../common/sms_codec.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

// --- Real UART Implementation ---

UartDevice::UartDevice(const std::string &portPath, int baudRate)
    : portPath(portPath), baudRate(baudRate) {}

UartDevice::~UartDevice() {
    close();
}

static speed_t getBaudConstant(int baud) {
    switch (baud) {
    case 9600:
        return B9600;
    case 19200:
        return B19200;
    case 38400:
        return B38400;
    case 57600:
        return B57600;
    case 115200:
        return B115200;
    default:
        return B115200;
    }
}

bool UartDevice::open() {
    close();
    fd = ::open(portPath.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        std::cerr << "[UART] Failed to open " << portPath << std::endl;
        return false;
    }

    struct termios tty{};
    if (tcgetattr(fd, &tty) != 0) {
        std::cerr << "[UART] tcgetattr error" << std::endl;
        close();
        return false;
    }

    speed_t speed = getBaudConstant(baudRate);
    cfsetospeed(&tty, speed);
    cfsetispeed(&tty, speed);

    // 8N1 raw mode
    tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8;
    tty.c_cflag |= (CLOCAL | CREAD);
    tty.c_cflag &= ~(PARENB | PARODD);
    tty.c_cflag &= ~CSTOPB;
    tty.c_cflag &= ~CRTSCTS; // No hardware flow control

    tty.c_iflag &=
        ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON | IXOFF | IXANY);
    tty.c_oflag &= ~OPOST;
    tty.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);

    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 1; // 100ms timeout

    tcflush(fd, TCIFLUSH);
    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        std::cerr << "[UART] tcsetattr error" << std::endl;
        close();
        return false;
    }

    rxBuffer.clear();
    std::cout << "[UART] Opened " << portPath << " at " << baudRate << " baud" << std::endl;
    return true;
}

void UartDevice::close() {
    if (fd >= 0) {
        ::close(fd);
        fd = -1;
    }
}

ssize_t UartDevice::write(const std::string &data) {
    if (fd < 0)
        return -1;
    size_t offset = 0;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (offset < data.size()) {
        auto n = ::write(fd, data.data() + offset, data.size() - offset);
        if (n > 0) {
            offset += size_t(n);
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) &&
            std::chrono::steady_clock::now() < deadline) {
            pollfd p{fd, POLLOUT, 0};
            ::poll(&p, 1, 20);
            continue;
        }
        return -1;
    }
    return static_cast<ssize_t>(offset);
}

std::string UartDevice::readLine(int timeoutMs) {
    if (fd < 0)
        return "";

    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);

    while (std::chrono::steady_clock::now() < deadline) {
        // SMS prompt has no trailing newline on real SIM800 firmware.
        if (!rxBuffer.empty() && rxBuffer[0] == '>') {
            rxBuffer.erase(0, rxBuffer.size() > 1 && rxBuffer[1] == ' ' ? 2 : 1);
            return ">";
        }
        if (rxBuffer.size() > 16384) {
            rxBuffer.clear();
            return "ERROR";
        }
        // Check if existing buffer contains newline
        size_t pos = rxBuffer.find_first_of("\r\n");
        if (pos != std::string::npos) {
            std::string line = rxBuffer.substr(0, pos);
            // Consume CR/LF sequence
            while (pos < rxBuffer.size() && (rxBuffer[pos] == '\r' || rxBuffer[pos] == '\n')) {
                pos++;
            }
            rxBuffer.erase(0, pos);
            if (!line.empty())
                return line;
        }

        // Wait with select
        fd_set readFds;
        FD_ZERO(&readFds);
        FD_SET(fd, &readFds);

        struct timeval tv{};
        tv.tv_sec = 0;
        tv.tv_usec = 20000; // 20ms poll

        int ret = select(fd + 1, &readFds, nullptr, nullptr, &tv);
        if (ret > 0 && FD_ISSET(fd, &readFds)) {
            char chunk[256];
            ssize_t bytesRead = ::read(fd, chunk, sizeof(chunk));
            if (bytesRead > 0) {
                rxBuffer.append(chunk, bytesRead);
            }
        }
    }

    return "";
}

// --- Mock Modem Implementation ---

MockModemDevice::MockModemDevice() = default;

bool MockModemDevice::open() {
    opened = true;
    std::cout << "[MockModem] Virtual SIM800C modem initialized." << std::endl;
    return true;
}

void MockModemDevice::close() {
    opened = false;
}

void MockModemDevice::queueLine(const std::string &line) {
    std::lock_guard<std::mutex> lock(queueMutex);
    responseQueue.push(line);
    queueCv.notify_one();
}

ssize_t MockModemDevice::write(const std::string &data) {
    if (!opened)
        return -1;

    for (char c : data) {
        if (c == '\x1a') {
            currentCmd.clear();
            queueLine("+CMGS: 42");
            queueLine("OK");
        } else if (c == '\r' || c == '\n') {
            if (!currentCmd.empty()) {
                handleCommand(currentCmd);
                currentCmd.clear();
            }
        } else {
            currentCmd.push_back(c);
        }
    }
    return data.length();
}

std::string MockModemDevice::readLine(int timeoutMs) {
    std::unique_lock<std::mutex> lock(queueMutex);
    if (queueCv.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                         [&] { return !responseQueue.empty(); })) {
        std::string line = responseQueue.front();
        responseQueue.pop();
        return line;
    }
    return "";
}

void MockModemDevice::handleCommand(const std::string &cmd) {
    // Basic AT Commands simulation
    if (cmd == "AT") {
        queueLine("OK");
    } else if (cmd == "ATE0" || cmd == "ATE1") {
        queueLine("OK");
    } else if (cmd == "AT+CPIN?") {
        queueLine("+CPIN: READY");
        queueLine("OK");
    } else if (cmd == "AT+CSQ") {
        queueLine("+CSQ: 21,0"); // CSQ 21 = ~4 bars
        queueLine("OK");
    } else if (cmd == "AT+CREG?") {
        queueLine("+CREG: 0,1"); // Registered, home network
        queueLine("OK");
    } else if (cmd == "AT+COPS?") {
        queueLine("+COPS: 0,0,\"Safaricom\"");
        queueLine("OK");
    } else if (cmd.rfind("ATD", 0) == 0) {
        // Explicit simulated connection, observable via CLCC.
        callRinging = false;
        mockNumber = cmd.substr(3, cmd.size() - 4);
        callActive = true;
        queueLine("OK");
    } else if (cmd == "AT+CLCC") {
        if (callActive || callRinging)
            queueLine("+CLCC: 1,0," + std::string(callRinging ? "4" : "0") + ",0,0,\"" +
                      mockNumber + "\",145");
        queueLine("OK");
    } else if (cmd == "AT+CMGL=\"REC UNREAD\"") {
        queueLine("OK");
    } else if (cmd == "ATA") {
        callRinging = false;
        callActive = true;
        queueLine("OK");
    } else if (cmd == "ATH") {
        callRinging = false;
        callActive = false;
        queueLine("OK");
    } else if (cmd == "AT+CMGF=0" || cmd == "AT+CMGF=1") {
        // SMS Text mode
        queueLine("OK");
    } else if (cmd.rfind("AT+CMGS=", 0) == 0) {
        // Send SMS
        queueLine("> ");

    } else if (cmd.rfind("AT+CUSD=1,", 0) == 0) {
        // USSD query
        queueLine("OK");
        // Emulate typical carrier balance response
        queueLine("+CUSD: 1,\"Airtime balance: KES 250.00. Valid until 18-Nov-2026. 1: Buy Data, "
                  "2: M-Pesa Menu\",15");
    } else if (cmd == "AT+STKPCIS=?") {
        queueLine("+STKPCIS: (0-1)");
        queueLine("OK");
    } else if (cmd == "AT+STKMENU?") {
        queueLine("+STKMENU: 1,1,4163636F756E74");
        queueLine("OK");
    } else if (cmd == "AT+STKPCIS=1") {
        // Enable SIM Toolkit
        queueLine("OK");
    } else if (cmd.rfind("AT+STKTRS=", 0) == 0) {
        // STK Terminal Response
        queueLine("OK");
    } else {
        queueLine("OK");
    }
}

void MockModemDevice::injectIncomingCall(const std::string &number) {
    mockNumber = number;
    callRinging = true;
    queueLine("RING");
    queueLine("+CLIP: \"" + number + "\",145,\"\",0,\"\",0");
}

void MockModemDevice::simulateRemoteHangup() {
    queueLine("NO CARRIER");
}

void MockModemDevice::injectIncomingSms(const std::string & /*sender*/,
                                        const std::string & /*message*/) {
    queueLine("+CMTI: \"SM\",1");
}

void MockModemDevice::injectUssdResponse(const std::string &message) {
    queueLine("+CUSD: 1,\"" + message + "\",15");
}

void MockModemDevice::injectStkPrompt(const std::string &title, const std::string &text,
                                      bool isPin) {
    std::vector<uint8_t> bytes{4};
    for (unsigned char c : text)
        bytes.push_back(c);
    queueLine("+STKPCI: 0," + std::string(isPin ? "GET INPUT,04," : "DISPLAY TEXT,00,") +
              phone::sms::hex(bytes) + (isPin ? ",4,6" : ""));
    (void)title;
}
