#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <jni.h>
#include <android_native_app_glue.h>
#include <android/log.h>
#include <aaudio/AAudio.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <atomic>
#include <cstring>
#include <thread>
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "Riverlights", __VA_ARGS__)
#include "Draw.h"
#include "Journal.h"
#include "PixelBudget.h"
using namespace valley;
namespace
{
void check(XrResult r, const char *name)
{
    if (XR_FAILED(r))
        throw std::runtime_error(string(name) + " XR " + std::to_string(r));
}
#define XR(x) check(x, #x)
struct Sound
{
    DawnChime dawn;
    std::atomic<int> trigger{0};
    std::atomic<float> hearthLevel{0}, sailLevel{0};
    float crackle = 0, breeze = 0, fireGain = 0, windGain = 0;
    unsigned noise = 12072026;
    AAudioStream *stream = nullptr;
    int remaining = 0;
    float frequency = 0, phase = 0;
    static aaudio_data_callback_result_t play(AAudioStream *, void *ctx, void *data, int32_t count)
    {
        auto &self = *static_cast<Sound *>(ctx);
        int note = self.trigger.exchange(0);
        if (note < 0)
            self.dawn.strike(-note);
        else if (note)
        {
            self.remaining = 24000;
            self.frequency = 275 * std::pow(1.12246f, note);
        }
        // Smooth controller-rate changes before applying them in the audio callback.
        const float fire = self.hearthLevel.load(), wind = self.sailLevel.load();
        for (int i = 0; i < count; i++)
        {
            self.fireGain += (fire - self.fireGain) * .00047f;
            self.windGain += (wind - self.windGain) * .00028f;
            self.noise = self.noise * 1664525u + 1013904223u;
            float white = float(self.noise >> 8) / 8388608.f - 1;
            self.breeze += (white - self.breeze) * .022f;
            self.crackle = white > .99958f ? 1.f : self.crackle * .986f;
            float sample = self.dawn.sample() +
                           self.fireGain * (self.breeze * .096f + white * self.crackle * .064f) +
                           self.windGain * self.breeze * .21f;
            if (self.remaining > 0)
            {
                self.phase += 2 * pi * self.frequency / 48000;
                if (self.phase > 4 * pi)
                    self.phase -= 4 * pi;
                float t = self.remaining-- / 24000.f;
                sample += .12f * t * t * std::min(1.f, (1 - t) * 80) *
                          (sinf(self.phase) + .35f * sinf(self.phase * 1.5f));
            }
            static_cast<float *>(data)[i] = sample;
        }
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }
    void start()
    {
        AAudioStreamBuilder *builder = nullptr;
        if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK)
            return;
        AAudioStreamBuilder_setChannelCount(builder, 1);
        AAudioStreamBuilder_setSampleRate(builder, 48000);
        AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setDataCallback(builder, play, this);
        if (AAudioStreamBuilder_openStream(builder, &stream) == AAUDIO_OK)
            AAudioStream_requestStart(stream);
        AAudioStreamBuilder_delete(builder);
    }
    ~Sound()
    {
        if (stream)
            AAudioStream_close(stream);
    }
};
struct Eye
{
    XrSwapchain chain{};
    int width = 0, height = 0;
    GLuint fbo = 0, depth = 0;
    std::vector<XrSwapchainImageOpenGLESKHR> images;
};
struct Runtime
{
    android_app *app;
    XrInstance instance{};
    XrSystemId system{};
    XrSession session{};
    XrSpace local{}, head{}, gripSpace{};
    XrSessionState state = XR_SESSION_STATE_UNKNOWN;
    XrActionSet actions{};
    XrAction move{}, turn{}, jump{}, change{}, use{}, run{}, dash{}, recenter{}, grab{}, climb{}, home{},
        buzz{}, grip{};
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLConfig config{};
    EGLContext context{};
    EGLSurface surface{};
    bool running = false, exit = false, centered = false;
    V center{};
    float baseYaw = 0;
    Eye eyes[2];
    Draw draw;
    Journey game;
    LeftGrip leftGrip;
    Opening opening;
    PixelBudget pixels;
    string savePath;
    int saved = 0;
    float retry = 0, returnHold = 0;
    Sound sound;
    XrTime last = 0;
    unsigned frames = 0;
    explicit Runtime(android_app *a) : app(a)
    {
    }
    void graphics()
    {
        display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (!eglInitialize(display, nullptr, nullptr))
            throw std::runtime_error("EGL init");
        EGLint attr[] = {EGL_SURFACE_TYPE,
                         EGL_PBUFFER_BIT,
                         EGL_RENDERABLE_TYPE,
                         EGL_OPENGL_ES3_BIT,
                         EGL_RED_SIZE,
                         8,
                         EGL_GREEN_SIZE,
                         8,
                         EGL_BLUE_SIZE,
                         8,
                         EGL_ALPHA_SIZE,
                         8,
                         EGL_NONE};
        EGLint count;
        if (!eglChooseConfig(display, attr, &config, 1, &count) || !count)
            throw std::runtime_error("EGL config");
        EGLint versions[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        context = eglCreateContext(display, config, EGL_NO_CONTEXT, versions);
        EGLint wh[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
        surface = eglCreatePbufferSurface(display, config, wh);
        if (!eglMakeCurrent(display, surface, surface, context))
            throw std::runtime_error("EGL current");
        LOG("GPU %s %s", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    }
    XrPath path(const string &s)
    {
        XrPath p;
        XR(xrStringToPath(instance, s.c_str(), &p));
        return p;
    }
    void inputs(bool bd, bool ultra)
    {
        XrActionSetCreateInfo ci{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy(ci.actionSetName, "exploration");
        strcpy(ci.localizedActionSetName, "Exploration");
        XR(xrCreateActionSet(instance, &ci, &actions));
        auto make = [&](XrAction &action, const char *name,
                        XrActionType type = XR_ACTION_TYPE_BOOLEAN_INPUT) {
            XrActionCreateInfo c{XR_TYPE_ACTION_CREATE_INFO};
            c.actionType = type;
            strcpy(c.actionName, name);
            strcpy(c.localizedActionName, name);
            XR(xrCreateAction(actions, &c, &action));
        };
        make(move, "move", XR_ACTION_TYPE_VECTOR2F_INPUT);
        make(turn, "turn", XR_ACTION_TYPE_VECTOR2F_INPUT);
        make(jump, "leap", XR_ACTION_TYPE_FLOAT_INPUT);
        make(change, "element");
        make(use, "assemble");
        make(run, "sprint");
        make(dash, "dash");
        make(recenter, "camera_recenter");
        make(home, "return");
        make(grab, "carry", XR_ACTION_TYPE_FLOAT_INPUT);
        make(climb, "climb", XR_ACTION_TYPE_FLOAT_INPUT);
        make(buzz, "chime", XR_ACTION_TYPE_VIBRATION_OUTPUT);
        make(grip, "grip_pose", XR_ACTION_TYPE_POSE_INPUT);
        auto left = [&](string s) { return path("/user/hand/left/input/" + s); };
        auto rightPath = [&](string s) { return path("/user/hand/right/input/" + s); };
        const XrActionSuggestedBinding pairs[] = {{move, left("thumbstick")},
                                                  {turn, rightPath("thumbstick")},
                                                  {jump, left("squeeze/value")},
                                                  {change, left("x/click")},
                                                  {use, rightPath("a/click")},
                                                  {dash, rightPath("b/click")},
                                                  {recenter, rightPath("thumbstick/click")},
                                                  {run, left("thumbstick/click")},
                                                  {home, left("y/click")},
                                                  {grab, rightPath("trigger/value")},
                                                  {climb, left("trigger/value")},
                                                  {buzz, path("/user/hand/right/output/haptic")},
                                                  {grip, rightPath("grip/pose")}};
        auto suggest = [&](const char *profile) {
            XrInteractionProfileSuggestedBinding info{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            info.interactionProfile = path(string("/interaction_profiles/") + profile);
            info.suggestedBindings = pairs;
            info.countSuggestedBindings = sizeof(pairs) / sizeof(pairs[0]);
            auto result = xrSuggestInteractionProfileBindings(instance, &info);
            LOG("SUGGEST %s %d", profile, result);
            return XR_SUCCEEDED(result);
        };
        bool accepted = suggest("oculus/touch_controller");
        if (bd)
            accepted |= suggest("bytedance/pico4_controller");
        if (ultra || bd)
            accepted |= suggest("bytedance/pico4s_controller");
        if (!accepted)
            LOG("NO_RECOGNIZED_PROFILE");
        XrSessionActionSetsAttachInfo ai{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        ai.countActionSets = 1;
        ai.actionSets = &actions;
        XR(xrAttachSessionActionSets(session, &ai));
        XrActionSpaceCreateInfo hand{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        hand.action = grip;
        hand.poseInActionSpace.orientation.w = 1;
        XR(xrCreateActionSpace(session, &hand, &gripSpace));
    }
    void init(int destination)
    {
        auto *activity = app->activity;
        PFN_xrInitializeLoaderKHR initLoader{};
        XR(xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction *)&initLoader));
        XrLoaderInitInfoAndroidKHR loader{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
        loader.applicationVM = activity->vm;
        loader.applicationContext = activity->clazz;
        XR(initLoader((XrLoaderInitInfoBaseHeaderKHR *)&loader));
        uint32_t n = 0;
        XR(xrEnumerateInstanceExtensionProperties(nullptr, 0, &n, nullptr));
        std::vector<XrExtensionProperties> extensions(n, {XR_TYPE_EXTENSION_PROPERTIES});
        XR(xrEnumerateInstanceExtensionProperties(nullptr, n, &n, extensions.data()));
        auto has = [&](const char *s) {
            for (auto &x : extensions)
                if (strcmp(s, x.extensionName) == 0)
                    return true;
            return false;
        };
        std::vector<const char *> enabled{"XR_KHR_android_create_instance", "XR_KHR_opengl_es_enable"};
        bool bd = has("XR_BD_controller_interaction"), ultra = has("XR_BD_ultra_controller_interaction");
        if (bd)
            enabled.push_back("XR_BD_controller_interaction");
        if (ultra)
            enabled.push_back("XR_BD_ultra_controller_interaction");
        LOG("EXTENSIONS count=%u GLES=%d BD=%d ultra=%d", n, has(enabled[1]), bd, ultra);
        XrInstanceCreateInfoAndroidKHR android{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
        android.applicationVM = activity->vm;
        android.applicationActivity = activity->clazz;
        XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
        ci.next = &android;
        strcpy(ci.applicationInfo.applicationName, "林克");
        ci.applicationInfo.applicationVersion = 16;
        ci.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 34);
        ci.enabledExtensionCount = enabled.size();
        ci.enabledExtensionNames = enabled.data();
        XR(xrCreateInstance(&ci, &instance));
        XrSystemGetInfo sys{XR_TYPE_SYSTEM_GET_INFO};
        sys.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        XR(xrGetSystem(instance, &sys, &system));
        PFN_xrGetOpenGLESGraphicsRequirementsKHR requirements{};
        XR(xrGetInstanceProcAddr(instance, "xrGetOpenGLESGraphicsRequirementsKHR",
                                 (PFN_xrVoidFunction *)&requirements));
        XrGraphicsRequirementsOpenGLESKHR gr{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
        XR(requirements(instance, system, &gr));
        graphics();
        XrGraphicsBindingOpenGLESAndroidKHR gl{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};
        gl.display = display;
        gl.config = config;
        gl.context = context;
        XrSessionCreateInfo info{XR_TYPE_SESSION_CREATE_INFO};
        info.systemId = system;
        info.next = &gl;
        XR(xrCreateSession(instance, &info, &session));
        LOG("SESSION_CREATED");
        XrReferenceSpaceCreateInfo sc{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        sc.poseInReferenceSpace.orientation.w = 1;
        sc.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        XR(xrCreateReferenceSpace(session, &sc, &local));
        sc.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
        XR(xrCreateReferenceSpace(session, &sc, &head));
        inputs(bd, ultra);
        XrViewConfigurationView sizes[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW},
                                            {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
        XR(xrEnumerateViewConfigurationViews(instance, system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2,
                                             &n, sizes));
        if (n != 2)
            throw std::runtime_error("stereo unavailable");
        XR(xrEnumerateSwapchainFormats(session, 0, &n, nullptr));
        std::vector<int64_t> formats(n);
        XR(xrEnumerateSwapchainFormats(session, n, &n, formats.data()));
        int64_t format = 0;
        for (int64_t candidate : {GL_RGBA8, GL_SRGB8_ALPHA8})
            if (std::find(formats.begin(), formats.end(), candidate) != formats.end())
            {
                format = candidate;
                break;
            }
        if (!format)
            throw std::runtime_error("no RGBA8 swapchain");
        for (int i = 0; i < 2; i++)
        {
            auto &e = eyes[i];
            auto &s = sizes[i];
            GLint maxBuffer = 0;
            glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &maxBuffer);
            GLint maxTex = 0;
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
            maxBuffer = std::min(maxBuffer, maxTex);
            LOG("EYE_LIMIT eye=%d recommended=%ux%u max=%ux%u gl=%d", i, s.recommendedImageRectWidth,
                s.recommendedImageRectHeight, s.maxImageRectWidth, s.maxImageRectHeight, maxBuffer);
            float scale = PixelBudget::scale(s.recommendedImageRectWidth, s.recommendedImageRectHeight,
                                             std::min<unsigned>(maxBuffer, s.maxImageRectWidth),
                                             std::min<unsigned>(maxBuffer, s.maxImageRectHeight));
            e.width = int(s.recommendedImageRectWidth * scale) & ~1;
            e.height = int(s.recommendedImageRectHeight * scale) & ~1;
            XrSwapchainCreateInfo swap{XR_TYPE_SWAPCHAIN_CREATE_INFO};
            swap.format = format;
            swap.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
            swap.sampleCount = swap.faceCount = swap.arraySize = swap.mipCount = 1;
            swap.width = e.width;
            swap.height = e.height;
            XrResult created = xrCreateSwapchain(session, &swap, &e.chain);
            if (XR_FAILED(created))
            {
                LOG("EYE_FALLBACK eye=%d error=%d", i, created);
                swap.width = e.width = s.recommendedImageRectWidth;
                swap.height = e.height = s.recommendedImageRectHeight;
                XR(xrCreateSwapchain(session, &swap, &e.chain));
            }
            XR(xrEnumerateSwapchainImages(e.chain, 0, &n, nullptr));
            e.images.resize(n, {XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});
            XR(xrEnumerateSwapchainImages(e.chain, n, &n, (XrSwapchainImageBaseHeader *)e.images.data()));
            glGenFramebuffers(1, &e.fbo);
            glGenRenderbuffers(1, &e.depth);
            glBindRenderbuffer(GL_RENDERBUFFER, e.depth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, e.width, e.height);
            LOG("SWAPCHAIN eye=%d %dx%d format=%lld", i, e.width, e.height, (long long)format);
        }
        draw.init(activity->assetManager, game);
        if (activity->internalDataPath)
        {
            savePath = string(activity->internalDataPath) + "/expedition-v1";
            if (SaveBook::read(savePath, game))
            {
                saved = game.world.revision;
                LOG("BOOK restored level=%d count=%d seals=%d", game.world.region + 1, game.world.cleared(),
                    game.world.seals());
            }
        }
        Journal::depart(game, destination);
        LOG("ARRIVAL requested=%d region=%d name=%s", destination, game.world.region,
            regions[game.world.region].name);
        sound.start();
    }
    void events()
    {
        XrEventDataBuffer data{XR_TYPE_EVENT_DATA_BUFFER};
        while (xrPollEvent(instance, &data) == XR_SUCCESS)
        {
            if (data.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED)
            {
                state = reinterpret_cast<XrEventDataSessionStateChanged *>(&data)->state;
                LOG("SESSION_STATE %d", state);
                if (state == XR_SESSION_STATE_READY && !running)
                {
                    XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                    begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    XR(xrBeginSession(session, &begin));
                    running = true;
                    last = 0;
                }
                else if (state == XR_SESSION_STATE_STOPPING && running)
                {
                    XR(xrEndSession(session));
                    running = false;
                }
                else if (state == XR_SESSION_STATE_EXITING || state == XR_SESSION_STATE_LOSS_PENDING)
                    exit = true;
            }
            else if (data.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING)
                exit = true;
            else if (data.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING)
                centered = false;
            else if (data.type == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED)
            {
                for (auto side : {"left", "right"})
                {
                    XrInteractionProfileState profile{XR_TYPE_INTERACTION_PROFILE_STATE};
                    XrPath hand = path(string("/user/hand/") + side);
                    if (XR_SUCCEEDED(xrGetCurrentInteractionProfile(session, hand, &profile)) &&
                        profile.interactionProfile)
                    {
                        char buf[256]{};
                        uint32_t n;
                        xrPathToString(instance, profile.interactionProfile, 256, &n, buf);
                        LOG("CONTROLLER %s %s", side, buf);
                    }
                }
            }
            if (state != XR_SESSION_STATE_FOCUSED)
            {
                leftGrip.read(false, 0);
                returnHold = 0;
                sound.hearthLevel = 0;
                sound.sailLevel = 0;
            }
            data = {XR_TYPE_EVENT_DATA_BUFFER};
        }
    }
    void update(float dt)
    {
        XrActiveActionSet active{actions, XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.countActiveActionSets = 1;
        sync.activeActionSets = &active;
        if (xrSyncActions(session, &sync) != XR_SUCCESS)
        {
            leftGrip.read(false, 0);
            return;
        }
        XrActionStateGetInfo ai{XR_TYPE_ACTION_STATE_GET_INFO};
        auto button = [&](XrAction a) {
            ai.action = a;
            XrActionStateBoolean b{XR_TYPE_ACTION_STATE_BOOLEAN};
            return XR_SUCCEEDED(xrGetActionStateBoolean(session, &ai, &b)) && b.isActive && b.currentState;
        };
        auto press = [&](XrAction a) {
            ai.action = a;
            XrActionStateFloat b{XR_TYPE_ACTION_STATE_FLOAT};
            return XR_SUCCEEDED(xrGetActionStateFloat(session, &ai, &b)) && b.isActive &&
                   b.currentState > .48f;
        };
        auto stick = [&](XrAction a) {
            ai.action = a;
            XrActionStateVector2f b{XR_TYPE_ACTION_STATE_VECTOR2F};
            return XR_SUCCEEDED(xrGetActionStateVector2f(session, &ai, &b)) && b.isActive ? b.currentState
                                                                                          : XrVector2f{};
        };
        auto m = stick(move);
        auto view = stick(turn);
        Input in;
        in.x = m.x;
        in.y = m.y;
        in.turn = view.x;
        in.turnY = view.y;
        in.recenter = button(recenter);
        ai.action = jump;
        XrActionStateFloat gripValue{XR_TYPE_ACTION_STATE_FLOAT};
        bool activeGrip = XR_SUCCEEDED(xrGetActionStateFloat(session, &ai, &gripValue)) && gripValue.isActive;
        bool held = leftGrip.down;
        in.jump = leftGrip.read(activeGrip, gripValue.currentState);
        if (held != in.jump)
            LOG("LEFT_SQUEEZE down=%d pressure=%.2f air=%d", in.jump, gripValue.currentState, game.air);
        in.change = button(change);
        in.use = button(use);
        in.sprint = button(dash) || button(run);
        in.grab = press(grab);
        in.climb = press(climb);
        in.home = button(home);
        // Treat the chord separately from using a spell or returning to a checkpoint.
        if (in.change && in.home)
        {
            returnHold += std::min(dt, .05f);
            if (returnHold >= 1.2f)
            {
                if (game.world.revision != saved && !savePath.empty())
                    SaveBook::write(savePath, game.world);
                LOG("JOURNAL returning");
                exit = true;
            }
            return;
        }
        if (returnHold > 0)
        {
            if (in.change || in.home)
                return;
            returnHold = 0;
        }
        if (opening.active())
        {
            if (!opening.elapsed)
                LOG("ENTRANCE begin gripActive=%d", activeGrip);
            int note = opening.advance(game, in, dt);
            if (note)
                sound.trigger = -note;
            if (!opening.active())
                LOG("ENTRANCE camp skipped=%d", opening.skipping);
            return;
        }
        XrSpaceLocation gripPose{XR_TYPE_SPACE_LOCATION};
        if (XR_SUCCEEDED(xrLocateSpace(gripSpace, local, last, &gripPose)) &&
            (gripPose.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT))
        {
            V raw = xyz(gripPose.pose.position) - center;
            V level{raw.x, -raw.z, raw.y};
            in.hand = {level.dot(right(baseYaw)), level.dot(front(baseYaw)), level.z};
            in.tracking = true;
        }
        float from = game.yaw;
        bool recentering = in.recenter && !game.prev.recenter;
        bool latched = game.flipped;
        bool sailing = game.glide;
        int zone = game.world.region;
        bool inside = game.world.inside;
        game.step(in, dt);
        auto &book = game.world;
        if (zone != book.region || inside != book.inside)
            LOG("ATLAS level=%d shrine=%d active=%d", book.region + 1, book.inside, book.quest + 1);
        retry = std::max(0.f, retry - dt);
        if (book.revision != saved && !savePath.empty() && retry <= 0)
        {
            if (SaveBook::write(savePath, book))
                saved = book.revision;
            else
                retry = 3;
            LOG("BOOK stored=%d count=%d seals=%d element=%d", saved == book.revision, book.cleared(),
                book.seals(), book.spell);
        }
        sound.hearthLevel = Journey::ramp(1 - (game.player - hearth()).len() / 6.f);
        sound.sailLevel = game.glideMix;
        if (game.glide != sailing)
            LOG("GLIDER open=%d wind=%.2f height=%.2f", game.glide, game.wind,
                game.player.z - ground(game.player.x, game.player.y));
        if (recentering || (!latched && game.flipped))
            LOG("ORBIT %s delta=%.1f", recentering ? "center" : "reverse",
                std::remainder(game.yaw - from, 2 * pi) * 180 / pi);
        if (game.chime)
        {
            XrHapticActionInfo h{XR_TYPE_HAPTIC_ACTION_INFO};
            h.action = buzz;
            XrHapticVibration v{XR_TYPE_HAPTIC_VIBRATION};
            v.amplitude = .32f;
            v.duration = 45000000;
            xrApplyHapticFeedback(session, &h, (XrHapticBaseHeader *)&v);
            sound.trigger = game.chime;
            if (game.cue >= Shake && game.cueTime > 0)
                LOG("ORCHARD cue=%d apples=%d warmth=%.1f", int(game.cue), game.apples, game.warmth);
            LOG("TRIAL note=%d lit=%d completed=%d", game.chime, game.trial.Count(), game.trial.Finished());
            game.chime = 0;
        }
    }
    static V rotate(XrQuaternionf q, V v)
    {
        V u{q.x, q.y, q.z};
        return v + (u.cross(v) * q.w + u.cross(u.cross(v))) * 2;
    }
    static V xyz(XrVector3f v)
    {
        return {v.x, v.y, v.z};
    }
    void frame()
    {
        XrFrameWaitInfo wait{XR_TYPE_FRAME_WAIT_INFO};
        XrFrameState fs{XR_TYPE_FRAME_STATE};
        XR(xrWaitFrame(session, &wait, &fs));
        XrFrameBeginInfo begin{XR_TYPE_FRAME_BEGIN_INFO};
        XR(xrBeginFrame(session, &begin));
        auto now = fs.predictedDisplayTime;
        float dt = last ? (now - last) * 1.e-9f : 1.f / 72;
        last = now;
        XrCompositionLayerProjectionView projected[2] = {{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},
                                                         {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
        XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        layer.space = local;
        layer.views = projected;
        layer.viewCount = 2;
        const XrCompositionLayerBaseHeader *ptr = (const XrCompositionLayerBaseHeader *)&layer;
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
        end.displayTime = now;
        end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        if (fs.shouldRender)
        {
            XrViewLocateInfo loc{XR_TYPE_VIEW_LOCATE_INFO};
            loc.space = local;
            loc.displayTime = now;
            loc.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
            XrView views[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
            XrViewState vs{XR_TYPE_VIEW_STATE};
            uint32_t count = 0;
            XR(xrLocateViews(session, &loc, &vs, 2, &count, views));
            if (count == 2 && (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT))
            {
                if (!centered)
                {
                    XrSpaceLocation pose{XR_TYPE_SPACE_LOCATION};
                    XR(xrLocateSpace(head, local, now, &pose));
                    if (pose.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)
                    {
                        center = xyz(pose.pose.position);
                        V f = rotate(pose.pose.orientation, {0, 0, -1});
                        baseYaw = atan2f(f.x, -f.z);
                        centered = true;
                    }
                }
                if (centered && state == XR_SESSION_STATE_FOCUSED)
                    update(dt);
                if (state == XR_SESSION_STATE_FOCUSED && !opening.active() &&
                    pixels.observe(dt, fs.predictedDisplayPeriod * 1.e-9f))
                    LOG("DYNAMIC_RECT scale=%.3f", pixels.factor());
                draw.build(game);
                auto map = [&](V v) {
                    float a = game.yaw - baseYaw;
                    return right(a) * v.x + up * v.y - front(a) * v.z;
                };
                for (int i = 0; i < 2; i++)
                {
                    auto &e = eyes[i];
                    auto &view = views[i];
                    auto &out = projected[i];
                    auto q = view.pose.orientation;
                    out.pose = view.pose;
                    out.fov = view.fov;
                    out.subImage.swapchain = e.chain;
                    // One stable scale for both eyes. A full size swapchain allows
                    // resolution recovery without recreating the OpenXR session.
                    int w = int(e.width * pixels.factor()) & ~1, h = int(e.height * pixels.factor()) & ~1;
                    out.subImage.imageRect.extent = {w, h};
                    uint32_t id;
                    XrSwapchainImageAcquireInfo acq{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
                    XR(xrAcquireSwapchainImage(e.chain, &acq, &id));
                    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
                    wi.timeout = XR_INFINITE_DURATION;
                    XR(xrWaitSwapchainImage(e.chain, &wi));
                    glBindFramebuffer(GL_FRAMEBUFFER, e.fbo);
                    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                           e.images[id].image, 0);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, e.depth);
                    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                        throw std::runtime_error("FBO incomplete");
                    glViewport(0, 0, w, h);
                    draw.eye(game, game.cam + map(xyz(view.pose.position) - center),
                             map(rotate(q, {1, 0, 0})), map(rotate(q, {0, 1, 0})), map(rotate(q, {0, 0, -1})),
                             view.fov, opening);
                    GLenum depth = GL_DEPTH_ATTACHMENT;
                    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &depth);
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    glFlush();
                    XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
                    XR(xrReleaseSwapchainImage(e.chain, &release));
                }
                end.layerCount = 1;
                end.layers = &ptr;
            }
        }
        XR(xrEndFrame(session, &end));
        if (end.layerCount && ++frames % 360 == 1)
            LOG("STEREO_SUBMITTED frame=%u state=%d gl=%x center=%d rect=%dx%d", frames, state, glGetError(),
                centered, projected[0].subImage.imageRect.extent.width,
                projected[0].subImage.imageRect.extent.height);
    }
    ~Runtime()
    {
        if (session)
            xrDestroySession(session);
        if (instance)
            xrDestroyInstance(instance);
        if (display != EGL_NO_DISPLAY)
        {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (surface)
                eglDestroySurface(display, surface);
            if (context)
                eglDestroyContext(display, context);
            eglTerminate(display);
        }
    }
};
void poll(android_app *app, int timeout)
{
    android_poll_source *source = nullptr;
    int events;
    int ident = ALooper_pollOnce(timeout, nullptr, &events, (void **)&source);
    if (ident >= 0 && source)
        source->process(app, source);
}
} // namespace
void android_main(android_app *app)
{
    auto *vm = app->activity->vm;
    JNIEnv *env = nullptr;
    vm->AttachCurrentThread(&env, nullptr);
    LOG("BOOT 林克 Spatial 0.4.5");
    try
    {
        while (!app->window && !app->destroyRequested)
            poll(app, 50);
        if (!app->destroyRequested)
        {
            Runtime xr(app);
            jclass host = env->GetObjectClass(app->activity->clazz);
            jmethodID selected = env->GetMethodID(host, "landingZone", "()I");
            int destination = selected ? env->CallIntMethod(app->activity->clazz, selected) : -1;
            env->DeleteLocalRef(host);
            if (env->ExceptionCheck())
            {
                env->ExceptionClear();
                throw std::runtime_error("Unable to read destination");
            }
            xr.init(destination);
            while (!app->destroyRequested && !xr.exit)
            {
                poll(app, xr.running ? 0 : 10);
                xr.events();
                if (xr.running && !xr.exit)
                    xr.frame();
            }
        }
    }
    catch (const std::exception &e)
    {
        LOG("FAILED %s", e.what());
    }
    if (!app->destroyRequested)
        ANativeActivity_finish(app->activity);
    while (!app->destroyRequested)
        poll(app, 40);
    vm->DetachCurrentThread();
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_jacksonworld_riverlights_spatial_Travel_read(JNIEnv *env, jobject, jstring filename)
{
    const char *path = env->GetStringUTFChars(filename, nullptr);
    if (!path)
        return nullptr;
    Journey g;
    bool restored = SaveBook::read(path, g);
    env->ReleaseStringUTFChars(filename, path);
    const auto &w = g.world;
    auto type = env->FindClass("java/lang/String");
    auto rows = env->NewObjectArray(1 + Expedition::count, type, nullptr);
    if (!rows)
        return nullptr;
    auto put = [&](int i, const std::string &line) {
        auto text = env->NewStringUTF(line.c_str());
        if (!text)
            return;
        env->SetObjectArrayElement(rows, i, text);
        env->DeleteLocalRef(text);
    };
    put(0, std::to_string(w.region) + "|" + std::to_string(w.cleared()) + "|" +
           std::to_string(w.seals()) + "|" + (restored ? "1" : "0"));
    for (int z = 0; z < Expedition::count && !env->ExceptionCheck(); ++z)
        put(z + 1, Journal::page(w, z));
    return rows;
}
