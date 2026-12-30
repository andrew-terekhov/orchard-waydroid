// The window-size part of the shim, with the image's real hwcomposer and hwc2on1 libraries but a made-up HWC1 device,
// window and Wayland connection (nobody on the other end). Runs under qemu-user on a PC too.
#include <dlfcn.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
struct Iface; struct Msg { const char *name, *sig; const Iface **types; };
struct Iface { const char *name; int version, nreq; const Msg *req; int nev; const Msg *ev; };
static const Iface *none[8];
static const Msg reg_req[] = {{"bind", "usun", none}}, reg_ev[] = {{"global", "usu", none}, {"global_remove", "u", none}};
static const Msg top_req[] = {{"destroy", "", none}, {"set_parent", "?o", none}, {"set_title", "s", none}, {"set_app_id", "s", none}};
static const Msg top_ev[] = {{"configure", "iia", none}, {"close", "", none}, {"configure_bounds", "4ii", none}, {"wm_capabilities", "5a", none}};
static const Msg srf_req[] = {{"destroy", "", none}, {"get_toplevel", "n", none}, {"get_popup", "n?oo", none}, {"set_window_geometry", "iiii", none}};
static const Msg vp_req[] = {{"destroy", "", none}, {"set_source", "ffff", none}, {"set_destination", "ii", none}};
static const Iface reg_if{"wl_registry", 1, 1, reg_req, 2, reg_ev}, top_if{"xdg_toplevel", 3, 4, top_req, 4, top_ev},
    srf_if{"xdg_surface", 3, 4, srf_req, 0, nullptr}, vp_if{"wp_viewport", 1, 3, vp_req, 0, nullptr};
static int bad, hotplugs, sockets[2]; static uint64_t hot_id; static int hot_state; static void *hot_data;
static void ok(const char *n, bool v) { printf("%s %s\n", v ? "PASS" : "FAIL", n); bad |= !v; }
static void *sym(void *h, const char *n) { void *p = dlsym(h, n); if (!p) { printf("no %s: %s\n", n, dlerror()); _exit(1); } return p; }
template <class T> static T &at(void *p, size_t o) { return *(T *)((char *)p + o); }

static char disp[0x800] __attribute__((aligned(16)));
static int query(void *, int, int *v) { *v = 0; return 0; }
static int configs(void *, int d, uint32_t *c, size_t *n) { if (d) return -22; c[0] = 0; *n = 1; return 0; }
static int attributes(void *, int, uint32_t, const uint32_t *a, int32_t *v) {
    for (int i = 0; a[i]; i++) switch (a[i]) {
        case 1: v[i] = 16666666; break;                         // vsync
        case 2: v[i] = 2 * at<int>(disp, 0x2b0); break;
        case 3: v[i] = 2 * at<int>(disp, 0x2b4); break;
        case 4: case 5: v[i] = 320000; break;
        case 6: v[i] = 0; break;
        default: return -22;
    }
    return 0;
}
static int zero() { return 0; }
static void on_hotplug(void *data, uint64_t id, int32_t state) { hotplugs++; hot_data = data; hot_id = id; hot_state = state; }

// Stands in for the device's get_buffer_metadata, which hwcomposer calls right before it looks the buffer up.
struct Meta { int w, h, stride, format; };
static int cached_width;
static Meta metadata(char *d, void *) {
    auto &m = *(std::unordered_map<void *, char *> *)(d + 0x350);
    cached_width = m.empty() ? 0 : at<int>(m.begin()->second, 0x10);
    return {1, 1, 1, 1};  // never what is cached: hwcomposer drops the entry and asks for a new buffer
}
struct NoBuffer { void *p; ~NoBuffer() {} };  // returned like the unique_ptr of create_buffer
static NoBuffer no_buffer(char *, void *, void *) { return {nullptr}; }

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    void *hwc = dlopen("/vendor/lib64/hw/hwcomposer.waydroid.so", RTLD_NOW), *ad = dlopen("libhwc2on1adapter.so", RTLD_NOW);
    if (!hwc || !ad) { printf("dlopen: %s\n", dlerror()); return 1; }
    auto marshal = (void *(*)(void *, uint32_t, const void *, uint32_t, uint32_t, ...))sym(RTLD_DEFAULT, "wl_proxy_marshal_flags");
    auto listen = (int (*)(void *, void *, void *))sym(RTLD_DEFAULT, "wl_proxy_add_listener");
    Dl_info i; dladdr((void *)listen, &i); ok("shim is first", strstr(i.dli_fname, "hwcshim"));
    dladdr(sym(hwc, "HMI"), &i); char *base = (char *)i.dli_fbase;
    ok("hwcomposer calls the shim's add_listener", *(void **)(base + 0x71460) == (void *)listen);

    // The adapter over a device that answers with the fake hwcomposer display's size.
    void **dev = (void **)calloc(1, 0x200);
    at<uint32_t>(dev, 0) = 'HWDT'; at<uint32_t>(dev, 4) = 0x01050001;
    for (int o = 0x78; o <= 0xd0; o += 8) at<void *>(dev, o) = (void *)zero;
    at<void *>(dev, 0x98) = (void *)query; at<void *>(dev, 0xb0) = (void *)configs; at<void *>(dev, 0xb8) = (void *)attributes;
    at<int>(disp, 0x2b0) = 414; at<int>(disp, 0x2b4) = 863; at<double>(disp, 0xe8) = 2; at<bool>(disp, 0x472) = true;
    void *adapter = calloc(1, 4096);
    ((void (*)(void *, void *))sym(ad, "_ZN7android14HWC2On1AdapterC1EP21hwc_composer_device_1"))(adapter, dev);
    // Through the function table, as the composer service does it.
    auto get = at<void *(*)(void *, int32_t)>(adapter, 0x80);
    auto reg = (int (*)(void *, int, void *, void (*)()))get(adapter, 21 /* RegisterCallback */);
    ok("adapter gives registerCallback", reg != nullptr); if (!reg) _exit(1);
    int cookie; reg(adapter, 1, &cookie, (void (*)())on_hotplug); hotplugs = 0;
    auto tree = at<char *>(adapter, 0x1f0); char *primary = tree ? at<char *>(tree, 0x28) : nullptr;
    auto attr = (int (*)(void *, int))sym(ad, "_ZNK7android14HWC2On1Adapter7Display6Config12getAttributeEN4HWC29AttributeE");
    auto size = [&](int w, int h) {
        void **b = at<void **>(primary, 0x80), **e = at<void **>(primary, 0x88);
        int cw = attr(b[0], 1), ch = attr(b[0], 2);
        void *active = at<void *>(primary, 0x98);
        if (e - b != 2 || active != b[0] || cw != w || ch != h) printf("  modes %d, size %dx%d\n", int(e - b) / 2, cw, ch);
        return e - b == 2 && active == b[0] && cw == w && ch == h; };
    ok("start: one mode 828x1726", size(828, 1726));

    socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, sockets);
    void *d = ((void *(*)(int))sym(hwc, "wl_display_connect_to_fd"))(sockets[0]);
    auto flush = (int (*)(void *))sym(hwc, "wl_display_flush");
    void *r = marshal(d, 1, &reg_if, 1, 0, nullptr);
    auto make = [&](const Iface &f) { return marshal(r, 0, &f, f.version, 0, 1u, f.name, (uint32_t)f.version, nullptr); };
    auto id = [&](void *p) { return at<uint32_t>(p, 0x10); };
    struct Win { char m[0x100]; void *top; };
    auto open_window = [&](const char *app) { auto *w = (Win *)calloc(1, sizeof(Win));
        at<void *>(w, 0) = disp; at<void *>(w, 0x10) = make(srf_if); at<void *>(w, 0x18) = w->top = make(top_if); at<bool>(w, 0x20) = true; at<void *>(w, 0x30) = make(vp_if);
        listen(w->top, base + 0x6d8a8, w); marshal(w->top, 3, nullptr, 3, 0, app); return w; };
    auto send = [&](Win *w, int x, int y) { ((void (*)(void *, void *, int, int, void *))at<void **>(w->top, 8)[0])(w, w->top, x, y, nullptr); };
    // Requests sent since the last call, by object and opcode.
    auto sent = [&] { flush(d); std::map<uint64_t, std::vector<int>> out; static char buf[65536]; ssize_t n = read(sockets[1], buf, sizeof buf);
        for (ssize_t p = 0; p + 8 <= n;) { uint32_t o = at<uint32_t>(buf, p), h = at<uint32_t>(buf, p + 4); int len = h >> 16;
            out[(uint64_t)o << 16 | (h & 0xffff)].assign((int *)(buf + p + 8), (int *)(buf + p + len)); p += len; }
        return out; };

    mkdir("/dev/input", 0755); const char *touch = "/dev/input/wl_touch_events"; mkfifo(touch, 0660);
    struct stat before, after; stat(touch, &before);
    int rd = open(touch, O_RDONLY | O_NONBLOCK), wr = open(touch, O_WRONLY | O_NONBLOCK);
    at<void *>(disp, 0x50) = disp; at<int>(disp, 0xf0) = wr;

    Win *app = open_window("waydroid.com.a.b"), *gone = open_window("waydroid.com.c.d"), *ime = open_window("waydroid.InputMethod");
    marshal(gone->top, 0, nullptr, 3, 1); sent();
    send(app, 414, 863); usleep(700000);
    ok("same size: nothing happens", hotplugs == 0 && size(828, 1726) && at<int>(disp, 0xf0) == wr);
    send(ime, 414, 500); usleep(700000);
    ok("keyboard window is ignored", hotplugs == 0 && size(828, 1726));
    send(app, 0, 0); send(app, 896, 381); usleep(20000); send(app, 896, 414); usleep(1000000);
    ok("maximized, then fullscreen on its side: one hotplug", hotplugs == 1 && hot_data == &cookie && hot_state == 1 && hot_id == at<uint64_t>(primary, 0));
    ok("one mode 1792x828, active", size(1792, 828));
    ok("hwcomposer has the size", at<int>(disp, 0x2b0) == 896 && at<int>(disp, 0x2b4) == 414 && at<int>(disp, 0x2c0) == 896);
    auto s = sent(); auto key = [&](void *p, int op) { return (uint64_t)id(p) << 16 | op; };
    ok("window geometry and background resized", s[key(at<void *>(app, 0x10), 3)] == std::vector<int>{0, 0, 896, 414} && s[key(at<void *>(app, 0x30), 2)] == std::vector<int>{896, 414});
    ok("closed window left alone", !s.count(key(at<void *>(gone, 0x10), 3)) && !s.count(key(at<void *>(gone, 0x30), 2)));
    ok("touch pipe replaced, old one closed", at<int>(disp, 0xf0) == -1 && !stat(touch, &after) && S_ISFIFO(after.st_mode) && after.st_ino != before.st_ino && fcntl(wr, F_GETFD) == -1);
    int n = 0; for (int k = 0; k < 20; k++) { send(app, k & 1 ? 414 : 896, k & 1 ? 896 : 414); usleep(400000); n += size(k & 1 ? 828 : 1792, k & 1 ? 1792 : 828); }
    ok("20 turns, every size right", n == 20 && hotplugs == 20);

    // Layers whose buffer is gone must be refused before hwcomposer touches them (a real call would crash on this device).
    auto apply = (int (*)(void *, void *, size_t, void *))sym(RTLD_DEFAULT, "_Z25apply_hwc_layer_to_windowP30waydroid_hwc_composer_device_1P11hwc_layer_1mP6window");
    auto handle_new = (int *(*)(int, int))sym(RTLD_DEFAULT, "native_handle_create");
    auto handle_free = (int (*)(int *))sym(RTLD_DEFAULT, "native_handle_delete");
    char layer[0x78] = {}; at<int>(layer, 0) = 1; at<int>(layer, 0x50) = -1;
    ok("layer without a buffer is left out", apply(nullptr, layer, 0, nullptr) == -1);
    int *h = handle_new(1, 0); h[3] = 999; at<void *>(layer, 0x10) = h;
    int fence = dup(0); at<int>(layer, 0x50) = fence;
    ok("layer with a closed descriptor is left out, fence closed", apply(nullptr, layer, 0, nullptr) == -1 && fcntl(fence, F_GETFD) == -1);
    h[3] = 0; at<int>(layer, 0x50) = -1; handle_free(h);
    ok("layer with a freed buffer is left out", apply(nullptr, layer, 0, nullptr) == -1);
    // The same address with another dma-buf behind it must not find the old Wayland buffer.
    {
        static char dev2[0x200]; at<void *>(dev2, 0x108) = disp; at<void *>(dev2, 0x110) = (void *)metadata; at<void *>(dev2, 0x118) = (void *)no_buffer;
        auto &m = *new (disp + 0x350) std::unordered_map<void *, char *>;
        auto &wins = *new (disp + 0x178) std::map<std::string, char *>;
        static char win[0x100]; wins["7"] = win;
        int one = open("/data/one", O_RDWR | O_CREAT, 0600), two = open("/data/two", O_RDWR | O_CREAT, 0600);
        int *b = handle_new(1, 0); b[3] = one; at<void *>(layer, 0x10) = b; at<int>(layer, 0x50) = -1;
        auto cache = [&] { char *e = (char *)calloc(1, 0x38); at<void *>(e, 0) = make(vp_if); at<void *>(e, 8) = b; at<int>(e, 0x10) = 828; at<void *>(win, 0xb8) = e; m[b] = e; return e; };
        auto run = [&] { cached_width = 0; return apply(dev2, layer, 0, nullptr) == -1; };
        ok("buffer seen for the first time", run() && cached_width == 0);
        char *e = cache(); ok("the same buffer again: hwcomposer's entry is used", run() && cached_width == 828 && at<void *>(win, 0xb8) == e);
        ok("hwcomposer removes an entry that does not fit", m.empty());
        cache(); b[3] = two; ok("another buffer at the same address: the entry is dropped", run() && cached_width == -1 && m.empty());
        ok("the window forgets it too", at<void *>(win, 0xb8) == nullptr);
        cache(); ok("and only once", run() && cached_width == 828);
        wins.clear(); memset(disp + 0x178, 0, 0x18); memset(disp + 0x350, 0, 0x28); sent();
    }
    // The launcher shows: only the app that was visible loses its window. Null windows in the real container.
    struct Str { uint64_t cap, size; const char *data; };
    auto str = [](const char *t) { return Str{(strlen(t) + 1) | 1, strlen(t), strdup(t)}; };
    // Runs hwcomposer's own layer_names -> layer_infos code on {name, top, bottom} and returns the tasks left.
    auto setup = (void (*)(void *, void *, void *, size_t))sym(RTLD_DEFAULT, "_ZN24split_layer_names_helper5setupEP30waydroid_hwc_composer_device_1PK11hwc_layer_1m");
    static char pdev[0x200]; at<void *>(pdev, 0x108) = disp; at<void *>(disp, 0x310) = disp + 0x318;
    struct Lay { const char *name; int top, bottom; };
    auto frame = [&](std::vector<Lay> v) { v.push_back({"", 0, 1792});
        static char layers[8 * 0x78]; memset(layers, 0, sizeof layers);  // no more than 8
        for (size_t k = 0; k < v.size(); k++) { char *l = layers + k * 0x78; at<int>(l, 0) = k + 1 == v.size() ? 3 : 1; at<int>(l, 0x34) = v[k].top; at<int>(l, 0x3c) = v[k].bottom; }
        static bool nodes; if (!nodes) { void *infos[3] = {}; setup(infos, pdev, layers, 8); nodes = true; }  // fills the map
        struct Walk { static void go(char *n, std::vector<Lay> &v) { if (!n) return; go(at<char *>(n, 0), v); go(at<char *>(n, 8), v);
            unsigned k = at<uint32_t>(n, 0x20); const char *t = k < v.size() ? v[k].name : ""; at<Str>(n, 0x28) = Str{(strlen(t) + 1) | 1, strlen(t), strdup(t)}; } };
        Walk::go(at<char *>(disp, 0x318), v);
        void *real[3] = {}; setup(real, pdev, layers, v.size());
        std::string out; for (char *l = (char *)real[0]; l < real[1]; l += 0x50) if (at<int>(l, 0) == 0) { auto &t = at<Str>(l, 0x20);
            out += (out.empty() ? "" : " ") + (t.cap & 1 ? std::string(t.data, t.size) : std::string((char *)&t + 1, *(uint8_t *)&t >> 1)); }
        return out; };
    auto add = (void (*)(void *, const Str *, void **))sym(hwc, "_ZN12open_windows3addERKNSt3__112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS0_10unique_ptrI6windowNS0_14default_deleteISA_EEEE");
    auto clear = (void (*)(void *))sym(RTLD_DEFAULT, "_Z18clear_open_windowsP30waydroid_hwc_composer_device_1");
    dladdr((void *)clear, &i); ok("hwcomposer calls the shim's clear_open_windows", strstr(i.dli_fname, "hwcshim") && *(void **)(base + 0x71950) == (void *)clear);
    char *map = disp + 0x178; at<void *>(map, 0) = map + 8; at<void *>(disp, 0x190) = disp + 0x198;
    auto count = [&] { return at<size_t>(map, 0x10); };
    auto open_ = [&](const char *key) { void *none = nullptr; Str k = str(key); add(map, &k, &none); };
    Lay L{"TID:1#com.android.launcher3/com.android.launcher3.L#2", 0, 1792}, A{"TID:12#com.a/com.a.M#3", 0, 1792}, B{"TID:14#com.b/com.b.M#5", 0, 1792},
        bar{"StatusBar#4", 0, 63}, pip{"TID:15#com.p/com.p.M#6", 1200, 1500}, dialog{"TID:12#com.a/com.a.D#7", 700, 1000};
    ok("one app", frame({A, bar}) == "12"); ok("opening over another app: the upper one", frame({A, B, bar}) == "14");
    ok("app with a dialog", frame({A, dialog, bar}) == "12 12"); ok("picture in picture does not take over", frame({A, pip, bar}) == "12");
    ok("no app", frame({bar}) == ""); ok("a small app window alone", frame({dialog}) == "12");
    auto launcher = [&] { frame({L}); clear(pdev); };
    open_("12"); open_("14"); open_("Waydroid"); frame({bar}); clear(pdev);
    ok("without an app or launcher everything is closed", count() == 0);
    open_("12"); open_("14"); open_("15"); open_("Waydroid");
    frame({B}); frame({A}); frame({L, A});
    launcher(); ok("only the visible app's window and the full screen are closed", count() == 2);
    launcher(); launcher(); ok("others stay while the launcher shows", count() == 2);
    frame({B}); launcher(); ok("the next visible app closes too", count() == 1);
    auto erase = (void (*)(void *, const Str *))sym(RTLD_DEFAULT, "_ZN12open_windows5eraseERKNSt3__112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
    ok("hwcomposer calls the shim's erase", *(void **)(base + 0x71700) == (void *)erase);
    auto cleanup = [&] { Str k = str("Waydroid"); erase(map, &k); };  // as hwcomposer does in every frame of an app
    std::string made;  // windows hwcomposer had to make
    auto show = [&](std::vector<Lay> v) { std::string t = frame(v); cleanup(); size_t n = count(); Str k = str(t.c_str()); void *none = nullptr;
        add(map, &k, &none); if (count() > n) made += t + " "; };
    struct Ret { char c[40]; }; auto focus = (Ret (*)(void *, void *, uint32_t))sym(RTLD_DEFAULT, "_ZN6vendor8waydroid4task4V1_016BpHwWaydroidTask20_hidl_setFocusedTaskEPN7android8hardware10IInterfaceEPNS5_7details16HidlInstrumentorEj");
    Lay C{"TID:15#com.c/com.c.M#9", 0, 1792};
    clear(pdev); at<void *>(map, 0) = map + 8; while (count()) { for (const char *t : {"12", "14", "15"}) { Str k = str(t); erase(map, &k); } }
    focus(nullptr, nullptr, 12); show({A}); focus(nullptr, nullptr, 14); show({A, B}); show({B}); focus(nullptr, nullptr, 15); show({C});
    ok("three apps opened, three windows", count() == 3 && made == "12 14 15 "); made = "";
    focus(nullptr, nullptr, 14); show({C, B}); focus(nullptr, nullptr, 15); show({B}); show({C}); show({B});
    ok("quick switching on the desktop keeps the windows", count() == 3 && made.empty());
    usleep(2100000); show({B, A}); show({A}); ok("opened again from its launcher entry: a new window, others stay", count() == 3 && made == "12 "); made = "";
    show({A}); show({A}); ok("only once", made.empty()); focus(nullptr, nullptr, 12);
    show({A, B}); ok("so does the next one", count() == 3 && made == "14 "); focus(nullptr, nullptr, 14); made = ""; usleep(2100000);
    show({A, B}); show({A}); ok("left with Back: its window closes, the lower one stays", count() == 2 && made.empty());
    { Str k = str("14"); size_t n = count(); erase(map, &k); ok("it was the right one", count() == n); }
    puts(bad ? "FAILED" : "ALL PASS"); _exit(bad);
}
