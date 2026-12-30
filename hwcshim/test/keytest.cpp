// keytest 92|93: presses Overview or Home on the compositor of WAYLAND_DISPLAY, with the shim's own code.
#include "../shim.cpp"
int main(int argc, char **argv) {
    bool ok = argc > 1 && keys::press(atoi(argv[1]));
    printf("%s key press\n", ok ? "PASS" : "FAIL"); fflush(stdout); _exit(!ok);
}
