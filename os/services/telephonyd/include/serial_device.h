#pragma once
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>

class ISerialDevice {
  public:
    virtual ~ISerialDevice() = default;
    virtual bool open() = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual ssize_t write(const std::string &data) = 0;
    virtual std::string readLine(int timeoutMs = 1000) = 0;
};

// Real POSIX UART driver (/dev/ttyAMA0 or USB-serial)
class UartDevice : public ISerialDevice {
  public:
    UartDevice(const std::string &portPath, int baudRate = 115200);
    ~UartDevice() override;

    bool open() override;
    void close() override;
    bool isOpen() const override {
        return fd >= 0;
    }
    ssize_t write(const std::string &data) override;
    std::string readLine(int timeoutMs = 1000) override;

  private:
    std::string portPath;
    int baudRate;
    int fd{-1};
    std::string rxBuffer;
};

// Mock modem device for host desktop simulation and automated testing
class MockModemDevice : public ISerialDevice {
  public:
    MockModemDevice();
    ~MockModemDevice() override = default;

    bool open() override;
    void close() override;
    bool isOpen() const override {
        return opened;
    }
    ssize_t write(const std::string &data) override;
    std::string readLine(int timeoutMs = 1000) override;

    // Simulation triggers
    void injectIncomingCall(const std::string &number);
    void injectIncomingSms(const std::string &sender, const std::string &message);
    void injectUssdResponse(const std::string &message);
    void injectStkPrompt(const std::string &title, const std::string &text, bool isPin = true);
    void simulateRemoteHangup();

  private:
    void handleCommand(const std::string &cmd);
    void queueLine(const std::string &line);

    bool opened{false};
    bool callActive = false, callRinging = false;
    std::string mockNumber = "+12345";
    std::string currentCmd;
    std::queue<std::string> responseQueue;
    std::mutex queueMutex;
    std::condition_variable queueCv;
};
