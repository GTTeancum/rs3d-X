// A stand-in for an OpenXR runtime (SteamVR, Monado): a headset that nobody wears, for tests without one. The game loads it
// through XR_RUNTIME_JSON (run.sh). It hands out pictures, says where the head is and stops at the first wrong call.
//   FAKE_HEAD="yaw pitch roll x y z"  degrees and metres; "turn": looks all around, up and down
//   FAKE_EYE="w h"                    size of an eye's picture
//   FAKE_PAD="x y pull a"           the controllers: left stick, right trigger, A; none without it
//   FAKE_PRESS=name                 one more button pressed once, in the mission (vr_pad.c's names)
//   FAKE_SWAP=1                     the eyes the other way round: RE_SHOT saves the one drawn last
//   FAKE_SLOW=1      each frame takes 2 to 5 of the headset's, as when it cannot keep up
//   FAKE_AIM="x y z, x y z, ..."     the right controller points at these places (metres) in turn and pulls its trigger once at each
//   FAKE_PACE=1                       as slow as a real one, 90 frames a second
//   FAKE_LOG=file                     what was shown, every 20 frames
#define _GNU_SOURCE
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "vulkan-local/vulkan_core.h"
#define XR_USE_GRAPHICS_API_VULKAN
#include "openxr/openxr.h"
#include "openxr/openxr_platform.h"
#include "openxr/openxr_loader_negotiation.h"

#define BAD(...) (fprintf(stderr, "FAKE XR: " __VA_ARGS__), fprintf(stderr, "\n"), abort())
#define CHECK(x) do { if (!(x)) BAD("%s: %s", __func__, #x); } while (0)
#define XRAPI XRAPI_ATTR XrResult XRAPI_CALL

static VkDevice s_device;
static VkPhysicalDevice s_physical;
static PFN_vkGetInstanceProcAddr s_get;
static VkInstance s_vk;
static int s_state, s_begun, s_waited, s_open;      // session state sent; xrWaitFrame, xrBeginFrame done
static long s_frames, s_scenes, s_screens, s_empty, s_beams, s_grown;
enum { CHAINS = 8, IMAGES = 3 };
static struct { VkImage image[IMAGES]; int w, h, next, held, waited, released, fixed; } s_chain[CHAINS];
static int s_chains;
static long s_late;
#define NOW ((s_frames + s_late) * 11111111)
enum { VIEW = 1, LOCAL = 2, AIM = 100 };                         // from LOCAL on, each with its own place in the room
static XrPosef s_spaces[16];
static int s_spaceCount;

static void* Vk(const char* name) { return (void*)s_get(s_vk, name); }

static void Head(XrPosef* p)
{
    float a[6] = {0};
    const char* env = getenv("FAKE_HEAD");
    if (env && !strcmp(env, "turn")) {
        a[0] = (float)s_frames * 2.0f;
        a[1] = 80.0f * sinf((float)s_frames * 0.013f);
        a[2] = 20.0f * sinf((float)s_frames * 0.03f);
        a[3] = 0.3f * sinf((float)s_frames * 0.05f);
        a[4] = 0.2f * sinf((float)s_frames * 0.07f);
    } else if (env) {
        sscanf(env, "%f %f %f %f %f %f", a, a + 1, a + 2, a + 3, a + 4, a + 5);
    }
    const float r = 0.00872664626f;
    const float cy = cosf(a[0] * r), sy = sinf(a[0] * r), cx = cosf(a[1] * r), sx = sinf(a[1] * r), cz = cosf(a[2] * r), sz = sinf(a[2] * r);
    p->orientation = (XrQuaternionf){cy * sx * cz + sy * cx * sz, sy * cx * cz - cy * sx * sz, cy * cx * sz - sy * sx * cz,
                                     cy * cx * cz + sy * sx * sz};   // yaw, then pitch, then roll
    p->position = (XrVector3f){a[3], a[4], a[5]};
}

static void Report(void)
{
    const char* log = getenv("FAKE_LOG");
    FILE* f = log ? fopen(log, "w") : NULL;
    if (f) {
        fprintf(f, "frames %ld scenes %ld screens %ld empty %ld beams %ld\n", s_frames, s_scenes, s_screens, s_empty, s_beams);
        fclose(f);
    }
}

#define CONTROLLERS "XR_VALVE_frame_controller_interaction"
XRAPI xrEnumerateInstanceExtensionProperties(const char* layer, uint32_t n, uint32_t* c, XrExtensionProperties* p)
{
    (void)layer;
    static const char* const names[] = {"XR_KHR_vulkan_enable", CONTROLLERS};
    *c = 2;
    for (uint32_t k = 0; k < 2 && n >= 2; k++) {
        CHECK(p[k].type == XR_TYPE_EXTENSION_PROPERTIES);
        strcpy(p[k].extensionName, names[k]);
    }
    return XR_SUCCESS;
}

// ---- the controllers: FAKE_PAD="x y pull a" (left stick, right trigger, the button A); none without it ----
static char s_paths[256][96];
static int s_pathCount, s_actionCount, s_attached;
static XrActionType s_types[64];
static char s_actionNames[64][64];
XRAPI xrStringToPath(XrInstance i, const char* text, XrPath* out)
{
    (void)i;
    int k = 0;
    while (k < s_pathCount && strcmp(s_paths[k], text))
        k++;
    if (k == s_pathCount) {
        CHECK(k < 256 && strlen(text) < 96);
        strcpy(s_paths[s_pathCount++], text);
    }
    *out = (XrPath)(k + 1);
    return XR_SUCCESS;
}
XRAPI xrCreateActionSet(XrInstance i, const XrActionSetCreateInfo* c, XrActionSet* out)
{
    (void)i;
    CHECK(c->actionSetName[0] && c->localizedActionSetName[0]);
    *out = (XrActionSet)1;
    return XR_SUCCESS;
}
XRAPI xrDestroyActionSet(XrActionSet s) { (void)s; return XR_SUCCESS; }
XRAPI xrCreateAction(XrActionSet s, const XrActionCreateInfo* c, XrAction* out)
{
    (void)s;
    CHECK(!s_attached && s_actionCount < 63 && c->localizedActionName[0]);
    for (const char* p = c->actionName; *p; p++)
        CHECK((*p >= 'a' && *p <= 'z') || *p == '_');
    s_types[++s_actionCount] = c->actionType;
    strcpy(s_actionNames[s_actionCount], c->actionName);
    *out = (XrAction)(uintptr_t)s_actionCount;
    return XR_SUCCESS;
}
XRAPI xrSuggestInteractionProfileBindings(XrInstance i, const XrInteractionProfileSuggestedBinding* b)
{
    (void)i;
    CHECK(!s_attached && b->countSuggestedBindings > 0);
    for (uint32_t k = 0; k < b->countSuggestedBindings; k++) {
        const char* path = s_paths[b->suggestedBindings[k].binding - 1];
        const XrActionType type = s_types[(uintptr_t)b->suggestedBindings[k].action];
        if (strstr(path, "/view/"))                            // one that this runtime does not have
            return XR_ERROR_PATH_UNSUPPORTED;
        CHECK((type == XR_ACTION_TYPE_POSE_INPUT) == !!strstr(path, "/pose"));
        CHECK((type == XR_ACTION_TYPE_VIBRATION_OUTPUT) == !!strstr(path, "/output/"));
    }
    return XR_SUCCESS;
}
XRAPI xrAttachSessionActionSets(XrSession s, const XrSessionActionSetsAttachInfo* a) { (void)s; CHECK(!s_attached && a->countActionSets == 1); s_attached = 1; return XR_SUCCESS; }
XRAPI xrSyncActions(XrSession s, const XrActionsSyncInfo* a) { (void)s; CHECK(s_attached && a->countActiveActionSets == 1); return XR_SUCCESS; }
// Where it points, and how long it has been doing so in frames that show it.
static long Aim(float at[3])
{
    const char* env = getenv("FAKE_AIM");
    long n = s_beams < 2500 ? 0 : (s_beams - 2500) / 1200, since = s_beams < 2500 ? s_beams - 2500 : (s_beams - 2500) % 1200;
    if (!env)
        return -1;
    for (; n && strchr(env, ','); n--)
        env = strchr(env, ',') + 1;
    CHECK(sscanf(env, "%f %f %f", at, at + 1, at + 2) == 3);
    return n ? 0 : since + 2500;                  // at the last one it stays, without a pull
}
XRAPI xrCreateActionSpace(XrSession s, const XrActionSpaceCreateInfo* c, XrSpace* out)
{
    (void)s;
    CHECK(s_types[(uintptr_t)c->action] == XR_ACTION_TYPE_POSE_INPUT);
    *out = (XrSpace)(uintptr_t)(AIM + !strcmp(s_actionNames[(uintptr_t)c->action], "right_aim"));
    return XR_SUCCESS;
}
static int Pad(const XrActionStateGetInfo* g, XrActionType type, float v[4])
{
    CHECK(g->type == XR_TYPE_ACTION_STATE_GET_INFO && s_types[(uintptr_t)g->action] == type);
    const char* env = getenv("FAKE_PAD");
    return env && sscanf(env, "%f %f %f %f", v, v + 1, v + 2, v + 3) == 4;
}
#define NAME(g) s_actionNames[(uintptr_t)(g)->action]
XRAPI xrGetActionStateBoolean(XrSession s, const XrActionStateGetInfo* g, XrActionStateBoolean* o)
{
    (void)s;
    float v[4] = {0};
    o->isActive = Pad(g, XR_ACTION_TYPE_BOOLEAN_INPUT, v);
    const char* press = getenv("FAKE_PRESS");
    o->currentState = (!strcmp(NAME(g), "a") && v[3] != 0) || (press && s_scenes > 300 && s_scenes < 312 && !strcmp(NAME(g), press));
    return XR_SUCCESS;
}
XRAPI xrGetActionStateFloat(XrSession s, const XrActionStateGetInfo* g, XrActionStateFloat* o)
{
    (void)s;
    float v[4] = {0};
    o->isActive = Pad(g, XR_ACTION_TYPE_FLOAT_INPUT, v);
    o->currentState = !strcmp(NAME(g), "right_trigger") ? v[2] : 0;
    const long aim = Aim(v);
    if (aim >= 0 && !strcmp(NAME(g), "right_trigger")) {
        o->isActive = 1;
        o->currentState = aim >= 3100 && aim < 3110;
    }
    return XR_SUCCESS;
}
XRAPI xrGetActionStateVector2f(XrSession s, const XrActionStateGetInfo* g, XrActionStateVector2f* o)
{
    (void)s;
    float v[4] = {0};
    o->isActive = Pad(g, XR_ACTION_TYPE_VECTOR2F_INPUT, v);
    if (!strcmp(NAME(g), "left_stick"))
        o->currentState = (XrVector2f){v[0], v[1]};
    return XR_SUCCESS;
}
XRAPI xrApplyHapticFeedback(XrSession s, const XrHapticActionInfo* a, const XrHapticBaseHeader* h)
{
    (void)s;
    const XrHapticVibration* v = (const void*)h;
    CHECK(s_types[(uintptr_t)a->action] == XR_ACTION_TYPE_VIBRATION_OUTPUT && v->amplitude > 0 && v->amplitude <= 1 && v->duration > 0);
    return XR_SUCCESS;
}

XRAPI xrCreateInstance(const XrInstanceCreateInfo* i, XrInstance* out)
{
    CHECK(i->enabledExtensionCount == 2 && !strcmp(i->enabledExtensionNames[0], "XR_KHR_vulkan_enable") &&
          !strcmp(i->enabledExtensionNames[1], CONTROLLERS) && i->applicationInfo.apiVersion < XR_MAKE_VERSION(1, 1, 0));
    *out = (XrInstance)1;
    return XR_SUCCESS;
}
XRAPI xrDestroyInstance(XrInstance i) { (void)i; return XR_SUCCESS; }
XRAPI xrGetInstanceProperties(XrInstance i, XrInstanceProperties* p) { (void)i; strcpy(p->runtimeName, "Fake"); return XR_SUCCESS; }
XRAPI xrGetSystem(XrInstance i, const XrSystemGetInfo* g, XrSystemId* out) { (void)i, (void)g; *out = 1; return XR_SUCCESS; }
XRAPI xrEnumerateViewConfigurationViews(XrInstance i, XrSystemId s, XrViewConfigurationType t, uint32_t n, uint32_t* count, XrViewConfigurationView* v)
{
    (void)i, (void)s, (void)t;
    int w = 640, h = 720;
    if (getenv("FAKE_EYE"))
        sscanf(getenv("FAKE_EYE"), "%d %d", &w, &h);
    *count = 2;
    for (uint32_t k = 0; k < n && k < 2; k++) {
        v[k].recommendedImageRectWidth = v[k].maxImageRectWidth = (uint32_t)w;
        v[k].recommendedImageRectHeight = v[k].maxImageRectHeight = (uint32_t)h;
    }
    return XR_SUCCESS;
}
XRAPI xrGetVulkanInstanceExtensionsKHR(XrInstance i, XrSystemId s, uint32_t n, uint32_t* c, char* b)
{
    (void)i, (void)s;
    static const char list[] = "VK_KHR_get_physical_device_properties2 VK_KHR_external_memory_capabilities";
    *c = sizeof list;
    if (n >= sizeof list)
        strcpy(b, list);
    return XR_SUCCESS;
}
XRAPI xrGetVulkanDeviceExtensionsKHR(XrInstance i, XrSystemId s, uint32_t n, uint32_t* c, char* b)
{
    (void)i, (void)s;
    static const char list[] = "VK_KHR_external_memory VK_KHR_dedicated_allocation";
    *c = sizeof list;
    if (n >= sizeof list)
        strcpy(b, list);
    return XR_SUCCESS;
}
XRAPI xrGetVulkanGraphicsDeviceKHR(XrInstance i, XrSystemId s, VkInstance vk, VkPhysicalDevice* out)
{
    (void)i, (void)s;
    s_vk = vk;
    s_get = (PFN_vkGetInstanceProcAddr)dlsym(dlopen("libvulkan.so.1", RTLD_NOW), "vkGetInstanceProcAddr");
    uint32_t n = 1;
    ((PFN_vkEnumeratePhysicalDevices)Vk("vkEnumeratePhysicalDevices"))(vk, &n, &s_physical);
    *out = s_physical;
    return XR_SUCCESS;
}
XRAPI xrGetVulkanGraphicsRequirementsKHR(XrInstance i, XrSystemId s, XrGraphicsRequirementsVulkanKHR* r)
{
    (void)i, (void)s;
    r->minApiVersionSupported = XR_MAKE_VERSION(1, 1, 0);
    r->maxApiVersionSupported = XR_MAKE_VERSION(1, 4, 0);
    return XR_SUCCESS;
}
XRAPI xrCreateSession(XrInstance i, const XrSessionCreateInfo* c, XrSession* out)
{
    (void)i;
    const XrGraphicsBindingVulkanKHR* b = c->next;
    CHECK(b && b->type == XR_TYPE_GRAPHICS_BINDING_VULKAN_KHR && b->instance == s_vk && b->physicalDevice == s_physical && b->device);
    s_device = b->device;
    *out = (XrSession)1;
    return XR_SUCCESS;
}
XRAPI xrDestroySession(XrSession s)
{
    (void)s;
    PFN_vkDestroyImage destroy = Vk("vkDestroyImage");
    for (int k = 0; k < s_chains; k++)
        for (int j = 0; j < IMAGES; j++)
            destroy(s_device, s_chain[k].image[j], NULL);      // their memory goes with the process
    return XR_SUCCESS;
}
XRAPI xrBeginSession(XrSession s, const XrSessionBeginInfo* b)
{
    (void)s;
    CHECK(b->primaryViewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO && !s_begun);
    s_begun = 1;
    return XR_SUCCESS;
}
XRAPI xrEndSession(XrSession s) { (void)s; CHECK(s_begun && !s_open); s_begun = 0; return XR_SUCCESS; }
XRAPI xrPollEvent(XrInstance i, XrEventDataBuffer* e)
{
    (void)i;
    static const XrSessionState states[] = {XR_SESSION_STATE_IDLE, XR_SESSION_STATE_READY, XR_SESSION_STATE_SYNCHRONIZED,
                                            XR_SESSION_STATE_VISIBLE, XR_SESSION_STATE_FOCUSED};
    if (s_state == 5 || (s_state > 1 && !s_begun))
        return XR_EVENT_UNAVAILABLE;
    XrEventDataSessionStateChanged* c = (void*)e;
    *c = (XrEventDataSessionStateChanged){XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED, NULL, (XrSession)1, states[s_state++], 0};
    return XR_SUCCESS;
}
XRAPI xrCreateReferenceSpace(XrSession s, const XrReferenceSpaceCreateInfo* c, XrSpace* out)
{
    (void)s;
    if (c->referenceSpaceType == XR_REFERENCE_SPACE_TYPE_VIEW) {
        *out = (XrSpace)(uintptr_t)VIEW;
        return XR_SUCCESS;
    }
    CHECK(s_spaceCount < 16 && c->poseInReferenceSpace.orientation.x == 0 && c->poseInReferenceSpace.orientation.z == 0);
    s_spaces[s_spaceCount] = c->poseInReferenceSpace;
    *out = (XrSpace)(uintptr_t)(LOCAL + s_spaceCount++);
    return XR_SUCCESS;
}
XRAPI xrDestroySpace(XrSpace s) { CHECK((uintptr_t)s >= LOCAL); return XR_SUCCESS; }
// A place in the room as a space sees it, which is only turned around the vertical.
static void From(XrSpace space, XrPosef* p)
{
    const XrPosef* s = &s_spaces[(uintptr_t)space - LOCAL];
    const float w = s->orientation.w, y = -s->orientation.y, c = w * w - y * y, n = 2 * w * y;
    const XrQuaternionf q = p->orientation;
    const float x = p->position.x - s->position.x, z = p->position.z - s->position.z;
    p->position = (XrVector3f){c * x + n * z, p->position.y - s->position.y, c * z - n * x};
    p->orientation = (XrQuaternionf){w * q.x + y * q.z, w * q.y + y * q.w, w * q.z - y * q.x, w * q.w - y * q.y};
}
XRAPI xrEnumerateSwapchainFormats(XrSession s, uint32_t n, uint32_t* c, int64_t* f)
{
    (void)s;
    *c = 2;
    if (n >= 2) {
        f[0] = VK_FORMAT_R8G8B8A8_UNORM;
        f[1] = VK_FORMAT_R8G8B8A8_SRGB;
    }
    return XR_SUCCESS;
}
XRAPI xrCreateSwapchain(XrSession s, const XrSwapchainCreateInfo* c, XrSwapchain* out)
{
    (void)s;
    CHECK(s_chains < CHAINS && c->format == VK_FORMAT_R8G8B8A8_SRGB && (c->usageFlags & XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT));
    PFN_vkGetPhysicalDeviceMemoryProperties kinds = Vk("vkGetPhysicalDeviceMemoryProperties");
    VkPhysicalDeviceMemoryProperties m;
    kinds(s_physical, &m);
    for (int k = 0; k < IMAGES; k++) {
        const VkImageCreateInfo i = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
            .format = (VkFormat)c->format, .extent = {c->width, c->height, 1}, .mipLevels = 1, .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT, .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT};
        VkImage* image = &s_chain[s_chains].image[k];
        CHECK(((PFN_vkCreateImage)Vk("vkCreateImage"))(s_device, &i, NULL, image) == VK_SUCCESS);
        VkMemoryRequirements r;
        ((PFN_vkGetImageMemoryRequirements)Vk("vkGetImageMemoryRequirements"))(s_device, *image, &r);
        VkMemoryAllocateInfo a = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, NULL, r.size, 0};
        while (!(r.memoryTypeBits >> a.memoryTypeIndex & 1))
            a.memoryTypeIndex++;
        VkDeviceMemory memory;
        CHECK(((PFN_vkAllocateMemory)Vk("vkAllocateMemory"))(s_device, &a, NULL, &memory) == VK_SUCCESS);
        CHECK(((PFN_vkBindImageMemory)Vk("vkBindImageMemory"))(s_device, *image, memory, 0) == VK_SUCCESS);
    }
    s_chain[s_chains].fixed = (c->createFlags & XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT) != 0;
    s_chain[s_chains].w = (int)c->width;
    s_chain[s_chains].h = (int)c->height;
    *out = (XrSwapchain)(uintptr_t)(++s_chains);
    return XR_SUCCESS;
}
#define CHAIN(x) (&s_chain[(uintptr_t)(x) - 1])
XRAPI xrEnumerateSwapchainImages(XrSwapchain x, uint32_t n, uint32_t* c, XrSwapchainImageBaseHeader* h)
{
    *c = IMAGES;
    for (uint32_t k = 0; k < n && k < IMAGES; k++)
        ((XrSwapchainImageVulkanKHR*)h)[k].image = CHAIN(x)->image[k];
    return XR_SUCCESS;
}
XRAPI xrAcquireSwapchainImage(XrSwapchain x, const XrSwapchainImageAcquireInfo* i, uint32_t* out)
{
    (void)i;
    CHECK(!CHAIN(x)->held && !(CHAIN(x)->fixed && CHAIN(x)->next));
    CHAIN(x)->held = 1;
    *out = (uint32_t)(CHAIN(x)->next++ % IMAGES);
    return XR_SUCCESS;
}
XRAPI xrWaitSwapchainImage(XrSwapchain x, const XrSwapchainImageWaitInfo* i) { (void)i; CHECK(CHAIN(x)->held); CHAIN(x)->waited = 1; return XR_SUCCESS; }
XRAPI xrReleaseSwapchainImage(XrSwapchain x, const XrSwapchainImageReleaseInfo* i)
{
    (void)i;
    CHECK(CHAIN(x)->held && CHAIN(x)->waited);
    CHAIN(x)->held = CHAIN(x)->waited = 0;
    CHAIN(x)->released = 1;
    return XR_SUCCESS;
}
XRAPI xrWaitFrame(XrSession s, const XrFrameWaitInfo* i, XrFrameState* f)
{
    if (getenv("FAKE_PACE"))
        usleep(11111);
    (void)s, (void)i;
    CHECK(s_begun && !s_waited && !s_open);
    s_waited = 1;
    ++s_frames;
    if (getenv("FAKE_SLOW") && s_frames > 60)          // as slow as a headset that cannot keep up: 2 to 4 of its frames for each
        s_late += (s_frames * 7919 % 100 < 7 ? 3 : 1) + s_frames % 2;
    f->predictedDisplayTime = NOW;
    f->predictedDisplayPeriod = 11111111;
    f->shouldRender = s_frames % 50 != 7;         // now and then not
    return XR_SUCCESS;
}
XRAPI xrBeginFrame(XrSession s, const XrFrameBeginInfo* i) { (void)s, (void)i; CHECK(s_waited && !s_open); s_waited = 0; s_open = 1; return XR_SUCCESS; }

static void Views(XrSpace space, XrView v[2])
{
    static const XrFovf fov[2] = {{-1.025f, 0.885f, 0.866f, -1.045f}, {-0.878f, 1.033f, 0.866f, -1.044f}};   // the Steam Frame's
    XrPosef head;
    Head(&head);
    const XrQuaternionf q = head.orientation;     // its x axis, along which the eyes are
    const float x[3] = {1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y + q.w * q.z), 2 * (q.x * q.z - q.w * q.y)};
    for (int e = 0; e < 2; e++) {
        const int right = getenv("FAKE_SWAP") ? !e : e;
        const float d = right ? 0.032f : -0.032f;
        v[e].pose.orientation = q;
        v[e].pose.position = (XrVector3f){head.position.x + x[0] * d, head.position.y + x[1] * d, head.position.z + x[2] * d};
        v[e].fov = fov[right];
        From(space, &v[e].pose);
    }
}
XRAPI xrLocateViews(XrSession s, const XrViewLocateInfo* i, XrViewState* st, uint32_t n, uint32_t* c, XrView* v)
{
    (void)s;
    CHECK(i->displayTime == NOW && n >= 2 && (uintptr_t)i->space >= LOCAL);
    *c = 2;
    st->viewStateFlags = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
    Views(i->space, v);
    return XR_SUCCESS;
}
XRAPI xrLocateSpace(XrSpace a, XrSpace b, XrTime t, XrSpaceLocation* l)
{
    CHECK((uintptr_t)b >= LOCAL && (uintptr_t)b < AIM && t == NOW);
    if ((uintptr_t)a >= AIM) {                    // the hand is where "ahead" starts
        float at[3];
        l->locationFlags = 0;
        if ((uintptr_t)a == AIM + 1 && Aim(at) >= 0) {
            at[0] += 0.02f * sinf((float)s_frames * 0.01f) - 0.2f;         // no hand is still
            at[1] += 0.3f;
            const float yaw = atan2f(-at[0], -at[2]) / 2, pitch = atan2f(at[1], hypotf(at[0], at[2])) / 2;
            const float cy = cosf(yaw), sy = sinf(yaw), cx = cosf(pitch), sx = sinf(pitch);
            l->locationFlags = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
            l->pose = (XrPosef){{cy * sx, sy * cx, -sy * sx, cy * cx}, {0.2f, -0.3f, 0}};
        }
        return XR_SUCCESS;
    }
    CHECK((uintptr_t)a == VIEW);
    l->locationFlags = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
    Head(&l->pose);
    From(b, &l->pose);
    return XR_SUCCESS;
}
static void Shown(const XrSwapchainSubImage* i)
{
    CHECK(CHAIN(i->swapchain)->released && !CHAIN(i->swapchain)->held);
    CHECK(CHAIN(i->swapchain)->fixed || i->imageRect.extent.width == CHAIN(i->swapchain)->w);
    CHECK(CHAIN(i->swapchain)->fixed || i->imageRect.extent.height == CHAIN(i->swapchain)->h);
}
XRAPI xrEndFrame(XrSession s, const XrFrameEndInfo* e)
{
    (void)s;
    CHECK(s_open && e->displayTime == NOW && e->layerCount <= 16);
    s_open = 0;
    if (s_frames % 20 == 0)
        Report();
    const char* head = getenv("FAKE_HEAD");
    if (e->layerCount && s_frames > 50 && head && strcmp(head, "turn")) {      // a head that keeps still looks ahead
        XrPosef p;
        Head(&p);
        From(e->layers[0]->space, &p);
        CHECK(fabsf(p.orientation.y) < 1e-3f && fabsf(p.position.x) + fabsf(p.position.y) + fabsf(p.position.z) < 1e-3f);
    }
    if (!e->layerCount) {
        s_empty++;
        return XR_SUCCESS;
    }
    if (e->layers[0]->type == XR_TYPE_COMPOSITION_LAYER_PROJECTION) {
        const XrCompositionLayerProjection* p = (const void*)e->layers[0];
        XrView v[2];
        Views(p->space, v);
        CHECK(p->viewCount == 2 && p->views[0].subImage.swapchain != p->views[1].subImage.swapchain);
        for (int k = 0; k < 2; k++) {             // where the eyes were said to be for this very frame
            CHECK(!memcmp(&p->views[k].pose, &v[k].pose, sizeof v[k].pose) && !memcmp(&p->views[k].fov, &v[k].fov, sizeof v[k].fov));
            Shown(&p->views[k].subImage);
        }
        CHECK(e->layerCount == 1 || e->layerCount == 10);       // a scene that grows out of the screen, with black around it
        if (e->layerCount > 1) {
            const XrCompositionLayerQuad* l = (const void*)e->layers[e->layerCount - 1];
            Shown(&l->subImage);
            for (int k = 2; k < 4; k++) {         // the black above and below goes on behind that at the sides: no line of light between
                const XrCompositionLayerQuad* above = (const void*)e->layers[e->layerCount - 1 - k];
                CHECK(above->size.width / 2 > -l->pose.position.x - l->size.width / 2 + 0.01f);
            }
            if (s_grown++ % 100 == 0)
                fprintf(stderr, "window: half its width %.2f\n", (double)(-l->pose.position.x - l->size.width / 2));
        }
        s_scenes++;
    } else {
        const XrCompositionLayerQuad* q = (const void*)e->layers[0];
        CHECK(q->type == XR_TYPE_COMPOSITION_LAYER_QUAD && q->size.width > 1 && q->size.height > 1 && q->size.height <= q->size.width);
        Shown(&q->subImage);
        for (uint32_t k = 1; k < e->layerCount; k++) {          // the laser pointer: beam and dot
            const XrCompositionLayerQuad* l = (const void*)e->layers[k];
            const XrQuaternionf o = l->pose.orientation;
            CHECK(l->type == XR_TYPE_COMPOSITION_LAYER_QUAD && (l->layerFlags || l->size.width > 1) && fabsf(o.x * o.x + o.y * o.y + o.z * o.z + o.w * o.w - 1) < 1e-3f);
            Shown(&l->subImage);
            if (l->size.width < 0.02f) {              // from the hand along the way it points
                const float r = l->size.height / 2 + 0.03f, x = 2 * (o.x * o.y - o.w * o.z), y = 1 - 2 * (o.x * o.x + o.z * o.z), z = 2 * (o.y * o.z + o.w * o.x);
                CHECK(fabsf(l->pose.position.x - x * r - 0.2f) + fabsf(l->pose.position.y - y * r + 0.3f) + fabsf(l->pose.position.z - z * r) < 1e-2f);
            }
        }
        s_beams += e->layerCount >= 3;
        s_screens++;
    }
    return XR_SUCCESS;
}

static XRAPI_ATTR XrResult XRAPI_CALL Get(XrInstance i, const char* name, PFN_xrVoidFunction* out)
{
    (void)i;
    Dl_info me;
    dladdr((void*)Get, &me);
    *out = (PFN_xrVoidFunction)dlsym(dlopen(me.dli_fname, RTLD_NOW | RTLD_NOLOAD), name);
    return *out ? XR_SUCCESS : XR_ERROR_FUNCTION_UNSUPPORTED;
}
XRAPI xrNegotiateLoaderRuntimeInterface(const XrNegotiateLoaderInfo* l, XrNegotiateRuntimeRequest* r)
{
    CHECK(l->structSize == sizeof *l && r->structSize == sizeof *r);
    r->runtimeInterfaceVersion = 1;
    r->runtimeApiVersion = XR_MAKE_VERSION(1, 0, 0);
    r->getInstanceProcAddr = Get;
    return XR_SUCCESS;
}
