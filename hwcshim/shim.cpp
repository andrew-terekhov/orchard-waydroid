// Preloaded into the image's hwcomposer (LD_PRELOAD in init.waydroid.rc). Two fixes, no Android sources needed:
// 1. hwcomposer calls IWaydroidTask from Wayland callbacks while it holds its window mutex. system_server can be
//    waiting for SurfaceFlinger, which waits for hwcomposer: deadlock. Here those calls run on their own thread.
// 2. SurfaceView layers ("SurfaceView[pkg/activity]...") carry no task id, so video and games would be missing
//    from per-app windows. They get the id of the window with the same package and activity.
// 3. Video frames come as YVU420_ANDROID ('9997') with only the first plane described. The compositor cannot import
//    that and labwc 0.20 aborts (old texture, new source box). They are described as YV12 with all planes; NV12 gets
//    its second plane. Any other format the compositor did not announce is shown as R8 (brightness in red) instead of killing it.
// 4. The image's hwcomposer only remembers a new window size, and its hwc2on1 adapter refuses hotplugs of the primary
//    display, so Android keeps the size it started with. After a rotation or a fullscreen toggle Android gets the new size
//    (what upstream does in both libraries). Offsets are for this image, checked by build id.
//    persist.waydroid.hwcshim_resize=0 turns this off.
// 5. After a size change hwcomposer drops its Wayland buffers and makes them again from the handles of the last frame, some of
//    which Android has freed by then. Duplicating a closed descriptor fails, libwayland takes that for a dead connection and
//    hwcomposer aborts; a null handle crashes it. Such a layer is left out of the frame, the next frame brings its new buffer.
// It also logs why the Wayland connection died (hwcomposer aborts without saying). With the property
// persist.waydroid.hwcshim_debug=1 the whole Wayland exchange goes to /data/misc/hwcshim.log.
#include <android/log.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/system_properties.h>
#include <time.h>
#include <unistd.h>
#include <deque>
#include <map>
#include <set>
#include <string>
#define LOG(f, ...) (__android_log_print(ANDROID_LOG_INFO, "hwcshim", f __VA_OPT__(,) __VA_ARGS__), dprintf(2, "hwcshim: " f "\n" __VA_OPT__(,) __VA_ARGS__))
#define EXPORT extern "C" __attribute__((visibility("default")))

// android::hardware::Return<void>: Status {int32, int32, std::string}, then bool mCheckedStatus. All zero is "ok".
struct Ret { int32_t exception, error; uint64_t text[3]; bool checked; };
static_assert(sizeof(Ret) == 40);
using Call = Ret (*)(void *self, void *instr, uint32_t id);
// Looked up at run time: a preloaded library is linked before the libraries that define these.
static void (*ret_dtor)(Ret *);
static void (*inc_strong)(const void *, const void *), (*dec_strong)(const void *, const void *);
static Call real[3];
static bool ready;

#define TASK "_ZN6vendor8waydroid4task4V1_016BpHwWaydroidTask"
#define TAIL "EPN7android8hardware10IInterfaceEPNS5_7details16HidlInstrumentorE"
static const char *const kNames[] = {TASK "20_hidl_setFocusedTask" TAIL "j", TASK "16_hidl_removeTask" TAIL "j",
                                     TASK "33_hidl_removeAllVisibleRecentTasks" TAIL};
enum { FOCUS, REMOVE, REMOVE_ALL };

struct Job { int what; void *self, *instr; uint32_t id; };
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;

// IInterface derives virtually from RefBase; its offset is the first vbase slot of the vtable.
static void *refbase(void *p) { return (char *)p + (*(ptrdiff_t **)p)[-3]; }

static void *next_sym(const char *lib, const char *name) {
    void *h = dlopen(lib, RTLD_NOW | RTLD_NOLOAD);
    void *f = h ? dlsym(h, name) : nullptr;
    if (!f) LOG("%s: %s not found", lib, name);
    return f;
}

static std::deque<Job> &jobs() { static auto *q = new std::deque<Job>; return *q; }

static void *worker(void *) {
    pthread_setname_np(pthread_self(), "hwcshim");
    for (;;) {
        pthread_mutex_lock(&mu);
        while (jobs().empty()) pthread_cond_wait(&cv, &mu);
        Job j = jobs().front(); jobs().pop_front();
        // Only the newest of several focus changes in a row matters.
        bool stale = j.what == FOCUS && !jobs().empty() && jobs().front().what == FOCUS;
        pthread_mutex_unlock(&mu);
        if (!stale) {
            Ret r = real[j.what](j.self, j.instr, j.id);
            if (r.exception) LOG("task call %d(%u) failed: %d", j.what, j.id, r.exception);
            r.checked = true;
            ret_dtor(&r);
        }
        dec_strong(refbase(j.self), &cv);
    }
}

static Ret post(int what, void *self, void *instr, uint32_t id) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, [] {
        ready = true;
        for (int i = 0; i < 3; i++) ready &= !!(real[i] = (Call)next_sym("vendor.waydroid.task@1.0.so", kNames[i]));
        ready &= !!(*(void **)&ret_dtor = next_sym("libhidlbase.so", "_ZN7android8hardware7details13return_statusD2Ev"));
        ready &= !!(*(void **)&inc_strong = next_sym("libutils.so", "_ZNK7android7RefBase9incStrongEPKv"));
        ready &= !!(*(void **)&dec_strong = next_sym("libutils.so", "_ZNK7android7RefBase9decStrongEPKv"));
        pthread_t t;
        ready = ready && !pthread_create(&t, nullptr, worker, nullptr);
        LOG("task calls are %s", ready ? "asynchronous" : "dropped: symbols are missing");
    });
    if (!ready) return {};
    inc_strong(refbase(self), &cv);
    pthread_mutex_lock(&mu);
    jobs().push_back({what, self, instr, id});
    pthread_cond_signal(&cv);
    pthread_mutex_unlock(&mu);
    return {};
}

EXPORT Ret focus(void *s, void *i, uint32_t id) asm(TASK "20_hidl_setFocusedTask" TAIL "j");
Ret focus(void *s, void *i, uint32_t id) { return post(FOCUS, s, i, id); }
EXPORT Ret remove_(void *s, void *i, uint32_t id) asm(TASK "16_hidl_removeTask" TAIL "j");
Ret remove_(void *s, void *i, uint32_t id) { return post(REMOVE, s, i, id); }
EXPORT Ret remove_all(void *s, void *i) asm(TASK "33_hidl_removeAllVisibleRecentTasks" TAIL);
Ret remove_all(void *s, void *i) { return post(REMOVE_ALL, s, i, 0); }

// The image's libc++ string: bit 0 of the first word marks the long form {capacity|1, size, data}.
struct Str { uint64_t cap, size; const char *data; };
struct Info { char opaque[128]; };  // only its address (x8) is passed on, the size does not matter
#define SPLIT "_ZN24split_layer_names_helper16split_layer_nameERKNSt3__112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE"
using Split = Info (*)(const Str *);

static const Str *rename_layer(const Str *in) {
    const char *d; size_t n;
    if (in->cap & 1) { d = in->data; n = in->size; } else { d = (const char *)in + 1; n = *(const uint8_t *)in >> 1; }
    static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    static auto *tids = new std::map<std::string, std::string>;  // "pkg/activity" and "pkg" to task id
    thread_local std::string out;
    thread_local Str ref;
    std::string s(d, n);
    size_t open, slash, end;
    if (s.compare(0, 4, "TID:") == 0) {
        size_t hash = s.find('#');
        if (hash == s.npos || (slash = s.find('/', hash)) == s.npos) return in;
        end = s.find('#', slash);
        std::string tid = s.substr(4, hash - 4);
        pthread_mutex_lock(&m);
        if (tids->size() > 512) tids->clear();
        (*tids)[s.substr(hash + 1, end == s.npos ? end : end - hash - 1)] = tid;
        (*tids)[s.substr(hash + 1, slash - hash - 1)] = tid;
        pthread_mutex_unlock(&m);
        return in;
    }
    if ((open = s.find("SurfaceView[")) == s.npos || (end = s.find(']', open)) == s.npos) return in;
    std::string title = s.substr(open + 12, end - open - 12);
    if ((slash = title.find('/')) == title.npos) return in;
    pthread_mutex_lock(&m);
    auto it = tids->find(title);
    if (it == tids->end()) it = tids->find(title.substr(0, slash));
    std::string tid = it == tids->end() ? "" : it->second;
    pthread_mutex_unlock(&m);
    if (tid.empty()) return in;
    out = "TID:" + tid + "#" + title + s.substr(end + 1);
    ref = {(uint64_t)(out.capacity() + 1) | 1, out.size(), out.c_str()};
    return &ref;
}

EXPORT Info split(const Str *name) asm(SPLIT);
Info split(const Str *name) {
    static Split real = (Split)next_sym("hwcomposer.waydroid.so", SPLIT);
    return real(rename_layer(name));
}

__attribute__((constructor)) static void init() {
    char v[PROP_VALUE_MAX] = "";
    __system_property_get("persist.waydroid.hwcshim_debug", v);
    bool debug = v[0] == '1' || getenv("HWCSHIM_DEBUG");
    LOG("loaded, debug %d", debug);
    if (!debug) return;
    rename("/data/misc/hwcshim.log", "/data/misc/hwcshim.old.log");
    int fd = open("/data/misc/hwcshim.log", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) { LOG("no log file: %s", strerror(errno)); return; }
    dup2(fd, 2);
    close(fd);
    setenv("WAYLAND_DEBUG", "client", 1);
}

namespace handles {
struct Handle { int version, fds, ints, data[]; };  // native_handle_t
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static std::set<const Handle *> &freed() { static auto *s = new std::set<const Handle *>; return *s; }

static void note(const Handle *h, bool is_freed) {
    if (!h) return;
    pthread_mutex_lock(&m);
    if (is_freed) freed().insert(h); else freed().erase(h);
    pthread_mutex_unlock(&m);
}

static const char *problem(const Handle *h) {
    if (!h) return "no buffer";
    pthread_mutex_lock(&m);
    bool gone = freed().count(h);
    pthread_mutex_unlock(&m);
    if (gone) return "a freed buffer";
    return h->fds > 0 && fcntl(h->data[0], F_GETFD) < 0 ? "a closed descriptor" : nullptr;
}
}  // namespace handles

EXPORT handles::Handle *native_handle_create(int fds, int ints) {
    static auto real = (handles::Handle *(*)(int, int))next_sym("libcutils.so", "native_handle_create");
    auto *h = real(fds, ints);
    handles::note(h, false);
    return h;
}
EXPORT handles::Handle *native_handle_clone(const handles::Handle *from) {
    static auto real = (handles::Handle *(*)(const handles::Handle *))next_sym("libcutils.so", "native_handle_clone");
    auto *h = real(from);
    handles::note(h, false);
    return h;
}
EXPORT int native_handle_close(const handles::Handle *h) {
    static auto real = (int (*)(const handles::Handle *))next_sym("libcutils.so", "native_handle_close");
    handles::note(h, true);
    return real(h);
}
EXPORT int native_handle_delete(handles::Handle *h) {
    static auto real = (int (*)(handles::Handle *))next_sym("libcutils.so", "native_handle_delete");
    handles::note(h, true);
    return real(h);
}

struct HwcLayer { int32_t type; uint32_t hints, flags; const handles::Handle *handle; char opaque[0x38]; int acquire_fence, release_fence; };
static_assert(offsetof(HwcLayer, handle) == 0x10 && offsetof(HwcLayer, acquire_fence) == 0x50);
#define APPLY "_Z25apply_hwc_layer_to_windowP30waydroid_hwc_composer_device_1P11hwc_layer_1mP6window"
EXPORT int apply_layer(void *device, HwcLayer *layer, size_t index, void *window) asm(APPLY);
int apply_layer(void *device, HwcLayer *layer, size_t index, void *window) {
    static auto real = (int (*)(void *, HwcLayer *, size_t, void *))next_sym("hwcomposer.waydroid.so", APPLY);
    const char *why = handles::problem(layer->handle);
    if (!why) return real(device, layer, index, window);
    static unsigned skipped;
    if (skipped++ < 20 || skipped % 1000 == 0) LOG("layer %zu (type %d) has %s, left out; %u so far", index, layer->type, why, skipped);
    // As hwcomposer does with a layer it cannot show.
    if (layer->acquire_fence != -1) close(layer->acquire_fence);
    return -1;
}

struct wl_message { const char *name, *signature; const void *types; };
struct wl_interface { const char *name; int version, method_count; const wl_message *methods; };
struct wl_object { const wl_interface *interface; };  // also the start of struct wl_proxy
static bool is(void *proxy, const char *name) { return proxy && !strcmp(((wl_object *)proxy)->interface->name, name); }
union wl_argument { int32_t i; uint32_t u; const char *s; void *o; int32_t h; };
using Marshal = void *(*)(void *, uint32_t, const void *, uint32_t, uint32_t, wl_argument *);

constexpr uint32_t fourcc(const char (&c)[5]) { return c[0] | c[1] << 8 | c[2] << 16 | (uint32_t)c[3] << 24; }
constexpr uint32_t kYvuAndroid = fourcc("9997"), kYv12 = fourcc("YV12"), kNv12 = fourcc("NV12"), kR8 = fourcc("R8  ");
struct Plane { int fd; uint32_t offset, stride, mod_hi, mod_lo; };
enum { PARAMS_DESTROY, PARAMS_ADD, PARAMS_CREATE, PARAMS_CREATE_IMMED };

// hwcomposer publishes what the compositor announced as waydroid.modifiers.<format>.<n>.
static bool announced(uint32_t format) {
    char name[64], v[PROP_VALUE_MAX];
    snprintf(name, sizeof name, "waydroid.modifiers.%08x.0", format);
    return __system_property_get(name, v) > 0;
}

static void params_call(Marshal real, void *proxy, std::map<uint32_t, Plane> &planes, wl_argument *a) {
    int32_t w = a[1].i, h = a[2].i;
    uint32_t &format = a[3].u;
    if (planes.size() == 1 && planes.count(0)) {
        Plane p = planes[0];
        if (format == kYvuAndroid) {
            // As minigbm lays it out: Y, V, U, no height padding, chroma stride aligned to 16.
            uint32_t c = (p.stride / 2 + 15) & ~15u, ch = (h + 1) / 2;
            format = kYv12;
            planes[1] = {dup(p.fd), p.offset + p.stride * h, c, p.mod_hi, p.mod_lo};
            planes[2] = {dup(p.fd), planes[1].offset + c * ch, c, p.mod_hi, p.mod_lo};
        } else if (format == kNv12) {
            planes[1] = {dup(p.fd), p.offset + p.stride * h, p.stride, p.mod_hi, p.mod_lo};
        }
        if (!announced(format) && (announced(fourcc("XR24")) || (getenv("HWCSHIM_TEST_GREY") && format != kYv12))) {
            LOG("format %08x is unknown to the compositor (%dx%d), showing it as R8", format, w, h);
            for (auto &[i, q] : planes) if (i) close(q.fd);
            planes.clear();
            planes[0] = {p.fd, p.offset, p.stride, 0, 0};
            format = kR8;
        }
    }
    for (auto &[i, p] : planes) {
        wl_argument add[6];
        add[0].h = p.fd; add[1].u = i; add[2].u = p.offset; add[3].u = p.stride; add[4].u = p.mod_hi; add[5].u = p.mod_lo;
        real(proxy, PARAMS_ADD, nullptr, 0, 0, add);
    }
}

namespace resize {
template <class T> T &at(void *p, size_t offset) { return *(T *)((char *)p + offset); }
constexpr char kHwc[] = "hwcomposer.waydroid.so", kAdapter[] = "libhwc2on1adapter.so";
// struct display and struct window of this hwcomposer, HWC2On1Adapter and its Display.
enum { D_TOUCH = 0x50, D_TOUCH_FD = 0xf0, D_WIDTH = 0x2b0, D_HEIGHT = 0x2b4 };
enum { W_DISPLAY = 0, W_XDG_SURFACE = 0x10, W_BACKGROUND = 0x20, W_VIEWPORT = 0x30 };
enum { A_MUTEX = 0x120, P_ID = 0, P_ADAPTER = 8, P_HWC1_ID = 0x78, P_CONFIGS = 0x80 };
constexpr char kTouch[] = "/dev/input/wl_touch_events";

struct Top { void *window; bool ime; };
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static std::map<void *, Top> &tops() { static auto *t = new std::map<void *, Top>; return *t; }  // by xdg_toplevel
static int want_w, want_h;
static unsigned serial;
static void *display, *primary;  // struct display, and the adapter's Display for the phone's screen
static void *hotplug_data;
static void (*hotplug)(void *data, uint64_t display, int32_t connection);

static bool build_id(const char *lib, const char *want) {
    struct Q { const char *lib, *want; bool ok; } q = {lib, want, false};
    dl_iterate_phdr([](dl_phdr_info *i, size_t, void *arg) {
        auto *q = (Q *)arg;
        const char *base = i->dlpi_name ? strrchr(i->dlpi_name, '/') : nullptr;
        if (strcmp(base ? base + 1 : i->dlpi_name ? i->dlpi_name : "", q->lib)) return 0;
        for (int k = 0; k < i->dlpi_phnum; k++) {
            auto &h = i->dlpi_phdr[k];
            if (h.p_type != PT_NOTE) continue;
            const char *p = (const char *)i->dlpi_addr + h.p_vaddr, *end = p + h.p_memsz;
            while (p + sizeof(ElfW(Nhdr)) <= end) {
                auto *n = (const ElfW(Nhdr) *)p;
                const char *name = p + sizeof *n, *desc = name + ((n->n_namesz + 3) & ~3u);
                if (n->n_type == 3 && n->n_namesz == 4 && !memcmp(name, "GNU", 4)) {
                    char hex[41] = "";
                    for (uint32_t b = 0; b < n->n_descsz && b < 20; b++) snprintf(hex + 2 * b, 3, "%02x", (uint8_t)desc[b]);
                    q->ok = !strcmp(hex, q->want);
                }
                p = desc + ((n->n_descsz + 3) & ~3u);
            }
        }
        return 1;
    }, &q);
    if (!q.ok) LOG("%s is not the build this was made for", lib);
    return q.ok;
}

static bool enabled() {
    static bool on = [] {
        char v[PROP_VALUE_MAX] = "";
        __system_property_get("persist.waydroid.hwcshim_resize", v);
        bool ok = v[0] != '0' && build_id(kHwc, "650a56ddec4cf912fb7a9c83c8251058") && build_id(kAdapter, "4031d87b915285e7cbd19189dd7a453b");
        LOG("following the window size: %s", ok ? "on" : "off");
        return ok;
    }();
    return on;
}

static void request(void *proxy, uint32_t opcode, int32_t a0, int32_t a1, int32_t a2 = 0, int32_t a3 = 0) {
    static auto real = (Marshal)next_sym(kHwc, "wl_proxy_marshal_array_flags");
    static auto version = (uint32_t (*)(void *))next_sym(kHwc, "wl_proxy_get_version");
    wl_argument a[4];
    a[0].i = a0; a[1].i = a1; a[2].i = a2; a[3].i = a3;
    real(proxy, opcode, nullptr, version(proxy), 0, a);
}

// EventHub reads the axis ranges when it opens the touch pipe, so the pipe is replaced. hwcomposer opens it again itself.
static void new_touch_pipe() {
    if (!at<void *>(display, D_TOUCH)) return;
    int fd = __atomic_exchange_n(&at<int>(display, D_TOUCH_FD), -1, __ATOMIC_SEQ_CST);
    remove(kTouch);
    if (mkfifo(kTouch, 0660)) LOG("no touch pipe: %s", strerror(errno));
    chown(kTouch, 1000, 1000);
    if (fd < 0) return;
    usleep(100000);  // a touch handler may be writing to it right now
    close(fd);
}

static void apply(int w, int h) {
    static auto lock = (void (*)(void *))next_sym("libc++.so", "_ZNSt3__121recursive_timed_mutex4lockEv");
    static auto unlock = (void (*)(void *))next_sym("libc++.so", "_ZNSt3__121recursive_timed_mutex6unlockEv");
    static auto populate = (void (*)(void *))next_sym(kAdapter, "_ZN7android14HWC2On1Adapter7Display15populateConfigsEv");
    static auto choose = (void (*)(void *, int, int))next_sym(kHwc, "_Z19choose_width_heightP7displayii");
    if (!lock || !unlock || !populate || !choose) return;
    void *adapter = at<void *>(primary, P_ADAPTER), *mutex = (char *)adapter + A_MUTEX;
    // The adapter holds this mutex while it prepares and shows a frame: nothing changes in the middle of one.
    lock(mutex);
    int old_w = at<int>(display, D_WIDTH), old_h = at<int>(display, D_HEIGHT);
    if (old_w && old_h) choose(display, w, h);  // else hwcomposer is still finding its first size
    w = at<int>(display, D_WIDTH); h = at<int>(display, D_HEIGHT);
    bool resized = old_w && old_h && (w != old_w || h != old_h);
    if (resized) {
        // Forget the old mode (its 300 bytes are leaked: SurfaceFlinger may be asking about it) and read the new one.
        memset((char *)primary + P_CONFIGS, 0, 3 * sizeof(void *));
        populate(primary);
        // Windows opened from now on get the new size themselves. Shown with the next frame.
        pthread_mutex_lock(&m);
        for (auto &[top, t] : tops()) {
            void *surface = at<void *>(t.window, W_XDG_SURFACE), *viewport = at<void *>(t.window, W_VIEWPORT);
            if (is(surface, "xdg_surface")) request(surface, 3 /* set_window_geometry */, 0, 0, w, h);
            if (at<bool>(t.window, W_BACKGROUND) && is(viewport, "wp_viewport")) request(viewport, 2 /* set_destination */, w, h);
        }
        pthread_mutex_unlock(&m);
    }
    unlock(mutex);
    if (!resized) return;
    LOG("display is now %dx%d, was %dx%d", w, h, old_w, old_h);
    hotplug(hotplug_data, at<uint64_t>(primary, P_ID), 1 /* connected */);
    new_touch_pipe();
}

static void *worker(void *) {
    pthread_setname_np(pthread_self(), "hwcshim-size");
    unsigned done = 0;
    for (;;) {
        pthread_mutex_lock(&m);
        while (serial == done) pthread_cond_wait(&changed, &m);
        // A new window is maximized, then fullscreen; a rotation comes in steps too. Take the last size.
        do {
            done = serial;
            pthread_mutex_unlock(&m);
            usleep(250000);
            pthread_mutex_lock(&m);
        } while (serial != done);
        int w = want_w, h = want_h;
        bool ready = display && primary && hotplug;
        pthread_mutex_unlock(&m);
        if (ready) apply(w, h);
        else LOG("size %dx%d not applied: display %p, adapter %p, hotplug %p", w, h, display, primary, (void *)hotplug);
    }
}

using Configure = void (*)(void *, void *, int32_t, int32_t, void *);
static Configure real_configure;
static void (*const *real_listener)();

static void configure(void *window, void *top, int32_t w, int32_t h, void *states) {
    real_configure(window, top, w, h, states);
    if (w < 200 || h < 200) return;
    pthread_mutex_lock(&m);
    auto it = tops().find(top);
    // The keyboard's window is maximized even while the app is fullscreen, its size does not count.
    if (it != tops().end() && !it->second.ime) {
        static pthread_once_t once = PTHREAD_ONCE_INIT;
        pthread_once(&once, [] { pthread_t t; pthread_create(&t, nullptr, worker, nullptr); });
        display = at<void *>(window, W_DISPLAY);
        want_w = w; want_h = h; serial++;
        pthread_cond_signal(&changed);
    }
    pthread_mutex_unlock(&m);
}

static void toplevel_request(void *top, uint32_t opcode, const char *text) {
    if (opcode != 0 /* destroy */ && opcode != 3 /* set_app_id */) return;
    pthread_mutex_lock(&m);
    if (opcode == 0) tops().erase(top);
    else if (auto it = tops().find(top); it != tops().end()) it->second.ime = text && strstr(text, "InputMethod");
    pthread_mutex_unlock(&m);
}
}  // namespace resize

EXPORT int wl_proxy_add_listener(void *proxy, void (*const *listener)(), void *data) {
    static auto real = (int (*)(void *, void (*const *)(), void *))next_sym(resize::kHwc, "wl_proxy_add_listener");
    if (!is(proxy, "xdg_toplevel") || !resize::enabled()) return real(proxy, listener, data);
    using namespace resize;
    static void (*ours[4])();  // the interface has up to four events
    pthread_mutex_lock(&m);
    if (!real_listener) {
        real_listener = listener;
        real_configure = (Configure)listener[0];
        ours[0] = (void (*)())configure;
        ours[1] = listener[1];
    }
    bool same = real_listener == listener;
    if (same) tops()[proxy] = {data, false};
    pthread_mutex_unlock(&m);
    return real(proxy, same ? ours : listener, data);
}

EXPORT void populate_configs(void *self) asm("_ZN7android14HWC2On1Adapter7Display15populateConfigsEv");
void populate_configs(void *self) {
    static auto real = (void (*)(void *))next_sym(resize::kAdapter, "_ZN7android14HWC2On1Adapter7Display15populateConfigsEv");
    real(self);
    if (resize::at<int>(self, resize::P_HWC1_ID) == 0) resize::primary = self;
}

EXPORT int32_t register_callback(void *self, int32_t what, void *data, void (*function)())
    asm("_ZN7android14HWC2On1Adapter16registerCallbackEN4HWC28CallbackEPvPFvvE");
int32_t register_callback(void *self, int32_t what, void *data, void (*function)()) {
    static auto real = (int32_t (*)(void *, int32_t, void *, void (*)()))
        next_sym(resize::kAdapter, "_ZN7android14HWC2On1Adapter16registerCallbackEN4HWC28CallbackEPvPFvvE");
    if (what == 1 /* hotplug */) {
        pthread_mutex_lock(&resize::m);
        resize::hotplug_data = data;
        *(void (**)())&resize::hotplug = function;
        pthread_mutex_unlock(&resize::m);
    }
    return real(self, what, data, function);
}

EXPORT void *wl_proxy_marshal_flags(void *proxy, uint32_t opcode, const void *interface, uint32_t version, uint32_t flags, ...) {
    static auto real = (Marshal)next_sym("hwcomposer.waydroid.so", "wl_proxy_marshal_array_flags");
    static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    static auto *held = new std::map<void *, std::map<uint32_t, Plane>>;  // planes not sent yet, by params object
    const wl_interface *self = ((wl_object *)proxy)->interface;
    wl_argument a[20] = {};
    int n = 0;
    va_list ap;
    va_start(ap, flags);
    for (const char *c = self->methods[opcode].signature; *c && n < 20; c++) switch (*c) {
        case 'i': case 'f': case 'h': a[n++].i = va_arg(ap, int32_t); break;
        case 'u': a[n++].u = va_arg(ap, uint32_t); break;
        case 's': case 'o': case 'n': case 'a': a[n++].o = va_arg(ap, void *); break;
    }
    va_end(ap);
    if (!strcmp(self->name, "xdg_toplevel")) resize::toplevel_request(proxy, opcode, opcode == 3 ? a[0].s : nullptr);
    if (strcmp(self->name, "zwp_linux_buffer_params_v1") != 0) return real(proxy, opcode, interface, version, flags, a);

    pthread_mutex_lock(&m);
    if (opcode == PARAMS_ADD) {
        (*held)[proxy][a[1].u] = {dup(a[0].h), a[2].u, a[3].u, a[4].u, a[5].u};
        pthread_mutex_unlock(&m);
        return nullptr;
    }
    std::map<uint32_t, Plane> planes;
    if (auto it = held->find(proxy); it != held->end()) { planes = std::move(it->second); held->erase(it); }
    pthread_mutex_unlock(&m);
    if (opcode == PARAMS_CREATE_IMMED) params_call(real, proxy, planes, a);
    else if (opcode == PARAMS_CREATE) {
        wl_argument b[4]; b[1] = a[0]; b[2] = a[1]; b[3] = a[2];
        params_call(real, proxy, planes, b);
        a[2] = b[3];
    }
    void *ret = real(proxy, opcode, interface, version, flags, a);
    for (auto &[i, p] : planes) close(p.fd);
    return ret;
}

EXPORT int wl_display_dispatch_queue(void *display, void *queue) {
    static auto real = (int (*)(void *, void *))next_sym("hwcomposer.waydroid.so", "wl_display_dispatch_queue");
    static auto error = (int (*)(void *))next_sym("hwcomposer.waydroid.so", "wl_display_get_error");
    static auto proto = (uint32_t (*)(void *, const wl_interface **, uint32_t *))next_sym("hwcomposer.waydroid.so", "wl_display_get_protocol_error");
    int r = real(display, queue);
    if (r != -1 || !error) return r;
    int e = error(display);
    const wl_interface *i = nullptr; uint32_t id = 0, code = 0;
    if (e == EPROTO && proto) code = proto(display, &i, &id);
    LOG("Wayland connection lost: %s, interface %s, object %u, code %u", strerror(e), i ? i->name : "-", id, code);
    return r;
}
