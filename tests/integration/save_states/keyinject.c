// keyinject.c — post a synthetic keyboard keyDown+keyUp to a specific PID.
// Usage: keyinject <pid> <virtual-keycode>   (macOS kVK_* codes, decimal)
// Build: cc -framework CoreGraphics -framework ApplicationServices -o keyinject keyinject.c
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: %s <pid> <vk-code>\n", argv[0]); return 2; }
    pid_t pid = (pid_t)atoi(argv[1]);
    UniCharCount n = 0;
    CGEventRef down = CGEventCreateKeyboardEvent(NULL, (CGKeyCode)atoi(argv[2]), true);
    CGEventPostToPid(pid, down);
    CFRelease(down);
    usleep(60000);
    CGEventRef up = CGEventCreateKeyboardEvent(NULL, (CGKeyCode)atoi(argv[2]), false);
    CGEventPostToPid(pid, up);
    CFRelease(up);
    (void)n;
    return 0;
}
