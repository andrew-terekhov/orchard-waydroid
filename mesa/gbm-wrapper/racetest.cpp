// racetest LIBRARY ROUNDS: four threads ask for buffers of new formats at once, in a fresh process each round.
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include <atomic>
#include "gbm_mesa_wrapper.h"
constexpr uint32_t f(const char (&c)[5]) { return c[0] | c[1] << 8 | c[2] << 16 | (uint32_t)c[3] << 24; }
static const uint32_t formats[] = {f("AB24"), f("XB24"), f("AR24"), f("XR24"), f("RG16"), f("AB30"), f("AB4H"), f("R8  "), f("GR88"), f("XR30"), f("XB30"), f("AR30")};
static gbm_ops *ops;
static gbm_device *dev;
static std::atomic<int> go;
static std::atomic<int> made;
static void *run(void *arg) {
    go++;
    while (go < 4) {}
    for (size_t i = 0; i < sizeof formats / 4; i++) {
        alloc_args a = {.gbm = dev, .width = 64, .height = 64, .drm_format = formats[(i + (size_t)arg * 3) % (sizeof formats / 4)], .force_linear = true};
        if (!ops->alloc(&a)) { made++; close(a.out_fd); }
    }
    return nullptr;
}
int main(int, char **v) {
    int crashed = 0, rounds = atoi(v[2]), least = 1000;
    for (int r = 0; r < rounds; r++) {
        fflush(stdout);
        if (!fork()) {
            void *h = dlopen(v[1], RTLD_NOW);
            if (!h) { printf("%s\n", dlerror()); _exit(200); }
            ops = ((gbm_ops * (*)()) dlsym(h, "get_gbm_ops"))();
            dev = ops->dev_create(open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC));
            if (!dev) _exit(201);
            pthread_t t[4];
            for (size_t i = 0; i < 4; i++) pthread_create(&t[i], nullptr, run, (void *)i);
            for (auto &x : t) pthread_join(x, nullptr);
            _exit(made);
        }
        int s;
        wait(&s);
        if (WIFSIGNALED(s)) crashed++;
        else if (WEXITSTATUS(s) >= 200) { printf("setup failed %d\n", WEXITSTATUS(s)); return 1; }
        else if (WEXITSTATUS(s) < least) least = WEXITSTATUS(s);
    }
    printf("%d of %d rounds crashed; fewest buffers in a round: %d of %zu\n", crashed, rounds, least, 4 * sizeof formats / 4);
    return !!crashed;
}
