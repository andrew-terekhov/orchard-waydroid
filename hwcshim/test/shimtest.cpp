// Runs unprivileged on the phone with the image's own libraries and the shim preloaded.
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <link.h>
#define TASK "_ZN6vendor8waydroid4task4V1_016BpHwWaydroidTask"
#define SPLIT "_ZN24split_layer_names_helper16split_layer_nameERKNSt3__112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE"
struct Str { uint64_t cap, size; const char *data; };
struct Out { int type; int pad; Str f[3]; char guard[64]; };
static const char *s(const Str &x) { return x.cap & 1 ? x.data : (const char *)&x + 1; }
struct Msg { const char *name, *sig; const void **types; };
struct Iface { const char *name; int version, nreq; const Msg *req; int nev; const Msg *ev; };
static const void *none[8];
static const Msg reg_req[] = {{"bind", "usun", none}}, reg_ev[] = {{"global", "usu", none}, {"global_remove", "u", none}};
static const Iface reg_if{"wl_registry", 1, 1, reg_req, 2, reg_ev}, seat_if{"wl_seat", 1, 0, nullptr, 0, nullptr};
static int bad;
static void ok(const char *n, bool v) { printf("%s %s\n", v ? "PASS" : "FAIL", n); bad |= !v; }
static bool in_shim(void *p) { Dl_info i; return dladdr(p, &i) && strstr(i.dli_fname, "hwcshim"); }
static void *sym(void *h, const char *n) { void *p = dlsym(h, n); if (!p) { printf("no %s: %s\n", n, dlerror()); exit(1); } return p; }

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    void *hwc = dlopen("/vendor/lib64/hw/hwcomposer.waydroid.so", RTLD_NOW);
    if (!hwc) { printf("dlopen: %s\n", dlerror()); return 1; }
    void *task = dlopen("vendor.waydroid.task@1.0.so", RTLD_NOW), *hidl = dlopen("libhidlbase.so", RTLD_NOW), *utils = dlopen("libutils.so", RTLD_NOW);
    Dl_info i; dladdr(sym(hwc, SPLIT), &i);
    char *base = nullptr, *tbase = nullptr;
    dladdr(sym(hwc, "HMI"), &i); base = (char *)i.dli_fbase;
    dladdr(sym(task, TASK "14setFocusedTaskEj"), &i); tbase = (char *)i.dli_fbase;
    void *split = *(void **)(base + 0x71958);
    ok("hwcomposer calls the shim's split_layer_name", in_shim(split));
    ok("task library calls the shim's setFocusedTask / removeTask / removeAll",
       in_shim(*(void **)(tbase + 0x19488)) && in_shim(*(void **)(tbase + 0x19490)) && in_shim(*(void **)(tbase + 0x19498)));

    auto run = [&](const char *name) { Out o; memset(&o, 0x5a, sizeof o);
        char *d = strdup(name); Str in{strlen(d) + 1 | 1, strlen(d), d};
        ((Out(*)(const Str *))split)(&in);
        // Keep the callee's return slot: call again through a typed pointer that returns into o.
        o = ((Out(*)(const Str *))split)(&in);
        for (int k = 0; k < 3; k++) if (o.type > 2) break;
        printf("  %-62s type=%d %s | %s | %s\n", name, o.type, s(o.f[0]), s(o.f[1]), o.type == 1 ? s(o.f[2]) : "");
        return o; };
    run("SurfaceView[com.a.b/com.a.b.Main](BLAST)#7");
    Out w = run("TID:12#com.a.b/com.a.b.Main#33");
    Out v = run("SurfaceView[com.a.b/com.a.b.Main](BLAST)#7");
    ok("SurfaceView gets its window's task", v.type == w.type && !strcmp(s(v.f[0]), "com.a.b") && !strcmp(s(v.f[1]), "12"));
    Out x = run("SurfaceView[com.zzz/com.zzz.Main](BLAST)#9"), b = run("StatusBar#4");
    ok("unknown SurfaceView and other layers stay raw", x.type == b.type && b.type != w.type);

    run(""); Out k0 = run("InputMethod#87");
    ok("keyboard without an app stays raw", k0.type == b.type && !strcmp(s(k0.f[0]), "InputMethod"));
    run("TID:12#com.a.b/com.a.b.Main#33"); run("TID:14#com.c.d/com.c.d.Main#35"); run("StatusBar#4");
    Out k1 = run("InputMethod#87");
    ok("keyboard goes into the app below it", k1.type == w.type && !strcmp(s(k1.f[0]), "com.c.d") && !strcmp(s(k1.f[1]), "14") && !strcmp(s(k1.f[2]), "com.c.d.Main"));
    run("SurfaceView[com.a.b/com.a.b.Main](BLAST)#7"); Out k2 = run("InputMethod#87");
    ok("keyboard over a SurfaceView", k2.type == w.type && !strcmp(s(k2.f[1]), "12"));
    run(""); Out k3 = run("InputMethod#87"); ok("the next frame starts anew", k3.type == b.type);

    // A real proxy over a local binder that knows no transaction: every call runs to its end and fails politely.
    void *binder = calloc(1, 512); ((void (*)(void *))sym(hidl, "_ZN7android8hardware9BHwBinderC1Ev"))(binder);
    auto vbase = [](void *p) { return (char *)p + (*(ptrdiff_t **)p)[-3]; };
    auto inc = (void (*)(void *, void *))sym(utils, "_ZNK7android7RefBase9incStrongEPKv");
    auto count = (int (*)(void *))sym(utils, "_ZNK7android7RefBase14getStrongCountEv");
    inc(vbase(binder), binder);
    void *proxy = calloc(1, 512);
    ((void (*)(void *, void *))sym(task, TASK "C1ERKN7android2spINS4_8hardware7IBinderEEE"))(proxy, &binder);
    inc(vbase(proxy), proxy);
    ok("RefBase found in the proxy", count(vbase(proxy)) == 1);
    struct R { int e, c; Str t; bool checked; char g[32]; };
    auto dtor = (void (*)(void *))sym(hidl, "_ZN7android8hardware7details13return_statusD1Ev");
    auto call = [&](const char *n, uint32_t id) { alignas(16) char buf[256]; memset(buf, 0x77, sizeof buf);
        register void *x8 asm("x8") = buf; register void *x0 asm("x0") = proxy; register uint64_t x1 asm("x1") = id; void *f = sym(task, n);
        asm volatile("blr %3" : "+r"(x0), "+r"(x1), "+r"(x8) : "r"(f) : "x2","x3","x4","x5","x6","x7","x9","x10","x11","x12","x13","x14","x15","x16","x17","x30","memory","cc");
        bool good = !*(int *)buf && buf[39] != 0x78 && buf[40] == 0x77; dtor(buf); return good; };
    bool all = true; int most = 0;
    for (int k = 0; k < 2000; k++) most = count(vbase(proxy)) > most ? count(vbase(proxy)) : most, all &= call(k % 5 ? TASK "14setFocusedTaskEj" : TASK "10removeTaskEj", k);
    ok("2000 calls return success at once, 40 bytes written", all);
    for (int k = 0; k < 100 && count(vbase(proxy)) != 1; k++) usleep(20000);
    printf("  most references held: %d\n", most); ok("queued jobs hold references", most > 1);
    ok("all jobs done, references released", count(vbase(proxy)) == 1);
    // A deliberate protocol error on a connection of our own: bind a global that does not exist.
    if (void *d = ((void *(*)(const char *))sym(hwc, "wl_display_connect"))(nullptr)) {
        auto marshal = (void *(*)(void *, uint32_t, const void *, uint32_t, uint32_t, ...))sym(hwc, "wl_proxy_marshal_flags");
        void *reg = marshal(d, 1, &reg_if, 1, 0, nullptr);
        marshal(reg, 0, &seat_if, 1, 0, 9999u, "wl_seat", 1u, nullptr);
        ((int (*)(void *))sym(hwc, "wl_display_flush"))(d);
        auto dispatch = *(int (*)(void *, void *))sym(RTLD_DEFAULT, "wl_display_dispatch_queue");
        ok("dispatch goes through the shim", in_shim((void *)dispatch));
        int r = 0; for (int k = 0; k < 20 && r != -1; k++) r = dispatch(d, (char *)d + 0xf0);
        ok("protocol error reported", r == -1);
    } else ok("Wayland connection", false);
    puts(bad ? "FAILED" : "ALL PASS"); fflush(stdout); _exit(bad);
}
