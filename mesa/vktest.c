/* Vulkan HAL on the A12: gralloc buffer as VK_ANDROID_native_buffer image, GPU clear, CPU readback. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <unwind.h>
#include <dlfcn.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <vulkan/vk_android_native_buffer.h>
#include <hardware/gralloc.h>
#include <hardware/hwvulkan.h>
static _Unwind_Reason_Code bt(struct _Unwind_Context *c, void *a) { Dl_info i; void *p = (void *)_Unwind_GetIP(c);
  if (dladdr(p, &i)) printf("  %s +0x%lx %s\n", i.dli_fname, (long)p - (long)i.dli_fbase, i.dli_sname ? i.dli_sname : ""); return 0; }
static void segv(int s, siginfo_t *i, void *u) { printf("SIGNAL %d addr %p\n", s, i->si_addr); _Unwind_Backtrace(bt, 0); _exit(3); }
#define VK(x) do { VkResult r = (x); if (r) { printf("FAIL line %d: %s = %d\n", __LINE__, #x, r); return 1; } } while (0)
#define I(n) PFN_##n n = (void *)gipa(in, #n)
#define D(n) PFN_##n n = (void *)vkGetDeviceProcAddr(dev, #n)
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0); struct sigaction sa = {0}; sa.sa_sigaction = segv; sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, 0); sigaction(SIGABRT, &sa, 0); sigaction(SIGBUS, &sa, 0);
  void *h = dlopen("/vendor/lib64/hw/vulkan.asahi.so", RTLD_NOW); if (!h) { printf("%s\n", dlerror()); return 1; }
  hwvulkan_module_t *m = dlsym(h, HAL_MODULE_INFO_SYM_AS_STR); hwvulkan_device_t *hd; if (!m) { printf("no HMI\n"); return 1; }
  if (m->common.methods->open(&m->common, HWVULKAN_DEVICE_0, (hw_device_t **)&hd)) { printf("HAL open failed\n"); return 1; }
  VkInstance in; VkApplicationInfo ai = {VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1}; VkInstanceCreateInfo ici = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai};
  VK(hd->CreateInstance(&ici, 0, &in)); PFN_vkGetInstanceProcAddr gipa = hd->GetInstanceProcAddr;
  I(vkEnumeratePhysicalDevices); I(vkGetPhysicalDeviceProperties); I(vkEnumerateDeviceExtensionProperties); I(vkCreateDevice); I(vkGetDeviceProcAddr);
  uint32_t n = 1; VkPhysicalDevice pd; VkResult er = vkEnumeratePhysicalDevices(in, &n, &pd); if (n < 1 || er < 0) { printf("no device: %d\n", er); return 1; }
  VkPhysicalDeviceProperties pp; vkGetPhysicalDeviceProperties(pd, &pp); printf("%s, Vulkan %d.%d.%d\n", pp.deviceName, VK_API_VERSION_MAJOR(pp.apiVersion), VK_API_VERSION_MINOR(pp.apiVersion), VK_API_VERSION_PATCH(pp.apiVersion));
  VkExtensionProperties ep[400]; n = 400; vkEnumerateDeviceExtensionProperties(pd, 0, &n, ep); int anb = 0; for (int i = 0; i < n; i++) anb |= !strcmp(ep[i].extensionName, "VK_ANDROID_native_buffer"); printf("%d device extensions, ANDROID_native_buffer %d\n", n, anb); if (!anb) return 1;
  float pr = 1; const char *ex[] = {"VK_ANDROID_native_buffer"}; VkDeviceQueueCreateInfo qi = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr};
  VkDeviceCreateInfo di = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi, .enabledExtensionCount = 1, .ppEnabledExtensionNames = ex}; VkDevice dev; VK(vkCreateDevice(pd, &di, 0, &dev));
  int (*ghm)(const char *, const hw_module_t **) = dlsym(dlopen("libhardware.so", RTLD_NOW), "hw_get_module"); const hw_module_t *gm; alloc_device_t *ad; buffer_handle_t bh; int st;
  if (ghm("gralloc", &gm) || gm->methods->open(gm, "gpu0", (hw_device_t **)&ad)) return 1; int us = GRALLOC_USAGE_HW_RENDER | GRALLOC_USAGE_HW_TEXTURE | GRALLOC_USAGE_SW_READ_OFTEN;
  if (ad->alloc(ad, 828, 1792, 1, us, &bh, &st)) { printf("alloc\n"); return 1; }
  D(vkCreateImage); D(vkCreateCommandPool); D(vkAllocateCommandBuffers); D(vkBeginCommandBuffer); D(vkEndCommandBuffer); D(vkCmdPipelineBarrier); D(vkCmdClearColorImage); D(vkGetDeviceQueue); D(vkQueueSubmit); D(vkQueueWaitIdle);
  VkNativeBufferANDROID nb = {VK_STRUCTURE_TYPE_NATIVE_BUFFER_ANDROID, .handle = bh, .stride = st, .format = 1, .usage = us};
  VkImageCreateInfo ii = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, &nb, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {828, 1792, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = 1, .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT};
  VkImage im; D(vkBindImageMemory2); D(vkDestroyImage); D(vkGetImageMemoryRequirements);
  for (int k = 0; k < 50; k++) { VK(vkCreateImage(dev, &ii, 0, &im)); vkDestroyImage(dev, im, 0); }
  if (getenv("DEFERRED")) {
    /* swapchain image: created without a buffer, which comes with the bind */
    VkImageSwapchainCreateInfoKHR sc = {VK_STRUCTURE_TYPE_IMAGE_SWAPCHAIN_CREATE_INFO_KHR, 0, (VkSwapchainKHR)(uintptr_t)0x1234}; VkFormat vf[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB};
    VkImageFormatListCreateInfo fl = {VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO, &sc, 2, vf}; ii.pNext = &fl; ii.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    VkBindImageMemoryInfo bm = {VK_STRUCTURE_TYPE_BIND_IMAGE_MEMORY_INFO, &nb};
    VK(vkCreateImage(dev, &ii, 0, &im)); vkDestroyImage(dev, im, 0); /* never bound */
    for (int k = 0; k < 50; k++) { VK(vkCreateImage(dev, &ii, 0, &im)); bm.image = im; VK(vkBindImageMemory2(dev, 1, &bm)); if (k < 49) vkDestroyImage(dev, im, 0); }
  } else VK(vkCreateImage(dev, &ii, 0, &im));
  VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, im, &mr); printf("%s image OK, %llu bytes, stride %d\n", getenv("DEFERRED") ? "swapchain" : "native buffer", (unsigned long long)mr.size, st);
  VkQueue q; vkGetDeviceQueue(dev, 0, 0, &q); VkCommandPool cp; VkCommandPoolCreateInfo ci = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; VK(vkCreateCommandPool(dev, &ci, 0, &cp));
  VkCommandBuffer cb; VkCommandBufferAllocateInfo ca = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cp, .commandBufferCount = 1}; VK(vkAllocateCommandBuffers(dev, &ca, &cb));
  VkCommandBufferBeginInfo bi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; VK(vkBeginCommandBuffer(cb, &bi)); VkImageSubresourceRange sr = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  VkImageMemoryBarrier b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .newLayout = VK_IMAGE_LAYOUT_GENERAL, .image = im, .subresourceRange = sr}; vkCmdPipelineBarrier(cb, 1, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, 0, 0, 0, 1, &b);
  VkClearColorValue c = {.float32 = {1, 0, 1, 1}}; vkCmdClearColorImage(cb, im, VK_IMAGE_LAYOUT_GENERAL, &c, 1, &sr); VK(vkEndCommandBuffer(cb)); VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb}; VK(vkQueueSubmit(q, 1, &si, 0)); VK(vkQueueWaitIdle(q));
  unsigned char *v; ((gralloc_module_t *)gm)->lock((void *)gm, bh, GRALLOC_USAGE_SW_READ_OFTEN, 0, 0, 828, 1792, (void **)&v); unsigned char *p = v + 900 * st * 4 + 1600; printf("pixel %d,%d,%d,%d %s\n", p[0], p[1], p[2], p[3], p[0] == 255 && !p[1] && p[2] == 255 ? "PASS" : "FAIL"); return 0; }
