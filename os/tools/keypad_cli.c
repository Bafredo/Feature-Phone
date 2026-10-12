#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <signal.h>
#include <string.h>

static struct termios orig_termios;
static int fifo_fd = -1;

void restore_terminal(void) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
}

void sig_handler(int sig) {
    (void)sig;
    restore_terminal();
    if (fifo_fd >= 0) close(fifo_fd);
    printf("\r\nExited FeaturePhone keypad.\r\n");
    exit(0);
}

int main(void) {
    printf("==========================================================\r\n");
    printf("  FeaturePhone Interactive Keypad Controller (Active)\r\n");
    printf("  Controls:\r\n");
    printf("    Arrow Keys   : D-Pad (Up, Down, Left, Right)\r\n");
    printf("    Enter / Space: Center / OK button\r\n");
    printf("    q            : Left Softkey (Select / Options)\r\n");
    printf("    b / Backsp   : Right Softkey (Back / Delete)\r\n");
    printf("    0 - 9, *, #  : Numeric Keypad (T9 composer / dialer)\r\n");
    printf("    c / e        : Call / End buttons\r\n");
    printf("    Ctrl + C     : Exit keypad controller\r\n");
    printf("==========================================================\r\n");

    const char *runtime=getenv("FEATUREPHONE_RUNTIME_DIR");
    char path[256];snprintf(path,sizeof(path),"%s/phone_input",runtime?runtime:"/run");
    fifo_fd = open(path, O_WRONLY | O_NONBLOCK);
    if (fifo_fd < 0) {
        perror("Cannot open phone input FIFO");
        return 1;
    }

    tcgetattr(STDIN_FILENO, &orig_termios);
    atexit(restore_terminal);
    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);

    struct termios raw = orig_termios;
    cfmakeraw(&raw);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);

    char buf[64];
    while (1) {
        ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
        if (n <= 0) break;

        if (buf[0] == 0x03) {
            break;
        }

        ssize_t written = write(fifo_fd, buf, n);
        (void)written;
    }

    restore_terminal();
    if (fifo_fd >= 0) close(fifo_fd);
    printf("\r\nExited FeaturePhone keypad.\r\n");
    return 0;
}
