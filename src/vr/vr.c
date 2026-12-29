// VR through OpenXR (vr.h). The runtime (SteamVR, Monado, ...) is loaded by its manifest as Khronos' loader does it, so
// that the game needs no library of its own for it. bgfx draws into pictures of ours, which are copied to the runtime's.
#include "vr/vr.h"
#ifdef RE_VR
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL_atomic.h>
#include <SDL3/SDL_loadso.h>
#include <bgfx/c99/bgfx.h>
#include "vulkan-local/vulkan_core.h"
#define XR_NO_PROTOTYPES
#define XR_USE_GRAPHICS_API_VULKAN
#ifdef __ANDROID__
#define XR_USE_PLATFORM_ANDROID
#include <jni.h>
#endif
#include "openxr/openxr.h"
#include "openxr/openxr_platform.h"
#include "openxr/openxr_loader_negotiation.h"

#include "bgfx_glue/modern.h"
#include "craft/craft_fn.h"
#include "main/camera.h"
#include "main/game.h"
#include "main/viewport.h"
#include "pc/option_pages.h"
#include "re/globals.h"
#include "vr/vk_hooks.h"
#include "vr/vr_keys.h"
#include "vr/vr_pad.h"
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#endif

#define UNITS_PER_METRE 0.032f     // the ships' models: an X-wing is 12.5 m long
#define COCKPIT_SCALE   11.0f      // the cockpits' models are larger than that by as much: the panel is 0.7 to 1 m away
#define STAND_BACK      1.8f       // how much farther behind the ship than the game's camera
#define HUD_DISTANCE    8.0f       // metres ahead
#define MENU_DISTANCE   2.0f       // while paused
#define ROOM_TEXT       2.5f       // mission select and hangar
#define BRIDGE_SCALE    56.0f      // their units for one of a mission's: here the game's camera is as high as eyes are
#define HANGAR_SCALE    18.8f      // the X-wing is 7.5 long, a pilot 1.02 tall
#define SCREEN_DISTANCE 2.5f
#define SCREEN_WIDTH    3.4f
#define BEAM_WIDTH      0.008f     // the laser pointer
#define DOT_SIZE        0.035f
#define KEYS_DISTANCE   2.2f       // the keyboard, before the lower half of the screen
#define KEYS_WIDTH      2.0f
#define KEYS_HEIGHT     (KEYS_WIDTH * KEYS_H / KEYS_W)
#define KEYS_MIDDLE     -0.7f
enum { SCREEN_W = 1440, SCREEN_H = 1080 };

#define XR_FUNCTIONS(X) \
    X(CreateInstance) X(DestroyInstance) X(GetInstanceProperties) X(GetSystem) X(EnumerateViewConfigurationViews) \
    X(GetVulkanInstanceExtensionsKHR) X(GetVulkanDeviceExtensionsKHR) X(GetVulkanGraphicsDeviceKHR) \
    X(GetVulkanGraphicsRequirementsKHR) X(CreateSession) X(DestroySession) X(BeginSession) X(EndSession) X(PollEvent) \
    X(CreateReferenceSpace) X(DestroySpace) X(EnumerateSwapchainFormats) X(CreateSwapchain) X(EnumerateSwapchainImages) \
    X(AcquireSwapchainImage) X(WaitSwapchainImage) X(ReleaseSwapchainImage) X(WaitFrame) X(BeginFrame) X(EndFrame) \
    X(LocateViews) X(LocateSpace)
#define X(name) static PFN_xr##name xr_##name;
XR_FUNCTIONS(X)
#undef X
#define VK_FUNCTIONS(X) \
    X(GetPhysicalDeviceMemoryProperties) X(CreateImage) X(DestroyImage) X(GetImageMemoryRequirements) X(AllocateMemory) \
    X(FreeMemory) X(BindImageMemory) X(CreateCommandPool) X(DestroyCommandPool) X(AllocateCommandBuffers) X(BeginCommandBuffer) \
    X(EndCommandBuffer) X(CmdPipelineBarrier) X(CmdCopyImage) X(CreateBuffer) X(DestroyBuffer) X(GetBufferMemoryRequirements) X(BindBufferMemory) X(MapMemory) X(CmdCopyBufferToImage) X(CreateFence) X(DestroyFence) X(WaitForFences) X(ResetFences) \
    X(QueueSubmit) X(DeviceWaitIdle)
#define X(name) static PFN_vk##name vk_##name;
VK_FUNCTIONS(X)
#undef X

static int s_asked;                               // -vr
static SDL_SharedObject* s_library;
static PFN_xrGetInstanceProcAddr s_getXr;
static PFN_vkGetInstanceProcAddr s_getVk;
static XrInstance s_instance;
static XrSystemId s_system;
static XrSession s_session;
static XrSpace s_room, s_local, s_headSpace;      // the headset's own; the same with our "ahead" (Forward); the head
static VkInstance s_vkInstance;
static VkPhysicalDevice s_physical;
static VkDevice s_device;
static VkQueue s_queue;
static u32 s_family;
static VkCommandPool s_pool;
enum { COPIES = 4 };
static VkCommandBuffer s_copy[COPIES];
static VkFence s_copyDone[COPIES];
static u32 s_nextCopy;

typedef struct Picture {
    XrSwapchain chain;
    XrSwapchainImageVulkanKHR images[8];
    u32 count, w, h;
    VkImage ours;
    VkDeviceMemory memory;
    bgfx_texture_handle_t texture;
    bgfx_frame_buffer_handle_t target;
} Picture;
static Picture s_pictures[VR_PICTURES];
static u32 s_eyeW, s_eyeH;

static volatile int s_running;                    // the session has begun
static int s_open;                                // between xrBeginFrame and xrEndFrame
static XrFrameState s_frame;
static XrView s_views[2];
static ModernEye s_eyes[2];
static HalMatrix s_headCockpit;                   // the same in the cockpit's units
static HalMatrix s_head;                          // the head's place in the ship's camera, in the game's axes and units
static f32 s_fovDeg;                              // of the game's kind, that holds what both eyes see
static int s_posed;
static int s_forward;                             // take "ahead" from the head at the next frame
static XrTime s_forwardFrom;                      // not before
static f32 s_units = UNITS_PER_METRE;

static int Ok(XrResult r, const char* what)
{
    if (XR_SUCCEEDED(r))
        return 1;
    re_Log("vr: %s failed: %d", what, (int)r);
    return 0;
}

// ---- the runtime ----

void vr_FromCommandLine(const char* line)
{
    const char* p = line ? strstr(line, "-vr") : NULL;
    s_asked = p && (p[3] == 0 || p[3] == ' ' || p[3] == '"');
}

static char* ReadText(const char* path)
{
    FILE* f = path && *path ? fopen(path, "rb") : NULL;
    if (!f)
        return NULL;
    char* text = calloc(1, 0x10000);
    if (text && !fread(text, 1, 0xffff, f)) {
        free(text);
        text = NULL;
    }
    fclose(f);
    return text;
}

#ifdef _WIN32
// The installed runtimes that are not the active one, in the registry's order: a value's name is a manifest, its number 0
// unless it is turned off. An empty path: no more.
static void OtherRuntime(int which, const char* active, char path[1024])
{
    HKEY key;
    path[0] = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Khronos\\OpenXR\\1\\AvailableRuntimes", 0, KEY_READ, &key) != 0)
        return;
    for (DWORD i = 0;; i++) {
        char name[1024];
        DWORD off = 0, type = 0, length = sizeof name, size = sizeof off;
        const LSTATUS r = RegEnumValueA(key, i, name, &length, NULL, &type, (BYTE*)&off, &size);
        if (r == ERROR_MORE_DATA)
            continue;
        if (r != 0)
            break;
        if (type == REG_DWORD && !off && _stricmp(name, active) != 0 && --which == 0) {
            snprintf(path, 1024, "%s", name);
            break;
        }
    }
    RegCloseKey(key);
}
#endif

// The manifest of a runtime: a JSON file with the "library_path". 0: the active one. From 1 on, on Windows, the others that
// are installed; an empty path: no more.
static char* Manifest(int which, char path[1024])
{
    const char* env = getenv("XR_RUNTIME_JSON");
    path[0] = 0;
    if (which && env)                             // this one or none
        return NULL;
    if (env) {
        snprintf(path, 1024, "%s", env);
        return ReadText(path);
    }
#ifdef _WIN32
    DWORD size = 1024;
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Khronos\\OpenXR\\1", 0, KEY_READ, &key) == 0) {
        if (RegQueryValueExA(key, "ActiveRuntime", NULL, NULL, (BYTE*)path, &size) != 0)
            path[0] = 0;
        RegCloseKey(key);
    }
    if (which) {
        char active[1024];
        snprintf(active, sizeof active, "%s", path);
        OtherRuntime(which, active, path);
    }
    return ReadText(path);
#elif defined(__ANDROID__)
    if (which)
        return NULL;
    static const char* const parts[] = {"/product", "/odm", "/oem", "/vendor", "/system"};
    static const char* const names[] = {"active_runtime.arm64-v8a.json", "active_runtime.json"};
    for (u32 i = 0; i < sizeof parts / sizeof *parts; i++)
        for (int k = 0; k < 2; k++) {
            snprintf(path, 1024, "%s/etc/openxr/1/%s", parts[i], names[k]);
            char* text = ReadText(path);
            if (text)
                return text;
        }
    return NULL;
#else
    if (which)
        return NULL;
    const char *config = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    char own[900];
    snprintf(own, sizeof own, config && *config ? "%s" : "%s/.config", config && *config ? config : home ? home : "");
    const char* const dirs[] = {own, "/etc/xdg", "/usr/local/etc/xdg", "/etc", "/usr/local/share", "/usr/share"};
    static const char* const names[] = {"active_runtime.x86_64.json", "active_runtime.json"};
    for (u32 i = 0; i < sizeof dirs / sizeof *dirs; i++)
        for (int k = 0; k < 2; k++) {
            snprintf(path, 1024, "%s/openxr/1/%s", dirs[i], names[k]);
            char* text = ReadText(path);
            if (text)
                return text;
        }
    return NULL;
#endif
}

static int Wanted(void)
{
    const char* env = getenv("RE_VR");
    if (env)
        return atoi(env) != 0;
    DWORD v;
    if (option_Load("VR", REG_DWORD, &v, sizeof v))
        return v != 0 || s_asked;
#ifdef __ANDROID__
    char path[1024];
    char* text = Manifest(0, path);               // only a headset has one
    free(text);
    return text != NULL;
#else
    return s_asked;
#endif
}

static int LoadRuntime(const char* path, char* text)      // frees the text
{
    char library[2048] = "";
    const char* p = text ? strstr(text, "\"library_path\"") : NULL;
    if (p && (p = strchr(p + 14, ':')) && (p = strchr(p, '"'))) {
        char file[1024];
        u32 n = 0;
        for (p++; *p && *p != '"' && n < sizeof file - 1; p++) {
            if (*p == '\\' && p[1])
                p++;
            file[n++] = *p;
        }
        file[n] = 0;
        const int absolute = file[0] == '/' || file[0] == '\\' || (file[0] && file[1] == ':');
        const char* slash = strrchr(path, '/');
        const char* back = strrchr(path, '\\');
        if (back > slash)
            slash = back;
        if (!absolute && slash && (strchr(file, '/') || strchr(file, '\\')))    // beside the manifest
            snprintf(library, sizeof library, "%.*s%s", (int)(slash - path + 1), path, file);
        else
            snprintf(library, sizeof library, "%s", file);
    }
    free(text);
    if (!library[0]) {
        if (path[0])
            re_Log("vr: %s names no OpenXR runtime", path);
        else
            re_Log("vr: no OpenXR runtime is set up on this computer (SteamVR sets itself up in its settings)");
        return 0;
    }
    s_library = SDL_LoadObject(library);
    PFN_xrNegotiateLoaderRuntimeInterface negotiate =
        s_library ? (PFN_xrNegotiateLoaderRuntimeInterface)SDL_LoadFunction(s_library, "xrNegotiateLoaderRuntimeInterface") : NULL;
    XrNegotiateLoaderInfo info = {XR_LOADER_INTERFACE_STRUCT_LOADER_INFO, XR_LOADER_INFO_STRUCT_VERSION, sizeof info,
                                  1, XR_CURRENT_LOADER_RUNTIME_VERSION, XR_MAKE_VERSION(1, 0, 0), XR_MAKE_VERSION(1, 0x3ff, 0xfff)};
    XrNegotiateRuntimeRequest request = {XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST, XR_RUNTIME_INFO_STRUCT_VERSION, sizeof request};
    if (!negotiate || !XR_SUCCEEDED(negotiate(&info, &request)) || !request.getInstanceProcAddr) {
        re_Log("vr: %s could not be loaded %s", library, SDL_GetError());
        return 0;
    }
    s_getXr = request.getInstanceProcAddr;
    return 1;
}

static u32 Split(char* list, const char** out, u32 max)     // "A B C"
{
    u32 n = 0;
    for (char* p = strtok(list, " "); p && n < max; p = strtok(NULL, " "))
        out[n++] = p;
    return n;
}

static u32 InstanceExtensions(const char** out, u32 max)
{
    static char list[4096];
    u32 n = 0;
    return Ok(xr_GetVulkanInstanceExtensionsKHR(s_instance, s_system, sizeof list, &n, list), "Vulkan's instance") ?
        Split(list, out, max) : 0;
}
static u32 DeviceExtensions(const char** out, u32 max)
{
    static char list[4096];
    u32 n = 0;
    return Ok(xr_GetVulkanDeviceExtensionsKHR(s_instance, s_system, sizeof list, &n, list), "Vulkan's device") ?
        Split(list, out, max) : 0;
}
static void* PhysicalDevice(void* get, void* instance)
{
    s_getVk = (PFN_vkGetInstanceProcAddr)get;
    VkPhysicalDevice device = VK_NULL_HANDLE;
    Ok(xr_GetVulkanGraphicsDeviceKHR(s_instance, s_system, (VkInstance)instance, &device), "the graphics card");
    return device;
}
static void Ready(void* instance, void* physical, void* device, u32 family, void* queue)
{
    s_vkInstance = instance;
    s_physical = physical;
    s_device = device;
    s_family = family;
    s_queue = queue;
}

static int Offered(const char* extension)
{
    PFN_xrEnumerateInstanceExtensionProperties list = NULL;
    XrExtensionProperties all[128];
    u32 n = 0;
    if (!XR_SUCCEEDED(s_getXr(XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties", (PFN_xrVoidFunction*)&list)) || !list)
        return 0;
    for (u32 i = 0; i < 128; i++)
        all[i] = (XrExtensionProperties){XR_TYPE_EXTENSION_PROPERTIES};
    if (!XR_SUCCEEDED(list(NULL, 0, &n, NULL)) || n > 128 || !XR_SUCCEEDED(list(NULL, 128, &n, all)))
        return 0;
    for (u32 i = 0; i < n; i++)
        if (!strcmp(all[i].extensionName, extension))
            return 1;
    return 0;
}

static int s_offers;                              // the runtime knows the Steam Frame's controllers

static int StartRuntime(void)                     // the loaded one: has it a headset?
{
#define X(name) xr_##name = NULL;                 // not those of a runtime tried before
    XR_FUNCTIONS(X)
#undef X
    PFN_xrCreateInstance create = NULL;
    s_getXr(XR_NULL_HANDLE, "xrCreateInstance", (PFN_xrVoidFunction*)&create);
    const char* extensions[4] = {XR_KHR_VULKAN_ENABLE_EXTENSION_NAME};
    u32 used = 1;
    if (Offered(vrpad_Extension()))
        extensions[used++] = vrpad_Extension();
    XrInstanceCreateInfo info = {XR_TYPE_INSTANCE_CREATE_INFO};
#ifdef __ANDROID__
    JavaVM* vm = NULL;
    JNIEnv* env = SDL_GetAndroidJNIEnv();
    const jobject app = SDL_GetAndroidActivity();
    if (env)
        (*env)->GetJavaVM(env, &vm);
    PFN_xrInitializeLoaderKHR start = NULL;       // what the usual loader passes on to the runtime
    const XrLoaderInitInfoAndroidKHR loader = {XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR, NULL, vm, app};
    if (XR_SUCCEEDED(s_getXr(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction*)&start)) && start)
        Ok(start((const XrLoaderInitInfoBaseHeaderKHR*)&loader), "xrInitializeLoaderKHR");
    const XrInstanceCreateInfoAndroidKHR android = {XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR, NULL, vm, app};
    if (Offered(XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME)) {
        extensions[used++] = XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME;
        info.next = &android;
    }
#endif
    info.enabledExtensionCount = used;
    info.enabledExtensionNames = extensions;
    info.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
    strcpy(info.applicationInfo.applicationName, "Rogue Squadron 3D");
    if (!create || !Ok(create(&info, &s_instance), "xrCreateInstance"))
        goto fail;
#define X(name) \
    if (!XR_SUCCEEDED(s_getXr(s_instance, "xr" #name, (PFN_xrVoidFunction*)&xr_##name))) { \
        re_Log("vr: the runtime has no xr" #name); \
        goto fail; \
    }
    XR_FUNCTIONS(X)
#undef X
    XrSystemGetInfo want = {XR_TYPE_SYSTEM_GET_INFO, NULL, XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY};
    XrGraphicsRequirementsVulkanKHR needs = {XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN_KHR};
    XrViewConfigurationView views[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
    u32 n = 0;
    if (!Ok(xr_GetSystem(s_instance, &want, &s_system), "a headset") ||
        !Ok(xr_GetVulkanGraphicsRequirementsKHR(s_instance, s_system, &needs), "Vulkan") ||
        !Ok(xr_EnumerateViewConfigurationViews(s_instance, s_system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &n, views),
            "two eyes"))
        goto fail;
    s_eyeW = views[0].recommendedImageRectWidth & ~1u;
    s_eyeH = views[0].recommendedImageRectHeight & ~1u;
    XrInstanceProperties runtime = {XR_TYPE_INSTANCE_PROPERTIES};
    xr_GetInstanceProperties(s_instance, &runtime);
    re_Log("vr: %s, %ux%u for each eye", runtime.runtimeName, s_eyeW, s_eyeH);
    DWORD scale;
    s_units = option_Load("VRScale", REG_DWORD, &scale, sizeof scale) && scale >= 10 && scale <= 1000 ?
        UNITS_PER_METRE * 100.0f / (f32)scale : UNITS_PER_METRE;          // percent: 200, the world is twice as large
    s_offers = used > 1 && !strcmp(extensions[1], vrpad_Extension());
    re_vkHooks = (re_VkHooks){InstanceExtensions, PhysicalDevice, DeviceExtensions, Ready};
    return 1;
fail:
    vr_End();
    return 0;
}

// The active runtime can be another headset's (Virtual Desktop's, say, with a headset that SteamVR runs): then the other
// installed ones are asked too.
int vr_Prepare(void)
{
    if (!Wanted())
        return 0;
    for (int which = 0;; which++) {
        char path[1024];
        char* text = Manifest(which, path);
        if (which && !path[0])
            return 0;
        if (which)
            re_Log("vr: trying %s", path);
        if (LoadRuntime(path, text) && StartRuntime())
            return 1;
    }
}

// ---- pictures ----

static VkImageMemoryBarrier Barrier(VkImage image, VkImageLayout from, VkImageLayout to, VkAccessFlags before, VkAccessFlags after)
{
    return (VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, NULL, before, after, from, to, VK_QUEUE_FAMILY_IGNORED,
                                  VK_QUEUE_FAMILY_IGNORED, image, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
}

static int MakePicture(Picture* p, u32 w, u32 h, int64_t format)
{
    p->w = w;
    p->h = h;
    XrSwapchainCreateInfo info = {XR_TYPE_SWAPCHAIN_CREATE_INFO};
    info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    info.format = format;
    info.sampleCount = info.faceCount = info.arraySize = info.mipCount = 1;
    info.width = w;
    info.height = h;
    if (!Ok(xr_CreateSwapchain(s_session, &info, &p->chain), "xrCreateSwapchain"))
        return 0;
    for (u32 i = 0; i < 8; i++)
        p->images[i] = (XrSwapchainImageVulkanKHR){XR_TYPE_SWAPCHAIN_IMAGE_VULKAN_KHR};
    if (!Ok(xr_EnumerateSwapchainImages(p->chain, 8, &p->count, (XrSwapchainImageBaseHeader*)p->images), "the headset's pictures"))
        return 0;

    const VkImageCreateInfo image = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    if (vk_CreateImage(s_device, &image, NULL, &p->ours) != VK_SUCCESS)
        return 0;
    VkMemoryRequirements needs;
    VkPhysicalDeviceMemoryProperties kinds;
    vk_GetImageMemoryRequirements(s_device, p->ours, &needs);
    vk_GetPhysicalDeviceMemoryProperties(s_physical, &kinds);
    VkMemoryAllocateInfo memory = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, NULL, needs.size, 0};
    while (memory.memoryTypeIndex < kinds.memoryTypeCount &&
           (!(needs.memoryTypeBits & 1u << memory.memoryTypeIndex) ||
            !(kinds.memoryTypes[memory.memoryTypeIndex].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)))
        memory.memoryTypeIndex++;
    if (memory.memoryTypeIndex == kinds.memoryTypeCount || vk_AllocateMemory(s_device, &memory, NULL, &p->memory) != VK_SUCCESS ||
        vk_BindImageMemory(s_device, p->ours, p->memory, 0) != VK_SUCCESS)
        return 0;
    p->texture = bgfx_create_texture_2d((u16)w, (u16)h, false, 1, BGFX_TEXTURE_FORMAT_RGBA8,
                                        BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, NULL, (uint64_t)(uintptr_t)p->ours);
    p->target = bgfx_create_frame_buffer_from_handles(1, &p->texture, false);
    return 1;
}

u16 vr_Target(int picture, u16* w, u16* h)
{
    *w = (u16)s_pictures[picture].w;
    *h = (u16)s_pictures[picture].h;
    return s_pictures[picture].target.idx;
}

typedef struct Drawn {
    XrSwapchain chain;
    XrSwapchainImageVulkanKHR images[8];
    VkBuffer buffer;
    VkDeviceMemory memory;
    void* pixels;
    u32 w, h;
} Drawn;
static Drawn s_spots, s_keys;                     // the laser pointer, the keyboard
static Drawn s_shades;                            // black, from clear to solid: Surround
enum { SHADE = 8, SHADES = 32 };
static int s_haveSpots, s_haveKeys, s_haveShades, s_keysSent;
static u32 Surround(XrCompositionLayerQuad out[9]);
static void MakeMenuPictures(int64_t format);
static int MakePictures(void)
{
    int64_t formats[64];
    u32 n = 0;
    if (!Ok(xr_EnumerateSwapchainFormats(s_session, 64, &n, formats), "the headset's formats"))
        return 0;
    int64_t format = 0;                               // the bytes are copied: with "sRGB" the runtime takes them for what they are
    for (u32 i = 0; i < n; i++)
        if (formats[i] == VK_FORMAT_R8G8B8A8_SRGB || (formats[i] == VK_FORMAT_R8G8B8A8_UNORM && !format))
            format = formats[i];
    if (!format) {
        re_Log("vr: the headset takes no 8-bit RGBA pictures");
        return 0;
    }
    const VkCommandPoolCreateInfo pool = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, NULL, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, s_family};
    if (vk_CreateCommandPool(s_device, &pool, NULL, &s_pool) != VK_SUCCESS)
        return 0;
    const VkCommandBufferAllocateInfo buffers = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, NULL, s_pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, COPIES};
    if (vk_AllocateCommandBuffers(s_device, &buffers, s_copy) != VK_SUCCESS)
        return 0;
    const VkFenceCreateInfo fence = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, NULL, VK_FENCE_CREATE_SIGNALED_BIT};
    for (int i = 0; i < COPIES; i++)
        if (vk_CreateFence(s_device, &fence, NULL, &s_copyDone[i]) != VK_SUCCESS)
            return 0;
    MakeMenuPictures(format);
    return MakePicture(&s_pictures[VR_LEFT], s_eyeW, s_eyeH, format) && MakePicture(&s_pictures[VR_RIGHT], s_eyeW, s_eyeH, format) &&
           MakePicture(&s_pictures[VR_SCREEN], SCREEN_W, SCREEN_H, format);
}

// Our pictures first..last into the runtime's next ones.
static int CopyPictures(int first, int last)
{
    const u32 k = s_nextCopy++ % COPIES;
    vk_WaitForFences(s_device, 1, &s_copyDone[k], VK_TRUE, UINT64_MAX);
    const VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, NULL, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vk_BeginCommandBuffer(s_copy[k], &begin);
    int ok = 1;
    for (int i = first; i <= last; i++) {
        Picture* p = &s_pictures[i];
        u32 image = 0;
        const XrSwapchainImageWaitInfo wait = {XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, NULL, XR_INFINITE_DURATION};
        if (!Ok(xr_AcquireSwapchainImage(p->chain, NULL, &image), "xrAcquireSwapchainImage") ||
            !Ok(xr_WaitSwapchainImage(p->chain, &wait), "xrWaitSwapchainImage")) {
            ok = 0;
            break;
        }
        const VkImage to = p->images[image].image;
        // bgfx leaves its pictures that came from outside in the layout "general"
        VkImageMemoryBarrier in[2] = {
            Barrier(p->ours, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT),
            Barrier(to, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT)};
        vk_CmdPipelineBarrier(s_copy[k], VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 2, in);
        const VkImageCopy all = {{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {p->w, p->h, 1}};
        vk_CmdCopyImage(s_copy[k], p->ours, VK_IMAGE_LAYOUT_GENERAL, to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &all);
        const VkImageMemoryBarrier out = Barrier(to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                                 VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT);
        vk_CmdPipelineBarrier(s_copy[k], VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &out);
    }
    vk_EndCommandBuffer(s_copy[k]);
    if (ok) {
        vk_ResetFences(s_device, 1, &s_copyDone[k]);
        const VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &s_copy[k]};
        ok = vk_QueueSubmit(s_queue, 1, &submit, s_copyDone[k]) == VK_SUCCESS;
        // On the Steam Frame the headset does not wait for the copy: now and then it showed what the picture held before,
        // a frame of some time ago.
        if (ok && vr_Alone())
            vk_WaitForFences(s_device, 1, &s_copyDone[k], VK_TRUE, UINT64_MAX);
    }
    for (int i = first; i <= last; i++)
        xr_ReleaseSwapchainImage(s_pictures[i].chain, NULL);
    return ok;
}

// ---- the laser pointer: a beam from the controller and a dot on the menus' screen, two pictures side by side that never change ----

enum { SPOT = 64 };
static struct { int beam, hit; XrVector3f from, to; } s_laser;
static SDL_AtomicInt s_pointer;                   // for the game's thread: x | y << 14 | there << 28 | pressed << 29
static volatile u32 s_pointerAsked;               // when the menus asked for it last
static volatile int s_padWait;
static f32 s_aspect = 4.0f / 3.0f;                // of the screen, as it was shown last
static int s_onScreen;                            // it was shown last
static struct { int kind; f32 scale, rects, text, grown; } s_shown = {-1, 1.0f, 1.0f, HUD_DISTANCE, 1.0f};   // until the next frame is made
static volatile u32 s_pointerReads;

static u8 Srgb(f32 v) { return (u8)(255.0f * (v <= 0.0031308f ? 12.92f * v : 1.055f * powf(v, 1.0f / 2.4f) - 0.055f) + 0.5f); }

static void PaintSpots(u8* out, int linear)
{
    static const f32 colour[3] = {1.0f, 0.12f, 0.06f};
    for (int y = 0; y < SPOT; y++)
        for (int x = 0; x < 2 * SPOT; x++, out += 4) {
            const f32 u = ((f32)(x % SPOT) + 0.5f) / SPOT * 2 - 1, v = ((f32)y + 0.5f) / SPOT * 2 - 1;
            const f32 r = sqrtf(u * u + v * v);
            f32 a, white;
            if (x < SPOT) {                       // the dot
                a = fminf(fmaxf((0.9f - r) * 8, 0.0f), 1.0f);
                white = fminf(fmaxf((0.5f - r) * 8, 0.0f), 1.0f);
            } else {                              // the beam, its far end on top
                a = fmaxf(1 - u * u * 1.1f, 0.0f) * (0.45f + 0.2f * v);
                white = 0;
            }
            for (int i = 0; i < 3; i++) {         // the colours are multiplied by the alpha already
                const f32 c = a * (colour[i] + (1 - colour[i]) * white);
                out[i] = linear ? (u8)(255 * c + 0.5f) : Srgb(c);
            }
            out[3] = (u8)(255 * a + 0.5f);
        }
}

// A picture that is painted here now and then, not by the graphics card.
static int MakeDrawn(Drawn* d, u32 w, u32 h, int64_t format, int once)
{
    XrSwapchainCreateInfo info = {XR_TYPE_SWAPCHAIN_CREATE_INFO};
    info.createFlags = once ? XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT : 0;
    info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    info.format = format;
    info.sampleCount = info.faceCount = info.arraySize = info.mipCount = 1;
    info.width = d->w = w;
    info.height = d->h = h;
    if (!once || !XR_SUCCEEDED(xr_CreateSwapchain(s_session, &info, &d->chain))) {      // not every runtime has the static kind
        info.createFlags = 0;
        if (!Ok(xr_CreateSwapchain(s_session, &info, &d->chain), "a picture for the menus")) {
            d->chain = XR_NULL_HANDLE;
            return 0;
        }
    }
    for (int i = 0; i < 8; i++)
        d->images[i] = (XrSwapchainImageVulkanKHR){XR_TYPE_SWAPCHAIN_IMAGE_VULKAN_KHR};
    u32 n = 0;
    const VkBufferCreateInfo bytes = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = w * h * 4, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    if (!Ok(xr_EnumerateSwapchainImages(d->chain, 8, &n, (XrSwapchainImageBaseHeader*)d->images), "its images") ||
        vk_CreateBuffer(s_device, &bytes, NULL, &d->buffer) != VK_SUCCESS)
        return 0;
    const VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    VkMemoryRequirements needs;
    VkPhysicalDeviceMemoryProperties kinds;
    vk_GetBufferMemoryRequirements(s_device, d->buffer, &needs);
    vk_GetPhysicalDeviceMemoryProperties(s_physical, &kinds);
    VkMemoryAllocateInfo a = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, NULL, needs.size, 0};
    while (a.memoryTypeIndex < kinds.memoryTypeCount &&
           (!(needs.memoryTypeBits & 1u << a.memoryTypeIndex) || (kinds.memoryTypes[a.memoryTypeIndex].propertyFlags & wanted) != wanted))
        a.memoryTypeIndex++;
    return a.memoryTypeIndex < kinds.memoryTypeCount && vk_AllocateMemory(s_device, &a, NULL, &d->memory) == VK_SUCCESS &&
           vk_BindBufferMemory(s_device, d->buffer, d->memory, 0) == VK_SUCCESS &&
           vk_MapMemory(s_device, d->memory, 0, VK_WHOLE_SIZE, 0, &d->pixels) == VK_SUCCESS;
}

static int SendDrawn(Drawn* d)                    // d->pixels to the headset; waits for it
{
    u32 image = 0;
    const XrSwapchainImageWaitInfo wait = {XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, NULL, XR_INFINITE_DURATION};
    if (!Ok(xr_AcquireSwapchainImage(d->chain, NULL, &image), "xrAcquireSwapchainImage"))
        return 0;
    int ok = Ok(xr_WaitSwapchainImage(d->chain, &wait), "xrWaitSwapchainImage");
    if (ok) {
        const u32 k = s_nextCopy++ % COPIES;
        const VkImage to = d->images[image].image;
        vk_WaitForFences(s_device, 1, &s_copyDone[k], VK_TRUE, UINT64_MAX);
        const VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, NULL, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        vk_BeginCommandBuffer(s_copy[k], &begin);
        const VkImageMemoryBarrier in = Barrier(to, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT);
        vk_CmdPipelineBarrier(s_copy[k], VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &in);
        const VkBufferImageCopy all = {0, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {d->w, d->h, 1}};
        vk_CmdCopyBufferToImage(s_copy[k], d->buffer, to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &all);
        const VkImageMemoryBarrier out = Barrier(to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                                 VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT);
        vk_CmdPipelineBarrier(s_copy[k], VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &out);
        vk_EndCommandBuffer(s_copy[k]);
        vk_ResetFences(s_device, 1, &s_copyDone[k]);
        const VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &s_copy[k]};
        ok = vk_QueueSubmit(s_queue, 1, &submit, s_copyDone[k]) == VK_SUCCESS;
        if (ok)
            vk_WaitForFences(s_device, 1, &s_copyDone[k], VK_TRUE, UINT64_MAX);
    }
    xr_ReleaseSwapchainImage(d->chain, NULL);
    return ok;
}

static void FreeDrawn(Drawn* d)                   // its chain goes with the session
{
    if (d->buffer)
        vk_DestroyBuffer(s_device, d->buffer, NULL);
    if (d->memory)
        vk_FreeMemory(s_device, d->memory, NULL);
    memset(d, 0, sizeof *d);
}

static void MakeMenuPictures(int64_t format)      // the menus work without them
{
    s_haveSpots = MakeDrawn(&s_spots, 2 * SPOT, SPOT, format, 1);
    if (s_haveSpots) {
        PaintSpots(s_spots.pixels, format != VK_FORMAT_R8G8B8A8_SRGB);
        s_haveSpots = SendDrawn(&s_spots);
    }
    s_haveShades = MakeDrawn(&s_shades, SHADES * SHADE, SHADE, format, 1);
    if (s_haveShades) {
        for (int i = 0; i < SHADES * SHADE * SHADE; i++)
            memcpy((u8*)s_shades.pixels + i * 4, (u8[4]){0, 0, 0, (u8)(i % (SHADES * SHADE) / SHADE * 255 / (SHADES - 1))}, 4);
        s_haveShades = SendDrawn(&s_shades);
    }
    s_haveKeys = MakeDrawn(&s_keys, KEYS_W, KEYS_H, format, 0);
    vrkeys_Repaint();
}

static XrVector3f Along(XrVector3f a, XrVector3f d, f32 t) { return (XrVector3f){a.x + d.x * t, a.y + d.y * t, a.z + d.z * t}; }
static f32 Dot3(XrVector3f a, XrVector3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Where the controller that pulled its trigger last points, and whether it is pulled.
static void Laser(void)
{
    static int hand = 1, down, was[2];
    static u32 reads;
    const int menus = s_onScreen && s_pointerAsked && (s32)(GetTickCount() - s_pointerAsked) < 300 && s_haveSpots;
    XrPosef pose;
    s_laser.beam = s_laser.hit = 0;
    int pressed = 0;
    for (int h = 0; h < 2; h++) {                 // a little play, so that it does not flutter
        const int now = vrpad_Pull(h) > (was[h] ? 0.35f : 0.6f);
        if (now && !was[h] && menus && !s_padWait) {
            down = pressed = 1;
            hand = h;
            reads = s_pointerReads;
        }
        was[h] = now;
    }
    if (!was[hand] && s_pointerReads - reads > 1)  // the menus are slower than a finger may be: not before they have seen it
        down = 0;
    int there = 0;
    if (menus && !s_padWait) {
        there = vrpad_Aim(hand, s_local, s_frame.predictedDisplayTime, &pose);
        if (!there && !down && vrpad_Aim(hand ^ 1, s_local, s_frame.predictedDisplayTime, &pose)) {
            hand ^= 1;
            there = 1;
        }
    }
    vrpad_KeepTriggers(there);
    if (!there) {
        down = 0;
        SDL_SetAtomicInt(&s_pointer, 0);
        return;
    }
    const XrQuaternionf q = pose.orientation;
    const XrVector3f d = {-2 * (q.x * q.z + q.w * q.y), -2 * (q.y * q.z - q.w * q.x), -(1 - 2 * (q.x * q.x + q.y * q.y))};
    if (vrkeys_Shown() && s_haveKeys) {
        const f32 k = d.z < -0.05f ? (-KEYS_DISTANCE - pose.position.z) / d.z : -1.0f;
        const XrVector3f on = Along(pose.position, d, k);
        const f32 kx = on.x / KEYS_WIDTH + 0.5f, ky = 0.5f - (on.y - KEYS_MIDDLE) / KEYS_HEIGHT;
        const int over = k > 0.0f && kx >= 0.0f && kx < 1.0f && ky >= 0.0f && ky < 1.0f;
        vrkeys_Point(over, kx, ky, was[hand]);
        s_laser.beam = 1;
        s_laser.hit = over;
        s_laser.from = Along(pose.position, d, 0.03f);
        s_laser.to = over ? on : Along(pose.position, d, 1.0f);
        SDL_SetAtomicInt(&s_pointer, down << 29);
        return;
    }
    const f32 t = d.z < -0.05f ? (-SCREEN_DISTANCE - pose.position.z) / d.z : -1.0f;
    const XrVector3f at = Along(pose.position, d, t);
    const f32 x = at.x / SCREEN_WIDTH + 0.5f, y = 0.5f - at.y * s_aspect / SCREEN_WIDTH;
    s_laser.beam = 1;
    s_laser.hit = t > 0.0f && x >= 0.0f && x < 1.0f && y >= 0.0f && y < 1.0f;
    s_laser.from = Along(pose.position, d, 0.03f);
    s_laser.to = s_laser.hit ? at : Along(pose.position, d, 1.0f);
    if (pressed && !s_laser.hit)                  // a press beside the screen does nothing, also when it moves there
        down = 0;
    SDL_SetAtomicInt(&s_pointer, s_laser.hit ? (int)(x * 16383) | (int)(y * 16383) << 14 | 1 << 28 | down << 29 : 0);
}

int vr_Pointer(f32* x, f32* y)
{
    s_pointerAsked = GetTickCount() | 1;
    const int p = vr_Running() ? SDL_GetAtomicInt(&s_pointer) : 0;
    s_pointerReads++;
    *x = (f32)(p & 16383) / 16383.0f;
    *y = (f32)(p >> 14 & 16383) / 16383.0f;
    return p >> 28 & 3;
}
void vr_PadWait(int on) { s_padWait = on; }

static XrCompositionLayerQuad Spot(int beam, XrPosef pose, f32 w, f32 h)
{
    return (XrCompositionLayerQuad){XR_TYPE_COMPOSITION_LAYER_QUAD, NULL, XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT, s_local,
                                    XR_EYE_VISIBILITY_BOTH, {s_spots.chain, {{beam ? SPOT : 0, 0}, {SPOT, SPOT}}, 0}, pose, {w, h}};
}

// The beam is a strip that turns its face to the head.
static int Beam(XrCompositionLayerQuad* out)
{
    const XrVector3f a = s_laser.from, b = s_laser.to, l = s_views[0].pose.position, r = s_views[1].pose.position;
    XrVector3f y = {b.x - a.x, b.y - a.y, b.z - a.z};
    const f32 len = sqrtf(Dot3(y, y));
    if (len < 0.05f)
        return 0;
    y = (XrVector3f){y.x / len, y.y / len, y.z / len};
    const XrVector3f mid = Along(a, y, len / 2);
    XrVector3f z = {(l.x + r.x) / 2 - a.x, (l.y + r.y) / 2 - a.y, (l.z + r.z) / 2 - a.z};
    z = Along(z, y, -Dot3(z, y));
    const f32 off = sqrtf(Dot3(z, z));
    if (off < 0.01f)
        return 0;
    z = (XrVector3f){z.x / off, z.y / off, z.z / off};
    const XrVector3f x = {y.y * z.z - y.z * z.y, y.z * z.x - y.x * z.z, y.x * z.y - y.y * z.x};
    XrQuaternionf q = {sqrtf(fmaxf(0, 1 + x.x - y.y - z.z)) / 2, sqrtf(fmaxf(0, 1 - x.x + y.y - z.z)) / 2,
                       sqrtf(fmaxf(0, 1 - x.x - y.y + z.z)) / 2, sqrtf(fmaxf(0, 1 + x.x + y.y + z.z)) / 2};
    if (q.w > 0.01f) {
        q.x = copysignf(q.x, y.z - z.y);
        q.y = copysignf(q.y, z.x - x.z);
        q.z = copysignf(q.z, x.y - y.x);
    } else if (q.x > 0.01f) {                     // half a turn: the signs from the other products
        q.y = copysignf(q.y, x.y + y.x);
        q.z = copysignf(q.z, z.x + x.z);
    } else {
        q.z = copysignf(q.z, y.z + z.y);
    }
    *out = Spot(1, (XrPosef){q, mid}, BEAM_WIDTH, len);
    return 1;
}

// ---- the session ----

int vr_Begin(void)
{
    if (!s_instance)
        return 0;
    if (!s_device || !s_getVk) {
        re_Log("vr: needs the renderer Vulkan");
        vr_End();
        return 0;
    }
#define X(name) \
    vk_##name = (PFN_vk##name)s_getVk(s_vkInstance, "vk" #name);
    VK_FUNCTIONS(X)
#undef X
    const XrGraphicsBindingVulkanKHR binding = {XR_TYPE_GRAPHICS_BINDING_VULKAN_KHR, NULL, s_vkInstance, s_physical, s_device, s_family, 0};
    const XrSessionCreateInfo info = {XR_TYPE_SESSION_CREATE_INFO, &binding, 0, s_system};
    XrReferenceSpaceCreateInfo space = {XR_TYPE_REFERENCE_SPACE_CREATE_INFO, NULL, XR_REFERENCE_SPACE_TYPE_LOCAL, {{0, 0, 0, 1}, {0, 0, 0}}};
    int ok = Ok(xr_CreateSession(s_instance, &info, &s_session), "xrCreateSession") &&
             Ok(xr_CreateReferenceSpace(s_session, &space, &s_room), "the room") &&
             Ok(xr_CreateReferenceSpace(s_session, &space, &s_local), "the room");
    s_forward = 1;
    s_forwardFrom = 0;
    space.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
    ok = ok && Ok(xr_CreateReferenceSpace(s_session, &space, &s_headSpace), "the head") && MakePictures();
    if (!ok)
        vr_End();
    else
        vrpad_Begin(s_getXr, s_instance, s_session, s_offers);
    return ok;
}

void vr_End(void)
{
    vrpad_End();
    s_running = s_open = s_posed = 0;
    if (s_device && vk_DeviceWaitIdle)
        vk_DeviceWaitIdle(s_device);
    for (int i = 0; i < VR_PICTURES; i++) {
        Picture* p = &s_pictures[i];
        if (p->memory) {
            bgfx_destroy_frame_buffer(p->target);
            bgfx_destroy_texture(p->texture);
            bgfx_frame(0);
            bgfx_frame(0);
            bgfx_frame(0);
            vk_DeviceWaitIdle(s_device);
        }
        if (p->ours)
            vk_DestroyImage(s_device, p->ours, NULL);
        if (p->memory)
            vk_FreeMemory(s_device, p->memory, NULL);
    }
    memset(s_pictures, 0, sizeof s_pictures);
    s_laser.beam = s_laser.hit = s_onScreen = 0;
    FreeDrawn(&s_spots);
    FreeDrawn(&s_keys);
    FreeDrawn(&s_shades);
    s_haveSpots = s_haveKeys = s_haveShades = s_keysSent = 0;
    SDL_SetAtomicInt(&s_pointer, 0);
    for (int i = 0; i < COPIES; i++)
        if (s_copyDone[i])
            vk_DestroyFence(s_device, s_copyDone[i], NULL);
    memset(s_copyDone, 0, sizeof s_copyDone);
    if (s_pool)
        vk_DestroyCommandPool(s_device, s_pool, NULL);
    s_pool = VK_NULL_HANDLE;
    if (s_session)
        xr_DestroySession(s_session);             // and what was made with it
    if (s_instance && xr_DestroyInstance)
        xr_DestroyInstance(s_instance);
    s_session = XR_NULL_HANDLE;
    s_instance = XR_NULL_HANDLE;
    s_device = VK_NULL_HANDLE;
    memset(&re_vkHooks, 0, sizeof re_vkHooks);
}

// ---- where the eyes are ----

// OpenXR's axes are right, up and back, in metres; the game's right, down and ahead.
static void Place(const XrPosef* pose, HalMatrix* m)
{
    const f32 x = pose->orientation.x, y = pose->orientation.y, z = pose->orientation.z, w = pose->orientation.w;
    const f32 r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y),
                      2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x),
                      2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)};
    static const f32 sign[3] = {1, -1, -1};
    for (int i = 0; i < 9; i++)
        m->m[i] = r[i] * sign[i / 3] * sign[i % 3];
    m->t.x = pose->position.x * s_units;
    m->t.y = -pose->position.y * s_units;
    m->t.z = -pose->position.z * s_units;
}

// The way back from a turned place, applied to the place b: inverse(a) * b.
static void Seen(const HalMatrix* a, const HalMatrix* b, HalMatrix* out)
{
    const f32 d[3] = {b->t.x - a->t.x, b->t.y - a->t.y, b->t.z - a->t.z};
    f32 t[3];
    for (int i = 0; i < 3; i++) {
        t[i] = a->m[i] * d[0] + a->m[3 + i] * d[1] + a->m[6 + i] * d[2];
        for (int j = 0; j < 3; j++)
            out->m[i * 3 + j] = a->m[i] * b->m[j] + a->m[3 + i] * b->m[3 + j] + a->m[6 + i] * b->m[6 + j];
    }
    out->t = (HalVec3){t[0], t[1], t[2]};
}

static void MakeEyes(const XrPosef* head)
{
    static const HalMatrix ship = {{1, 0, 0, 0, 1, 0, 0, 0, 1}, {0, 0, 0}};
    f32 wide = 0.1f, high = 0.1f;
    HalMatrix place;
    Place(head, &place);
    for (int e = 0; e < 2; e++) {
        const XrFovf* f = &s_views[e].fov;
        const f32 left = tanf(f->angleLeft), right = tanf(f->angleRight), top = -tanf(f->angleUp), bottom = -tanf(f->angleDown);
        HalMatrix eye, fromHead, fromShip;
        Place(&s_views[e].pose, &eye);
        Seen(&eye, &place, &fromHead);
        Seen(&eye, &ship, &fromShip);
        const f32 *m = fromHead.m, *s = fromShip.m;
        const f32 t[3] = {fromHead.t.x, fromHead.t.y, fromHead.t.z};
        const f32 u[3] = {fromShip.t.x / s_units, fromShip.t.y / s_units, fromShip.t.z / s_units};
        for (int j = 0; j < 4; j++) {
            const f32 x = j < 3 ? m[j] : t[0], y = j < 3 ? m[3 + j] : t[1], z = j < 3 ? m[6 + j] : t[2];
            s_eyes[e].world[0][j] = (2 * x - (right + left) * z) / (right - left);
            s_eyes[e].world[1][j] = (2 * y - (bottom + top) * z) / (bottom - top);
            s_eyes[e].world[2][j] = z;
            for (int i = 0; i < 3; i++)
                s_eyes[e].cockpit[i][j] = s_eyes[e].world[i][j] * (j == 3 ? COCKPIT_SCALE : 1.0f);
        }
        for (int j = 0; j < 4; j++) {
            const f32 x = j < 3 ? s[j] : u[0], y = j < 3 ? s[3 + j] : u[1], z = j < 3 ? s[6 + j] : u[2];
            s_eyes[e].hud[0][j] = (2 * x - (right + left) * z) / (right - left);
            s_eyes[e].hud[1][j] = (2 * y - (bottom + top) * z) / (bottom - top);
            s_eyes[e].hud[2][j] = z;
        }
        for (int k = 0; k < 4; k++) {     // the corners of its picture, from the head: an eye may be turned outwards
            const f32 x = k & 1 ? left : right, y = k & 2 ? top : bottom;
            const f32 z = fmaxf(m[2] * x + m[5] * y + m[8], 0.2f);
            wide = fmaxf(wide, fabsf(m[0] * x + m[3] * y + m[6]) / z);
            high = fmaxf(high, fabsf(m[1] * x + m[4] * y + m[7]) / z);
        }
    }
    static int told;
    if (!told++)
        for (int e = 0; e < 2; e++) {
            const XrView* v = &s_views[e];
            re_Log("vr: eye %d sees %.1f %.1f %.1f %.1f degrees, turned %.3f %.3f %.3f %.3f, at %.3f %.3f %.3f", e, v->fov.angleLeft * 57.29578f,
                   v->fov.angleRight * 57.29578f, v->fov.angleUp * 57.29578f, v->fov.angleDown * 57.29578f, v->pose.orientation.x,
                   v->pose.orientation.y, v->pose.orientation.z, v->pose.orientation.w, v->pose.position.x, v->pose.position.y, v->pose.position.z);
        }
    s_head = s_headCockpit = place;
    s_headCockpit.t.x *= COCKPIT_SCALE;
    s_headCockpit.t.y *= COCKPIT_SCALE;
    s_headCockpit.t.z *= COCKPIT_SCALE;
    // What the game leaves out must not be seen by an eye beside the head: a little more.
    const f32 most = fmaxf(high, wide / (g_halAspect > 0.1f ? g_halAspect : 1.3333334f)) * 1.08f;
    s_fovDeg = fminf(2.0f * atanf(most) * 57.29578f, 150.0f);
    s_posed = 1;
}

static void Events(void)
{
    XrEventDataBuffer event = {XR_TYPE_EVENT_DATA_BUFFER};
    while (xr_PollEvent(s_instance, &event) == XR_SUCCESS) {
        if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            const XrSessionState state = ((XrEventDataSessionStateChanged*)&event)->state;
            re_Log("vr: state %d", (int)state);
            static int away = 1;                  // the headset was off, or another program was seen
            if (state == XR_SESSION_STATE_FOCUSED) {
                s_forward |= away;
                away = 0;
            } else if (state != XR_SESSION_STATE_VISIBLE) {
                away = 1;
            }
            if (state == XR_SESSION_STATE_READY) {
                const XrSessionBeginInfo begin = {XR_TYPE_SESSION_BEGIN_INFO, NULL, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO};
                s_running = Ok(xr_BeginSession(s_session, &begin), "xrBeginSession");
            } else if (state == XR_SESSION_STATE_STOPPING) {
                s_running = s_posed = 0;
                xr_EndSession(s_session);
            } else if (state == XR_SESSION_STATE_EXITING || state == XR_SESSION_STATE_LOSS_PENDING) {
                s_running = s_posed = 0;          // the game goes on in its window
            }
        } else if (event.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING) {   // the player centred the view
            const XrEventDataReferenceSpaceChangePending* change = (void*)&event;
            if (change->referenceSpaceType == XR_REFERENCE_SPACE_TYPE_LOCAL) {
                s_forward = 1;
                s_forwardFrom = change->changeTime;
            }
        }
        event = (XrEventDataBuffer){XR_TYPE_EVENT_DATA_BUFFER};
    }
}

// The runtime's "ahead" may be anywhere, on SteamVR it belongs to the room: ours is where the player looks, and the ship's
// camera is where the head is.
static void Forward(void)
{
    XrSpaceLocation head = {XR_TYPE_SPACE_LOCATION};
    if (s_frame.predictedDisplayTime < s_forwardFrom ||
        !XR_SUCCEEDED(xr_LocateSpace(s_headSpace, s_room, s_frame.predictedDisplayTime, &head)) ||
        !(head.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT))
        return;
    const XrQuaternionf q = head.pose.orientation;
    const f32 turn = atan2f(2 * (q.x * q.z + q.w * q.y), 1 - 2 * (q.x * q.x + q.y * q.y));
    XrReferenceSpaceCreateInfo info = {XR_TYPE_REFERENCE_SPACE_CREATE_INFO, NULL, XR_REFERENCE_SPACE_TYPE_LOCAL,
                                       {{0, sinf(turn / 2), 0, cosf(turn / 2)}, {0, 0, 0}}};
    if (head.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)
        info.poseInReferenceSpace.position = head.pose.position;
    XrSpace space;
    if (!Ok(xr_CreateReferenceSpace(s_session, &info, &space), "the way ahead"))
        return;
    xr_DestroySpace(s_local);
    s_local = space;
    s_forward = 0;
    re_Log("vr: ahead is %d degrees from the room's", (int)(turn * 57.29578f));
}

static void NextFrame(void)
{
    Events();
    if (!s_running)
        return;
    s_frame = (XrFrameState){XR_TYPE_FRAME_STATE};
    if (!Ok(xr_WaitFrame(s_session, NULL, &s_frame), "xrWaitFrame") || !Ok(xr_BeginFrame(s_session, NULL), "xrBeginFrame")) {
        s_running = 0;
        return;
    }
    s_open = 1;
    // the joystick page, too, has to be told the button that it will be in flight
    vrpad_Update(s_padWait || (!s_onScreen && s_shown.kind < 0 && g_LoopMode == LOOPMODE_PLAY));
    if (s_forward)
        Forward();
    Laser();
    const XrViewLocateInfo where = {XR_TYPE_VIEW_LOCATE_INFO, NULL, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, s_frame.predictedDisplayTime, s_local};
    XrViewState state = {XR_TYPE_VIEW_STATE};
    XrView views[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
    XrSpaceLocation head = {XR_TYPE_SPACE_LOCATION};
    u32 n = 0;
    if (XR_SUCCEEDED(xr_LocateViews(s_session, &where, &state, 2, &n, views)) && n == 2 &&
        (state.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) &&
        XR_SUCCEEDED(xr_LocateSpace(s_headSpace, s_local, s_frame.predictedDisplayTime, &head)) &&
        (head.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {          // else as they were
        memcpy(s_views, views, sizeof s_views);
        MakeEyes(&head.pose);
    }
}

// The game moves by the time between the moments at which the headset shows its frames, not by how long it took to make them.
static volatile f32 s_step;
void vr_FrameTime(f32* dt)
{
    if (vr_Running() && s_step > 0.0f)
        *dt = s_step;
}

static double s_gpuSum;
static f32 s_gpuLast;
static u32 s_gpuCount;
void vr_NoteGpu(f32 ms)
{
    s_gpuSum += ms;
    s_gpuLast = ms;
    s_gpuCount++;
}

// Too much for the headset: missions and scenes are drawn with less (modern_Limited) until the player chooses other options.
// Never back up by itself, or the picture would go to and fro. What is saved stays as chosen.
static volatile int s_limit;
int vr_Limit(void) { return s_limit; }

static void Keep(int world, XrTime step)
{
    static ModernOptions chosen;
    static XrDuration full;                       // the headset's own time per frame: the runtime's becomes longer when we are slow
    static double sum, gpu;
    static u32 count;
    if (memcmp(&chosen, &g_modernOptions, sizeof chosen)) {
        chosen = g_modernOptions;
        s_limit = 0;
        count = 0;
    }
    if (s_frame.predictedDisplayPeriod > 0 && (!full || s_frame.predictedDisplayPeriod < full))
        full = s_frame.predictedDisplayPeriod;
    if (!count)
        sum = gpu = 0;
    if (!world || !full || step <= 0)
        return;
    sum += (double)step;
    gpu += (double)s_gpuLast * 2e6;               // both eyes
    if (++count < 90)
        return;
    count = 0;
    const double each = gpu / 90;
    if (s_limit >= MODERN_LIMITS || sum / 90 < (double)full * 1.2 || each < (double)full * 0.9)
        return;                                   // fast enough, or it is not the graphics card
    int limit = s_limit;
    for (int less = each > (double)full * 1.5 ? 2 : 1; less && limit < MODERN_LIMITS;) {
        const ModernOptions was = modern_Limited(limit), is = modern_Limited(++limit);
        less -= memcmp(&was, &is, sizeof is) != 0;
    }
    s_limit = limit;
    re_Log("vr: %.1f ms per frame, %.1f of it the graphics card: limit %d from now on", sum / 90 * 1e-6, each * 1e-6, limit);
}

static void Pace(int world)
{
    static XrTime last;
    static u32 count, late;
    static double sum;
    const XrTime step = s_frame.predictedDisplayTime - last;
    const int follows = last && step > 0 && step < 1000000000;
    s_step = follows ? (f32)((double)step * 1e-9) : 0.0f;
    last = s_frame.predictedDisplayTime;
    Keep(world && follows, step);
    if (!world || !follows)
        return;
    sum += (double)step * 1e-6;
    late += step > s_frame.predictedDisplayPeriod * 3 / 2;
    if (++count == 500) {
        re_Log("vr: %.1f ms per frame, the headset's is %.1f; %u of 500 late; the graphics card %.1f ms per eye", sum / count,
               (double)s_frame.predictedDisplayPeriod * 1e-6, late, s_gpuCount ? s_gpuSum / s_gpuCount : 0.0);
        count = late = s_gpuCount = 0;
        sum = s_gpuSum = 0;
    }
}

static int s_screenFilled;
static void Submit(int world, f32 aspect, int again)
{
    if (!s_session)
        return;
    if (s_open) {
        s_open = 0;
        XrCompositionLayerProjectionView eyes[2];
        XrCompositionLayerProjection scene = {XR_TYPE_COMPOSITION_LAYER_PROJECTION, NULL, 0, s_local, 2, eyes};
        XrCompositionLayerQuad screen = {XR_TYPE_COMPOSITION_LAYER_QUAD, NULL, 0, s_local, XR_EYE_VISIBILITY_BOTH,
                                         {s_pictures[VR_SCREEN].chain, {{0, 0}, {SCREEN_W, SCREEN_H}}, 0},
                                         {{0, 0, 0, 1}, {0, 0, -SCREEN_DISTANCE}}, {SCREEN_WIDTH, SCREEN_WIDTH / aspect}};
        for (int e = 0; e < 2; e++)
            eyes[e] = (XrCompositionLayerProjectionView){XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, NULL, s_views[e].pose, s_views[e].fov,
                                                         {s_pictures[e].chain, {{0, 0}, {(s32)s_eyeW, (s32)s_eyeH}}, 0}};
        const int copied = s_frame.shouldRender && (!world || s_posed) &&
                           (again ? s_screenFilled : world ? CopyPictures(VR_LEFT, VR_RIGHT) : CopyPictures(VR_SCREEN, VR_SCREEN));
        if (!world)
            s_screenFilled = again ? s_screenFilled : copied || s_screenFilled;
        const XrCompositionLayerBaseHeader* layers[16] = {world ? (void*)&scene : (void*)&screen};
        XrCompositionLayerQuad beam, dot, keys, shades[9];
        u32 n = 1;
        for (u32 k = world ? Surround(shades) : 0; k--;)
            layers[n++] = (void*)&shades[k];
        if (!world && vrkeys_Shown() && s_haveKeys) {
            if (vrkeys_Paint(s_keys.pixels))
                s_keysSent = SendDrawn(&s_keys);
            keys = (XrCompositionLayerQuad){XR_TYPE_COMPOSITION_LAYER_QUAD, NULL, 0, s_local, XR_EYE_VISIBILITY_BOTH,
                                            {s_keys.chain, {{0, 0}, {KEYS_W, KEYS_H}}, 0}, {{0, 0, 0, 1}, {0, KEYS_MIDDLE, -KEYS_DISTANCE}}, {KEYS_WIDTH, KEYS_HEIGHT}};
            if (s_keysSent)
                layers[n++] = (void*)&keys;
        }
        if (!world && s_laser.beam && s_posed && Beam(&beam))
            layers[n++] = (void*)&beam;
        if (!world && s_laser.hit) {
            dot = Spot(0, (XrPosef){{0, 0, 0, 1}, {s_laser.to.x, s_laser.to.y, s_laser.to.z + 0.005f}}, DOT_SIZE, DOT_SIZE);
            layers[n++] = (void*)&dot;
        }
        const XrFrameEndInfo end = {XR_TYPE_FRAME_END_INFO, NULL, s_frame.predictedDisplayTime, XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
                                    copied ? n : 0, copied ? layers : NULL};
        Ok(xr_EndFrame(s_session, &end), "xrEndFrame");
        static u32 frames[2];
        if (++frames[world != 0] == 1 || frames[world != 0] % 1000 == 0)
            re_Log("vr: %u frames of the %s shown", frames[world != 0], world ? "scene" : "screen");
    }
    s_onScreen = !world;
    if (!world)
        s_aspect = aspect;
    NextFrame();
    if (s_open)
        Pace(world);
}

// ---- the game's camera ----

void vr_Submit(int world, f32 aspect) { Submit(world, aspect, 0); }
void vr_Again(void) { Submit(0, s_aspect, 1); }
int vr_Pointing(void) { return s_open && s_onScreen && (s_laser.beam || vrkeys_Shown()); }

int vr_Running(void) { return s_running && s_posed; }
int vr_Alone(void)
{
#ifdef __ANDROID__
    return s_instance != XR_NULL_HANDLE;
#else
    return 0;
#endif
}
int vr_Session(void) { return s_session != XR_NULL_HANDLE; }

int vr_EyeSize(s32* w, s32* h)
{
    if (!s_session)
        return 0;
    *w = (s32)s_eyeW;
    *h = (s32)s_eyeH;
    return 1;
}

static const HalBitmap* s_reticle;                // the list is added to at its head: from this one to the end
static int s_inReticle;
static u8 s_kinds[32], s_kind;
static u32 s_viewCount;

// place: the camera without the head, behind the ship farther back than the game's own (own, ownView)
static struct { int on, world; Camera* camera; HalMatrix place, own, ownView; f32 fovDeg; s32 height; } s_kept;
static int s_shipCamera;

// vr_Scene
static struct { const HalView* view; HalMatrix matrix; f32 fovDeg; s32 height; } s_scene;

// The camera of a film or a room may lean over: whoever stands in it does not. `flat`: nor look up or down.
static void Level(HalMatrix* m, int flat)
{
    HalVec3 ahead = {m->m[2], flat ? 0.0f : m->m[5], m->m[8]};
    const f32 side = sqrtf(ahead.x * ahead.x + ahead.z * ahead.z), len = sqrtf(side * side + ahead.y * ahead.y);
    if (side < 0.05f || side < 0.05f * len)            // straight up or down: no way to tell
        return;
    ahead = (HalVec3){ahead.x / len, ahead.y / len, ahead.z / len};
    const HalVec3 right = {ahead.z * len / side, 0.0f, -ahead.x * len / side};
    const HalVec3 down = {ahead.y * right.z - ahead.z * right.y, ahead.z * right.x - ahead.x * right.z, ahead.x * right.y - ahead.y * right.x};
    const f32 to[9] = {right.x, down.x, ahead.x, right.y, down.y, ahead.y, right.z, down.z, ahead.z};
    memcpy(m->m, to, sizeof to);
}

static f32 HalfTan(f32 deg) { return tanf(deg * 0.5f / 57.29578f); }

// The game's camera is meant for a screen that fills a small part of what one sees. Around the player the ship behind which
// it flies fills far too much.
static void StandBack(HalMatrix* place, const Camera* camera)
{
    if (camera->mode == CAMMODE_COCKPIT || g_LoopMode != LOOPMODE_PLAY)
        return;
    const HalVec3 ship = Player_Craft(0)->orient.t;
    const HalVec3 d = {place->t.x - ship.x, place->t.y - ship.y, place->t.z - ship.z};
    if (d.x * d.x + d.y * d.y + d.z * d.z > 16.0f)     // it looks at something else
        return;
    place->t.x += d.x * (STAND_BACK - 1.0f);
    place->t.y += d.y * (STAND_BACK - 1.0f);
    place->t.z += d.z * (STAND_BACK - 1.0f);
    if (g_CurrentLevelId != LEVEL_TALORAAN) {
        const f32 most = World_GetHeight(place->t.x, place->t.z, NULL, NULL) - 0.25f;   // y is down
        if (place->t.y > most)
            place->t.y = most;
    }
}

// ---- a scene that starts as a picture on the menus' screen and grows until it is all around ----
// It is seen through a window, first of the screen's size. Its points lie on the screen at first (no depth) and go to their own
// places. Around the window is black: nothing of the scene, in all directions.

static HalMatrix s_sceneHead;                     // the head in the scene's own camera
static f32 s_sceneHigh = 1.0f, s_veilOpen, s_groundVeil;
static f32 s_growNext = 1.0f;
static ModernEye s_grownEyes[2];
void vr_Grow(f32 part) { s_growNext = fminf(fmaxf(part, 0.0f), 1.0f); }

static f32 Smooth(f32 from, f32 to, f32 x)
{
    x = fminf(fmaxf((x - from) / (to - from), 0.0f), 1.0f);
    return x * x * (3 - 2 * x);
}
static f32 Depth(void) { return Smooth(0.15f, 0.85f, s_shown.grown); }

// head: where the scene is drawn from, its movement as far as it counts already. flat: how much larger the picture was on the screen.
static void GrowEyes(const HalMatrix* head, f32 flat)
{
    const f32 depth = Depth(), size = flat + (1 - flat) * depth, screen = SCREEN_DISTANCE * s_units;
    f32 at[3][4];                                  // from the head's view to the film's, x and y as large as on the screen
    for (int k = 0; k < 3; k++) {
        for (int j = 0; j < 3; j++)
            at[k][j] = head->m[k * 3 + j];
        at[k][3] = (&head->t.x)[k];
        for (int j = 0; j < 4 && k < 2; j++)
            at[k][j] *= size;
    }
    for (int e = 0; e < 2; e++) {
        const XrFovf* f = &s_views[e].fov;
        const f32 left = tanf(f->angleLeft), right = tanf(f->angleRight), top = -tanf(f->angleUp), bottom = -tanf(f->angleDown);
        HalMatrix eye;
        Place(&s_views[e].pose, &eye);
        s_grownEyes[e] = s_eyes[e];
        for (int j = 0; j < 4; j++) {
            // a point on the screen in the direction of p is p * screen / p.z: seen from the eye as p itself from eye * p.z / screen
            const f32 off = (1 - depth) * at[2][j] / screen + (j == 3 ? depth : 0.0f);
            const f32 p[3] = {at[0][j] - eye.t.x * off, at[1][j] - eye.t.y * off, at[2][j] - eye.t.z * off};
            f32 v[3];
            for (int i = 0; i < 3; i++)
                v[i] = p[0] * eye.m[i] + p[1] * eye.m[3 + i] + p[2] * eye.m[6 + i];
            s_grownEyes[e].world[0][j] = (2 * v[0] - (right + left) * v[2]) / (right - left);
            s_grownEyes[e].world[1][j] = (2 * v[1] - (bottom + top) * v[2]) / (bottom - top);
            s_grownEyes[e].world[2][j] = v[2];
        }
    }
}

static XrCompositionLayerQuad Shade(XrVector3f at, XrQuaternionf turn, f32 w, f32 h)
{
    const int level = (int)((1 - Smooth(0.75f, 1.0f, s_shown.grown)) * (SHADES - 1) + 0.5f);
    return (XrCompositionLayerQuad){XR_TYPE_COMPOSITION_LAYER_QUAD, NULL, XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT, s_local,
                                    XR_EYE_VISIBILITY_BOTH, {s_shades.chain, {{level * SHADE + 2, 2}, {SHADE - 4, SHADE - 4}}, 0}, {turn, at}, {w, h}};
}

static u32 Surround(XrCompositionLayerQuad out[9])
{
    if (s_shown.grown >= 1.0f || !s_haveShades)
        return 0;
    const f32 away = 30.0f, d = SCREEN_DISTANCE, more = 0.05f, q = 0.70710678f, open = s_shown.grown * s_shown.grown * (2 - s_shown.grown);
    const f32 wide = atanf(SCREEN_WIDTH / 2 / d), high = atanf(SCREEN_WIDTH / s_aspect / 2 / d), most = 1.48f;
    const f32 x = d * tanf(wide + (most - wide) * open), y = d * tanf(high + (most - high) * open);
    const XrQuaternionf ahead = {0, 0, 0, 1};
    // Those above and below reach behind the ones at the sides: edge to edge, the scene would shine through as a thin line.
    out[0] = Shade((XrVector3f){-(away + x) / 2, 0, -d}, ahead, away - x, 2 * away);
    out[1] = Shade((XrVector3f){(away + x) / 2, 0, -d}, ahead, away - x, 2 * away);
    out[2] = Shade((XrVector3f){0, (away + y) / 2, -d}, ahead, 2 * (x + more), away - y);
    out[3] = Shade((XrVector3f){0, -(away + y) / 2, -d}, ahead, 2 * (x + more), away - y);
    const f32 side = 2 * away + more, z = away - d;
    out[4] = Shade((XrVector3f){-away, 0, z}, (XrQuaternionf){0, q, 0, q}, side, side);
    out[5] = Shade((XrVector3f){away, 0, z}, (XrQuaternionf){0, -q, 0, q}, side, side);
    out[6] = Shade((XrVector3f){0, away, z}, (XrQuaternionf){q, 0, 0, q}, side, side);
    out[7] = Shade((XrVector3f){0, -away, z}, (XrQuaternionf){-q, 0, 0, q}, side, side);
    out[8] = Shade((XrVector3f){0, 0, 2 * away - d}, (XrQuaternionf){0, 1, 0, 0}, side, side);
    return 9;
}

void vr_Scene(HalView* view, int kind)
{
    if (!vr_Running() || s_scene.view)
        return;
    s_scene.view = view;
    s_scene.matrix = view->matrix;
    s_scene.fovDeg = view->fovDeg;
    s_scene.height = view->height;
    HalMatrix place, head = s_head;
    hal_MtxInverse(&place, &view->matrix);
    for (int j = 0; j < 3; j++) {                      // the cutscenes' is scaled for their black bars
        const f32 len = sqrtf(place.m[j] * place.m[j] + place.m[3 + j] * place.m[3 + j] + place.m[6 + j] * place.m[6 + j]);
        for (int i = 0; i < 3 && len > 0.0f; i++)
            place.m[i * 3 + j] /= len;
    }
    const int room = kind >= VR_SCENE_BRIDGE;
    s_shown.grown = s_growNext;
    s_growNext = 1.0f;
    const HalMatrix leaning = place;
    if (kind != VR_SCENE_COCKPIT)
        Level(&place, room);
    if (s_shown.grown < 1.0f) {                        // it comes to stand upright while it grows
        const f32 part = Depth();
        HalVec3 d = {leaning.m[1] + (place.m[1] - leaning.m[1]) * part, leaning.m[4] + (place.m[4] - leaning.m[4]) * part,
                     leaning.m[7] + (place.m[7] - leaning.m[7]) * part};
        const f32 len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), ax = place.m[2], ay = place.m[5], az = place.m[8];
        if (len > 0.1f) {
            d = (HalVec3){d.x / len, d.y / len, d.z / len};
            const f32 to[9] = {d.y * az - d.z * ay, d.x, ax, d.z * ax - d.x * az, d.y, ay, d.x * ay - d.y * ax, d.z, az};
            memcpy(place.m, to, sizeof to);
        }
    }
    s_shown.kind = kind;
    s_shown.scale = kind == VR_SCENE_BRIDGE ? BRIDGE_SCALE : kind == VR_SCENE_HANGAR ? HANGAR_SCALE : 1.0f;
    s_shown.text = room ? ROOM_TEXT : HUD_DISTANCE;
    s_shown.rects = HalfTan(view->fovDeg) / HalfTan(s_fovDeg) * (f32)g_halModeHeight / (f32)view->height;
    head.t = (HalVec3){head.t.x * s_shown.scale, head.t.y * s_shown.scale, head.t.z * s_shown.scale};
    if (s_shown.grown < 1.0f) {
        const f32 part = Depth(), high = SCREEN_WIDTH / s_aspect / 2 / SCREEN_DISTANCE * (f32)view->height / (f32)g_halModeHeight;
        head.t = (HalVec3){head.t.x * part, head.t.y * part, head.t.z * part};
        GrowEyes(&head, high / HalfTan(view->fovDeg));
    }
    s_sceneHead = head;
    s_sceneHigh = HalfTan(s_scene.fovDeg);
    HalMatrix seen;
    hal_MtxMul(&place, &head, &seen);
    hal_MtxInverse(&view->matrix, &seen);
    view->fovDeg = s_fovDeg;
    view->height = g_halModeHeight;
    s_kind = room ? VR_VIEW_ROOM : VR_VIEW_WORLD;
    s_kept.world = 1;
}

void vr_SceneEnd(HalView* view)
{
    if (s_scene.view != view)
        return;
    view->matrix = s_scene.matrix;
    view->fovDeg = s_scene.fovDeg;
    view->height = s_scene.height;
    s_scene.view = NULL;
    s_kind = VR_VIEW_WORLD;
}

s32 vr_ViewHeight(const HalView* view)
{
    return view == s_scene.view ? s_scene.height : s_kept.on && view == &g_Viewports[0].view.hal ? s_kept.height : view->height;
}
int vr_FilmFog(void) { return s_scene.view && g_CurrentLevelId == LEVEL_TEST; }
void vr_Veil(f32 open, f32 ground) { s_veilOpen = open; s_groundVeil = ground; }
f32 vr_GroundVeil(void) { return s_groundVeil; }
const f32* vr_InScene(const f32 view[3])
{
    static f32 out[3];
    for (int k = 0; k < 3; k++)
        out[k] = s_sceneHead.m[k * 3] * view[0] + s_sceneHead.m[k * 3 + 1] * view[1] + s_sceneHead.m[k * 3 + 2] * view[2] + (&s_sceneHead.t.x)[k];
    return out;
}
f32 vr_Veiled(const f32 p[3])
{
    if (p[2] < 0.05f)
        return s_veilOpen > 20.0f ? 0.0f : 1.0f;
    const f32 out = fmaxf(fabsf(p[0]) / g_halAspect, fabsf(p[1])) / (p[2] * s_sceneHigh);     // 1: at the frame's edge
    return fminf(fmaxf((out - 1.0f - s_veilOpen) / 0.2f, 0.0f), 1.0f);
}
f32 vr_RoomScale(void) { return s_shown.scale; }
f32 vr_RectScale(void) { return s_shown.rects; }

void vr_ShipCamera(int on)
{
    static int back;
    if (on) {
        back = s_kept.on;
        s_shipCamera = 1;
        vr_ApplyHead(0);
    } else if (back) {
        vr_ApplyHead(1);
    }
    if (!on)
        s_shipCamera = 0;
}


int vr_World(void)
{
    const int world = s_kept.world;
    s_kept.world = 0;
    s_viewCount = 0;
    s_reticle = NULL;
    s_inReticle = 0;
    return world;
}

int vr_Seeing(void) { return s_kept.on || s_scene.view; }
void vr_NoteView(void)
{
    if (s_viewCount < sizeof s_kinds)
        s_kinds[s_viewCount++] = s_kind;
}
f32 vr_HudDistance(void) { return s_shown.kind >= 0 ? s_shown.text : g_LoopMode == LOOPMODE_PAUSED ? MENU_DISTANCE : HUD_DISTANCE; }

void vr_NoteReticle(void) { s_reticle = g_Viewports[0].view.hal.bitmaps; }
int vr_IsReticle(const HalBitmap* bitmap)
{
    if (bitmap == s_reticle)
        s_inReticle = 1;
    return s_inReticle;
}

void vr_InShip(const f32 view[3], f32 out[3])
{
    const f32* t = &s_headCockpit.t.x;
    for (int k = 0; k < 3; k++)
        out[k] = (s_headCockpit.m[k * 3] * view[0] + s_headCockpit.m[k * 3 + 1] * view[1] + s_headCockpit.m[k * 3 + 2] * view[2] + t[k]) /
                 (s_units * COCKPIT_SCALE);
}
int vr_ViewKind(u32 ordinal) { return ordinal < sizeof s_kinds ? s_kinds[ordinal] : VR_VIEW_HUD; }

void vr_SetView(int kind)
{
    s_kind = (u8)kind;
    if (!s_kept.on)
        return;
    ViewportView* view = &g_Viewports[0].view;
    HalMatrix ship = s_kept.place, seen;
    hal_MtxMul(&ship, kind == VR_VIEW_COCKPIT ? &s_headCockpit : &s_head, &seen);
    hal_MtxInverse(&view->matrix, &seen);
    view->hal.fovDeg = s_fovDeg;
    if (kind == VR_VIEW_HUD)
        view->hal.fovDeg = s_kept.fovDeg;
    if (kind == VR_VIEW_HUD && s_kept.height != view->hal.height)     // as large as between the black bars of a cutscene
        view->hal.fovDeg = 2.0f * 57.29578f * atanf(HalfTan(s_kept.fovDeg) * (f32)view->hal.height / (f32)s_kept.height);
}

const ModernEye* vr_Eye(int eye) { return s_shown.grown < 1.0f ? &s_grownEyes[eye] : &s_eyes[eye]; }

void vr_ApplyHead(int on)
{
    Viewport* vp = &g_Viewports[0];
    if (on == s_kept.on)
        return;
    if (!on) {
        s_kept.on = 0;
        s_kept.camera->view = s_shipCamera ? s_kept.place : s_kept.own;
        vp->view.matrix = s_kept.ownView;
        if (s_shipCamera)
            hal_MtxInverse(&vp->view.matrix, &s_kept.place);
        vp->view.hal.fovDeg = s_kept.fovDeg;
        vp->view.hal.height = s_kept.height;
        return;
    }
    s_kept.world = vr_Running() && vp->active && vp->camera && !(g_GameInfo.flags & GAMEF_DEMO);
    if (!s_kept.world)
        return;
    s_kept.on = 1;
    s_kept.camera = vp->camera;
    if (!s_shipCamera) {                  // else in between: all is known
        s_kept.place = s_kept.own = vp->camera->view;
        s_kept.ownView = vp->view.matrix;
        s_kept.fovDeg = vp->view.hal.fovDeg;
        s_kept.height = vp->view.hal.height;
        s_shown.kind = -1;
        s_shown.scale = s_shown.rects = s_shown.grown = 1.0f;
        if (g_LoopMode == LOOPMODE_CUTSCENE || g_LoopFlags & LOOP_CUTSCENE_CAM)
            Level(&s_kept.place, 0);
        StandBack(&s_kept.place, vp->camera);
    }
    HalMatrix ship = s_kept.place;
    hal_MtxMul(&ship, &s_head, &vp->camera->view);
    hal_MtxInverse(&vp->view.matrix, &vp->camera->view);
    vp->view.hal.fovDeg = s_fovDeg;
    vp->view.hal.height = g_halModeHeight;
}
#endif
