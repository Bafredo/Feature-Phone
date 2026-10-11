#pragma once
#include <string>
#include <cstdint>

// Forward declaration of LVGL object
struct _lv_obj_t;
typedef struct _lv_obj_t lv_obj_t;

enum class KeyCode {
    NAV_UP,
    NAV_DOWN,
    NAV_LEFT,
    NAV_RIGHT,
    NAV_CENTER,     // OK / Select
    SOFTKEY_LEFT,   // Contextual (Options / Select)
    SOFTKEY_RIGHT,  // Back / Exit
    KEY_CALL,       // Green Call button
    KEY_END,        // Red End button
    NUM_0, NUM_1, NUM_2, NUM_3, NUM_4,
    NUM_5, NUM_6, NUM_7, NUM_8, NUM_9,
    KEY_STAR,
    KEY_HASH
};

class App {
public:
    virtual ~App() = default;

    virtual const char* getId() const = 0;
    virtual const char* getTitle() const = 0;
    virtual const char* getIcon() const = 0;

    // Lifecycle
    virtual void onLaunch(lv_obj_t* container) = 0;
    virtual void onClose() = 0;

    // Input event routing (returns true if event was consumed)
    virtual bool onKeyEvent(KeyCode key, bool isPressed) = 0;

    // Softkey label overrides while this app is in foreground
    virtual const char* getLeftSoftkeyLabel() const { return "Select"; }
    virtual const char* getRightSoftkeyLabel() const { return "Back"; }
};
