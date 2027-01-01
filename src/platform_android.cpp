// Android 5.0 and later: a NativeActivity with OpenGL ES 3.0, sound through AAudio (Android 8+) or OpenSL ES, the
// APK's assets, and JNI for the few services only Java has. Nothing newer than API 21 is linked: later calls are looked
// up at run time.
#include <aaudio/AAudio.h>  // declarations only: AAudio is looked up at run time
#include <android/asset_manager.h>
#include <android/bitmap.h>
#include <android/configuration.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <dlfcn.h>
#include <jni.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#include "platform.h"
#include "run.h"

namespace {
android_app* app = nullptr;
ANativeActivity* act = nullptr;
JavaVM* vm = nullptr;
EGLDisplay display = EGL_NO_DISPLAY; EGLSurface surface = EGL_NO_SURFACE; EGLContext context = EGL_NO_CONTEXT;
bool windowUp = false, paused = false, suspendPending = false, resumePending = false, lowMemory = false, lockHeld = false, noEs3 = false;
unsigned generation = 0;
Input* input = nullptr;
std::function<void(float*, int)> fillSound;
jobject multicast = nullptr, charMap = nullptr;  // global references

JNIEnv* jni() {
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) vm->AttachCurrentThread(&env, nullptr);
    return env;
}
void clearJava(JNIEnv* env) { if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); } }
double clockNow() { timespec t{}; clock_gettime(CLOCK_MONOTONIC, &t); return double(t.tv_sec) + double(t.tv_nsec) * 1e-9; }
const char* const ASSET = "@asset/";
void note(const std::string& s) { __android_log_print(ANDROID_LOG_INFO, "Saltmarket", "%s", s.c_str()); }

// ---------------------------------------------------------------- graphics context

bool makeContext(ANativeWindow* win) {
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) { note("no EGL display"); return false; }
    const EGLint attribs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_NONE};
    EGLConfig config = nullptr; EGLint count = 0;
    if (!eglChooseConfig(display, attribs, &config, 1, &count) || !count) { noEs3 = true; note("no OpenGL ES 3.0 configuration"); return false; }
    EGLint format = 0; eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &format); ANativeWindow_setBuffersGeometry(win, 0, 0, format);
    surface = eglCreateWindowSurface(display, config, win, nullptr); if (surface == EGL_NO_SURFACE) { note("no window surface"); return false; }
    const EGLint ctx[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctx);
    if (context == EGL_NO_CONTEXT || !eglMakeCurrent(display, surface, surface, context)) { noEs3 = true; note("no OpenGL ES 3.0 context"); return false; }
    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if (!version || strncmp(version, "OpenGL ES 3", 11) != 0) { noEs3 = true; note(std::string("driver is not ES 3.0: ") + (version ? version : "?")); return false; }
    eglSwapInterval(display, 1);
    platform::log(std::string("graphics ") + reinterpret_cast<const char*>(glGetString(GL_RENDERER)) + ", " + reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
    platform::log(std::string("driver ") + version);
    return true;
}
void dropContext() {
    if (display == EGL_NO_DISPLAY) return;
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
    if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
    surface = EGL_NO_SURFACE; context = EGL_NO_CONTEXT;
}

// Android 11 and later can also be told the frame rate per window.
void askFrameRate(ANativeWindow* win) {
    auto set = reinterpret_cast<int32_t (*)(ANativeWindow*, float, int8_t)>(dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate"));
    if (set) set(win, 60.f, 0);
}

// Keeps the screen on, stays out of camera cut-outs and hides the navigation bar where the phone allows it.
// Every call here is optional: a missing method on an older phone is skipped, not fatal.
void setupWindow() {
    JNIEnv* env = jni(); if (!env || !act->clazz) return;
    jclass ctx = env->GetObjectClass(act->clazz);
    jmethodID getWindow = env->GetMethodID(ctx, "getWindow", "()Landroid/view/Window;"); clearJava(env);
    if (!getWindow) return;
    jobject window = env->CallObjectMethod(act->clazz, getWindow); clearJava(env); if (!window) return;
    jclass winCls = env->GetObjectClass(window);
    jmethodID addFlags = env->GetMethodID(winCls, "addFlags", "(I)V"); clearJava(env);
    if (addFlags) { env->CallVoidMethod(window, addFlags, 0x80); clearJava(env); }  // FLAG_KEEP_SCREEN_ON
    jmethodID getAttrs = env->GetMethodID(winCls, "getAttributes", "()Landroid/view/WindowManager$LayoutParams;"); clearJava(env);
    jmethodID setAttrs = env->GetMethodID(winCls, "setAttributes", "(Landroid/view/WindowManager$LayoutParams;)V"); clearJava(env);
    if (getAttrs && setAttrs) {
        jobject attrs = env->CallObjectMethod(window, getAttrs); clearJava(env);
        if (attrs) {
            jclass lp = env->GetObjectClass(attrs);
            jfieldID cutout = env->GetFieldID(lp, "layoutInDisplayCutoutMode", "I"); clearJava(env);  // Android 9 and later only
            if (cutout) env->SetIntField(attrs, cutout, 2);  // LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER
            jfieldID rate = env->GetFieldID(lp, "preferredRefreshRate", "F"); clearJava(env);
            if (rate) env->SetFloatField(attrs, rate, 60.f);  // the game is paced for 60 frames a second, also on faster screens
            env->CallVoidMethod(window, setAttrs, attrs); clearJava(env);
        }
    }
    jmethodID getDecor = env->GetMethodID(winCls, "getDecorView", "()Landroid/view/View;"); clearJava(env);
    if (!getDecor) return;
    jobject decor = env->CallObjectMethod(window, getDecor); clearJava(env); if (!decor) return;
    jmethodID setVis = env->GetMethodID(env->GetObjectClass(decor), "setSystemUiVisibility", "(I)V"); clearJava(env);
    // immersive sticky | hide navigation | fullscreen | layout stable | layout hide navigation | layout fullscreen (Android 4.4 and later)
    if (setVis) { env->CallVoidMethod(decor, setVis, 0x1000 | 0x2 | 0x4 | 0x100 | 0x200 | 0x400); clearJava(env); }
}

// ---------------------------------------------------------------- touch and keys

Touch* touchSlot(int id, bool create) {
    if (!input) return nullptr;
    for (auto& t : input->touch) if (t.id == id) return &t;
    if (!create) return nullptr;
    for (auto& t : input->touch) if (t.id < 0) { t = Touch{}; t.id = id; return &t; }
    return nullptr;
}
void touchDown(int id, float x, float y) {
    Touch* t = touchSlot(id, true); if (!t) return;
    t->x = x; t->y = y; t->down = t->began = true; t->ended = false; t->dx = t->dy = 0;
}
void touchMove(int id, float x, float y) { if (Touch* t = touchSlot(id, false)) { t->dx += x - t->x; t->dy += y - t->y; t->x = x; t->y = y; } }
void touchUp(int id) { if (Touch* t = touchSlot(id, false)) { t->down = false; t->ended = true; } }

// Keys the game knows. Letters and digits keep their ASCII codes, as on Windows.
int gameKey(int32_t code) {
    if (code >= AKEYCODE_A && code <= AKEYCODE_Z) return 'A' + (code - AKEYCODE_A);
    if (code >= AKEYCODE_0 && code <= AKEYCODE_9) return '0' + (code - AKEYCODE_0);
    switch (code) {
        case AKEYCODE_BACK: case AKEYCODE_ESCAPE: return K_ESC;
        case AKEYCODE_ENTER: case AKEYCODE_NUMPAD_ENTER: return K_ENTER;
        case AKEYCODE_DEL: return K_BACK;
        case AKEYCODE_FORWARD_DEL: return K_DEL;
        case AKEYCODE_TAB: return K_TAB;
        case AKEYCODE_SPACE: return K_SPACE;
        case AKEYCODE_SHIFT_LEFT: case AKEYCODE_SHIFT_RIGHT: return K_SHIFT;
        case AKEYCODE_CTRL_LEFT: case AKEYCODE_CTRL_RIGHT: return K_CTRL;
        case AKEYCODE_DPAD_LEFT: return K_LEFT;
        case AKEYCODE_DPAD_UP: return K_UP;
        case AKEYCODE_DPAD_RIGHT: return K_RIGHT;
        case AKEYCODE_DPAD_DOWN: return K_DOWN;
        case AKEYCODE_F11: return K_F11;
        case AKEYCODE_F12: return K_F12;
    }
    return -1;
}
// The character a key types, from the virtual keyboard's layout, so a name can be typed on the phone's keyboard.
char typedChar(int32_t code, int32_t meta) {
    if (!(code >= AKEYCODE_A && code <= AKEYCODE_Z) && !(code >= AKEYCODE_0 && code <= AKEYCODE_9) && code != AKEYCODE_SPACE) return 0;
    JNIEnv* env = jni(); if (!env) return 0;
    if (!charMap) {  // KeyCharacterMap.load(VIRTUAL_KEYBOARD)
        jclass kcm = env->FindClass("android/view/KeyCharacterMap"); clearJava(env);
        jmethodID load = kcm ? env->GetStaticMethodID(kcm, "load", "(I)Landroid/view/KeyCharacterMap;") : nullptr; clearJava(env);
        jobject map = load ? env->CallStaticObjectMethod(kcm, load, -1) : nullptr; clearJava(env);
        if (!map) return 0;
        charMap = env->NewGlobalRef(map);
    }
    jmethodID get = env->GetMethodID(env->GetObjectClass(charMap), "get", "(II)C"); clearJava(env);
    if (!get) return 0;
    jchar c = env->CallCharMethod(charMap, get, code, meta); clearJava(env);
    return c >= 32 && c < 127 ? char(c) : 0;
}

int32_t onInput(android_app*, AInputEvent* event) {
    if (!input) return 0;
    int32_t type = AInputEvent_getType(event);
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        if (!(AInputEvent_getSource(event) & AINPUT_SOURCE_TOUCHSCREEN)) return 0;
        int32_t action = AMotionEvent_getAction(event), kind = action & AMOTION_EVENT_ACTION_MASK;
        size_t index = size_t((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        switch (kind) {
            case AMOTION_EVENT_ACTION_DOWN: case AMOTION_EVENT_ACTION_POINTER_DOWN:
                touchDown(AMotionEvent_getPointerId(event, index), AMotionEvent_getX(event, index), AMotionEvent_getY(event, index)); break;
            case AMOTION_EVENT_ACTION_UP: case AMOTION_EVENT_ACTION_POINTER_UP:
                touchUp(AMotionEvent_getPointerId(event, index)); break;
            case AMOTION_EVENT_ACTION_MOVE:
                for (size_t i = 0; i < AMotionEvent_getPointerCount(event); i++) touchMove(AMotionEvent_getPointerId(event, i), AMotionEvent_getX(event, i), AMotionEvent_getY(event, i));
                break;
            case AMOTION_EVENT_ACTION_CANCEL:
                for (size_t i = 0; i < AMotionEvent_getPointerCount(event); i++) touchUp(AMotionEvent_getPointerId(event, i));
                break;
        }
        return 1;
    }
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t action = AKeyEvent_getAction(event), code = AKeyEvent_getKeyCode(event);
        int k = gameKey(code);
        if (action == AKEY_EVENT_ACTION_DOWN) {
            if (k >= 0) { input->down[k] = true; input->pressed[k] = true; }
            if (char c = typedChar(code, AKeyEvent_getMetaState(event))) input->text += c;
        } else if (action == AKEY_EVENT_ACTION_UP && k >= 0) { input->down[k] = false; input->released[k] = true; }
        return 1;
    }
    return 0;
}

void onCommand(android_app* a, int32_t cmd) {
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            note("window ready");
            if (a->window && makeContext(a->window)) { windowUp = true; generation++; setupWindow(); askFrameRate(a->window); }
            break;
        case APP_CMD_TERM_WINDOW: note("window gone"); dropContext(); windowUp = false; break;
        case APP_CMD_PAUSE: if (!paused) { paused = true; suspendPending = true; } break;
        case APP_CMD_RESUME: if (paused) { paused = false; resumePending = true; } break;
        case APP_CMD_LOW_MEMORY: lowMemory = true; break;
        case APP_CMD_DESTROY: note("activity destroyed"); break;
    }
}

// Waits for the system's events when `block` is set, or handles what is already queued.
void processOne(bool block) {
    void* data = nullptr;
    ALooper_pollOnce(block ? -1 : 0, nullptr, nullptr, &data);
    if (data) { auto* source = static_cast<android_poll_source*>(data); source->process(app, source); }
}

// ---------------------------------------------------------------- sound

// AAudio is Android 8 and later, so it is looked up at run time; OpenSL ES runs on every version from 2.3.
struct AAudioApi {
    void* lib = nullptr;
    aaudio_result_t (*createBuilder)(AAudioStreamBuilder**) = nullptr;
    void (*setFormat)(AAudioStreamBuilder*, aaudio_format_t) = nullptr;
    void (*setChannels)(AAudioStreamBuilder*, int32_t) = nullptr;
    void (*setRate)(AAudioStreamBuilder*, int32_t) = nullptr;
    void (*setPerformance)(AAudioStreamBuilder*, aaudio_performance_mode_t) = nullptr;
    void (*setCallback)(AAudioStreamBuilder*, AAudioStream_dataCallback, void*) = nullptr;
    aaudio_result_t (*open)(AAudioStreamBuilder*, AAudioStream**) = nullptr;
    aaudio_result_t (*destroyBuilder)(AAudioStreamBuilder*) = nullptr;
    aaudio_result_t (*start)(AAudioStream*) = nullptr;
    aaudio_result_t (*stop)(AAudioStream*) = nullptr;
    aaudio_result_t (*close)(AAudioStream*) = nullptr;
};
AAudioApi aa; AAudioStream* aaStream = nullptr;
template <class F> F sym(void* lib, const char* name) { return reinterpret_cast<F>(dlsym(lib, name)); }
bool loadAAudio() {
    if (aa.lib) return true;
    void* lib = dlopen("libaaudio.so", RTLD_NOW); if (!lib) return false;
    aa.createBuilder = sym<decltype(aa.createBuilder)>(lib, "AAudio_createStreamBuilder");
    aa.setFormat = sym<decltype(aa.setFormat)>(lib, "AAudioStreamBuilder_setFormat");
    aa.setChannels = sym<decltype(aa.setChannels)>(lib, "AAudioStreamBuilder_setChannelCount");
    aa.setRate = sym<decltype(aa.setRate)>(lib, "AAudioStreamBuilder_setSampleRate");
    aa.setPerformance = sym<decltype(aa.setPerformance)>(lib, "AAudioStreamBuilder_setPerformanceMode");
    aa.setCallback = sym<decltype(aa.setCallback)>(lib, "AAudioStreamBuilder_setDataCallback");
    aa.open = sym<decltype(aa.open)>(lib, "AAudioStreamBuilder_openStream");
    aa.destroyBuilder = sym<decltype(aa.destroyBuilder)>(lib, "AAudioStreamBuilder_delete");
    aa.start = sym<decltype(aa.start)>(lib, "AAudioStream_requestStart");
    aa.stop = sym<decltype(aa.stop)>(lib, "AAudioStream_requestStop");
    aa.close = sym<decltype(aa.close)>(lib, "AAudioStream_close");
    if (!aa.createBuilder || !aa.setFormat || !aa.setChannels || !aa.setRate || !aa.setPerformance || !aa.setCallback || !aa.open ||
        !aa.destroyBuilder || !aa.start || !aa.stop || !aa.close) return false;
    aa.lib = lib; return true;
}
aaudio_data_callback_result_t onAAudio(AAudioStream*, void*, void* data, int32_t frames) {
    fillSound(static_cast<float*>(data), frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
bool startAAudio() {
    if (!loadAAudio()) return false;
    AAudioStreamBuilder* b = nullptr;
    if (aa.createBuilder(&b) != AAUDIO_OK) return false;
    aa.setFormat(b, AAUDIO_FORMAT_PCM_FLOAT); aa.setChannels(b, 2); aa.setRate(b, 44100);
    aa.setPerformance(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY); aa.setCallback(b, onAAudio, nullptr);
    bool ok = aa.open(b, &aaStream) == AAUDIO_OK;
    aa.destroyBuilder(b);
    if (ok) ok = aa.start(aaStream) == AAUDIO_OK;
    if (!ok && aaStream) { aa.close(aaStream); aaStream = nullptr; }
    return ok;
}
void stopAAudio() { if (aaStream) { aa.stop(aaStream); aa.close(aaStream); aaStream = nullptr; } }

// OpenSL ES: 16-bit stereo at 44.1 kHz, four buffers of 1024 frames, refilled as each one finishes.
constexpr int SL_FRAMES = 1024, SL_BUFFERS = 4;
struct SlApi { SLObjectItf engine = nullptr, mix = nullptr, player = nullptr; SLPlayItf play = nullptr; SLAndroidSimpleBufferQueueItf queue = nullptr; void* lib = nullptr; int oldest = 0; };
SlApi sl; int16_t slPcm[SL_BUFFERS][SL_FRAMES * 2]; float slMix[SL_FRAMES * 2];
void slFill(int b) {
    fillSound(slMix, SL_FRAMES);
    for (int i = 0; i < SL_FRAMES * 2; i++) slPcm[b][i] = int16_t(std::max(-1.f, std::min(1.f, slMix[i])) * 32767);
    (*sl.queue)->Enqueue(sl.queue, slPcm[b], sizeof slPcm[b]);
}
void SLAPIENTRY onSl(SLAndroidSimpleBufferQueueItf, void*) { slFill(sl.oldest); sl.oldest = (sl.oldest + 1) % SL_BUFFERS; }
bool startSl() {
    sl.lib = dlopen("libOpenSLES.so", RTLD_NOW); if (!sl.lib) return false;
    auto create = sym<SLresult (*)(SLObjectItf*, SLuint32, const SLEngineOption*, SLuint32, const SLInterfaceID*, const SLboolean*)>(sl.lib, "slCreateEngine");
    auto engineId = sym<SLInterfaceID*>(sl.lib, "SL_IID_ENGINE"), mixId = sym<SLInterfaceID*>(sl.lib, "SL_IID_OUTPUTMIX");
    auto queueId = sym<SLInterfaceID*>(sl.lib, "SL_IID_ANDROIDSIMPLEBUFFERQUEUE"), playId = sym<SLInterfaceID*>(sl.lib, "SL_IID_PLAY");
    if (!create || !engineId || !mixId || !queueId || !playId) return false;
    SLEngineItf engineItf = nullptr;
    if (create(&sl.engine, 0, nullptr, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return false;
    if ((*sl.engine)->Realize(sl.engine, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;
    if ((*sl.engine)->GetInterface(sl.engine, *engineId, &engineItf) != SL_RESULT_SUCCESS) return false;
    if ((*engineItf)->CreateOutputMix(engineItf, &sl.mix, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return false;
    (*sl.mix)->Realize(sl.mix, SL_BOOLEAN_FALSE);
    SLDataLocator_AndroidSimpleBufferQueue in = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, SL_BUFFERS};
    SLDataFormat_PCM pcm = {SL_DATAFORMAT_PCM, 2, SL_SAMPLINGRATE_44_1, SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16, SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT, SL_BYTEORDER_LITTLEENDIAN};
    SLDataSource src = {&in, &pcm};
    SLDataLocator_OutputMix out = {SL_DATALOCATOR_OUTPUTMIX, sl.mix}; SLDataSink snk = {&out, nullptr};
    const SLInterfaceID ids[] = {*queueId, *playId}; const SLboolean req[] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_TRUE};
    if ((*engineItf)->CreateAudioPlayer(engineItf, &sl.player, &src, &snk, 2, ids, req) != SL_RESULT_SUCCESS) return false;
    if ((*sl.player)->Realize(sl.player, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;
    (*sl.player)->GetInterface(sl.player, *playId, &sl.play);
    (*sl.player)->GetInterface(sl.player, *queueId, &sl.queue);
    if (!sl.play || !sl.queue) return false;
    (*sl.queue)->RegisterCallback(sl.queue, onSl, nullptr);
    for (int b = 0; b < SL_BUFFERS; b++) slFill(b);
    sl.oldest = 0;
    return (*sl.play)->SetPlayState(sl.play, SL_PLAYSTATE_PLAYING) == SL_RESULT_SUCCESS;
}
void stopSl() {
    if (sl.play) (*sl.play)->SetPlayState(sl.play, SL_PLAYSTATE_STOPPED);
    if (sl.player) (*sl.player)->Destroy(sl.player);
    if (sl.mix) (*sl.mix)->Destroy(sl.mix);
    if (sl.engine) (*sl.engine)->Destroy(sl.engine);
    sl = SlApi{}; sl.lib = nullptr;
}

// Keeps stdout and stderr, which the self-test and tools print to, in the log.
void redirectStdio() {
    int fds[2]; if (pipe(fds) != 0) return;
    dup2(fds[1], STDOUT_FILENO); dup2(fds[1], STDERR_FILENO); std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::thread([fd = fds[0]] {
        char buf[1024]; ssize_t n;
        while ((n = read(fd, buf, sizeof buf - 1)) > 0) { buf[n] = 0; __android_log_write(ANDROID_LOG_INFO, "Saltmarket", buf); }
    }).detach();
}

// Text for the font rasteriser and the PNG decoder. Both are the phone's own, so no third-party code ships with the game.
bool decodePng(const std::string& name, int& w, int& h, std::vector<uint8_t>& out) {
    JNIEnv* env = jni(); if (!env) return false;
    bool ok = false;
    jclass ctx = env->GetObjectClass(act->clazz);
    jobject assets = env->CallObjectMethod(act->clazz, env->GetMethodID(ctx, "getAssets", "()Landroid/content/res/AssetManager;")); clearJava(env);
    jmethodID open = assets ? env->GetMethodID(env->GetObjectClass(assets), "open", "(Ljava/lang/String;)Ljava/io/InputStream;") : nullptr; clearJava(env);
    jobject stream = open ? env->CallObjectMethod(assets, open, env->NewStringUTF(name.c_str())) : nullptr; clearJava(env);
    if (!stream) return false;
    jclass optCls = env->FindClass("android/graphics/BitmapFactory$Options"); clearJava(env);
    jobject opts = env->NewObject(optCls, env->GetMethodID(optCls, "<init>", "()V")); clearJava(env);
    env->SetBooleanField(opts, env->GetFieldID(optCls, "inPremultiplied", "Z"), JNI_FALSE); clearJava(env);  // straight alpha, as the Windows path reads it
    jclass bf = env->FindClass("android/graphics/BitmapFactory"); clearJava(env);
    jmethodID decode = env->GetStaticMethodID(bf, "decodeStream", "(Ljava/io/InputStream;Landroid/graphics/Rect;Landroid/graphics/BitmapFactory$Options;)Landroid/graphics/Bitmap;"); clearJava(env);
    jobject bmp = decode ? env->CallStaticObjectMethod(bf, decode, stream, nullptr, opts) : nullptr; clearJava(env);
    if (bmp) {
        AndroidBitmapInfo info{};
        if (AndroidBitmap_getInfo(env, bmp, &info) == 0 && info.format == ANDROID_BITMAP_FORMAT_RGBA_8888) {
            void* px = nullptr;
            if (AndroidBitmap_lockPixels(env, bmp, &px) == 0) {
                w = int(info.width); h = int(info.height); out.resize(size_t(w) * size_t(h) * 4);
                for (int y = 0; y < h; y++) memcpy(&out[size_t(y) * size_t(w) * 4], static_cast<uint8_t*>(px) + size_t(y) * info.stride, size_t(w) * 4);
                AndroidBitmap_unlockPixels(env, bmp); ok = true;
            }
        }
        env->DeleteLocalRef(bmp);
    }
    return ok;
}

std::string intentExtra(const std::string& key) {
    JNIEnv* env = jni(); if (!env) return "";
    jclass ctx = env->GetObjectClass(act->clazz);
    jobject intent = env->CallObjectMethod(act->clazz, env->GetMethodID(ctx, "getIntent", "()Landroid/content/Intent;")); clearJava(env);
    if (!intent) return "";
    jmethodID extra = env->GetMethodID(env->GetObjectClass(intent), "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;"); clearJava(env);
    jstring value = extra ? static_cast<jstring>(env->CallObjectMethod(intent, extra, env->NewStringUTF(key.c_str()))) : nullptr; clearJava(env);
    if (!value) return "";
    const char* c = env->GetStringUTFChars(value, nullptr); std::string s = c; env->ReleaseStringUTFChars(value, c);
    return s;
}

// A plain message: a small Java class in the APK shows a toast on the interface thread.
void showNotice(const std::string& text) {
    JNIEnv* env = jni(); if (!env || !act) return;
    jclass ctx = env->GetObjectClass(act->clazz);
    jmethodID getLoader = env->GetMethodID(ctx, "getClassLoader", "()Ljava/lang/ClassLoader;"); clearJava(env);
    jobject loader = getLoader ? env->CallObjectMethod(act->clazz, getLoader) : nullptr; clearJava(env);
    jmethodID loadClass = loader ? env->GetMethodID(env->GetObjectClass(loader), "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;") : nullptr; clearJava(env);
    jclass notice = loadClass ? static_cast<jclass>(env->CallObjectMethod(loader, loadClass, env->NewStringUTF("com.saltmarket.game.Notice"))) : nullptr; clearJava(env);
    jmethodID show = notice ? env->GetStaticMethodID(notice, "show", "(Landroid/app/Activity;Ljava/lang/String;)V") : nullptr; clearJava(env);
    if (show) { env->CallStaticVoidMethod(notice, show, act->clazz, env->NewStringUTF(text.c_str())); clearJava(env); }
}
}  // namespace

// ---------------------------------------------------------------- the platform interface

namespace platform {
bool create(int, int, const char*, bool) {
    // the system hands over the window a little after the activity starts
    for (;;) {
        if (windowUp) { note("window and context ready"); return true; }
        if (noEs3 || app->destroyRequested) { note("no window: es3 missing or destroyed"); return false; }
        processOne(true);
    }
}
bool pump(Input& in) {
    input = &in;
    for (;;) {
        if (app->destroyRequested) return false;
        if (suspendPending || resumePending) return true;  // the game saves or wakes up first
        bool blocked = paused || !windowUp;
        processOne(blocked);
        if (!blocked) {
            // drain what is queued, then go on with the frame
            void* data = nullptr; int ident;
            while ((ident = ALooper_pollOnce(0, nullptr, nullptr, &data)) >= 0 || ident == ALOOPER_POLL_CALLBACK) { if (data) { auto* s = static_cast<android_poll_source*>(data); s->process(app, s); } if (app->destroyRequested || suspendPending) break; }
            return !app->destroyRequested;
        }
    }
}
void swap() { if (display != EGL_NO_DISPLAY && surface != EGL_NO_SURFACE) eglSwapBuffers(display, surface); }
void size(int& w, int& h) {
    w = h = 1;
    if (app && app->window) { w = std::max(1, ANativeWindow_getWidth(app->window)); h = std::max(1, ANativeWindow_getHeight(app->window)); }
}
void captureMouse(bool) {}
void toggleFullscreen() {}
void vsync(bool on) { if (display != EGL_NO_DISPLAY) eglSwapInterval(display, on ? 1 : 0); }
float refreshRate() {
    static float rate = 60; static double asked = -10; if (now() - asked < 2) return rate;
    asked = now();
    JNIEnv* env = jni(); if (!env || !act || env->PushLocalFrame(8) != 0) return rate;
    jmethodID manager = env->GetMethodID(env->GetObjectClass(act->clazz), "getWindowManager", "()Landroid/view/WindowManager;"); clearJava(env);
    jobject wm = manager ? env->CallObjectMethod(act->clazz, manager) : nullptr; clearJava(env);
    jmethodID getDisplay = wm ? env->GetMethodID(env->GetObjectClass(wm), "getDefaultDisplay", "()Landroid/view/Display;") : nullptr; clearJava(env);
    jobject screen = getDisplay ? env->CallObjectMethod(wm, getDisplay) : nullptr; clearJava(env);
    jmethodID get = screen ? env->GetMethodID(env->GetObjectClass(screen), "getRefreshRate", "()F") : nullptr; clearJava(env);
    float r = get ? env->CallFloatMethod(screen, get) : 0; clearJava(env);
    env->PopLocalFrame(nullptr);
    if (r >= 20 && r <= 500) rate = r;
    return rate;
}
double cpuTime() { timespec t{}; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return double(t.tv_sec) + double(t.tv_nsec) * 1e-9; }
void trace(const std::string& line) { __android_log_print(ANDROID_LOG_INFO, "Saltmarket", "%s", line.c_str()); }
double now() { static double start = clockNow(); return clockNow() - start; }
void fatal(const std::string& m) {
    log("STOPPED: " + m);
    __android_log_print(ANDROID_LOG_FATAL, "Saltmarket", "%s", m.c_str());
    _exit(1);
}
void notice(const std::string& m) { log("notice: " + m); showNotice(m); }

static FILE* logFile() { static FILE* f = fopen(savePath("log.txt").c_str(), "w"); return f; }
void log(const std::string& line) {
    __android_log_print(ANDROID_LOG_INFO, "Saltmarket", "%s", line.c_str());
    if (FILE* f = logFile()) { fprintf(f, "%7.2f  %s\n", now(), line.c_str()); fflush(f); }
}
std::string assetPath(const std::string& rel) { return ASSET + rel; }
std::string savePath(const std::string& file) { return std::string(act ? act->internalDataPath : "/data/local/tmp") + "/" + file; }
std::string readFile(const std::string& path) {
    std::string s;
    if (path.compare(0, strlen(ASSET), ASSET) == 0) {  // read from inside the APK
        AAsset* a = AAssetManager_open(act->assetManager, path.c_str() + strlen(ASSET), AASSET_MODE_BUFFER);
        if (!a) return s;
        s.assign(static_cast<const char*>(AAsset_getBuffer(a)), size_t(AAsset_getLength(a)));
        AAsset_close(a); return s;
    }
    if (FILE* f = fopen(path.c_str(), "rb")) { char b[65536]; for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) s.append(b, n); fclose(f); }
    return s;
}
bool loadImage(const std::string& path, int& w, int& h, std::vector<uint8_t>& rgba) {
    std::string name = path.compare(0, strlen(ASSET), ASSET) == 0 ? path.substr(strlen(ASSET)) : path;
    return decodePng(name, w, h, rgba);
}

// Fonts are the phone's own: Roboto-style sans for the interface, a serif for the sign.
FontFace openFont(const wchar_t* name, int weight, int px) {
    FontFace f; JNIEnv* env = jni(); if (!env) return f;
    bool serif = std::wstring(name).find(L"Georgia") != std::wstring::npos;
    jclass tf = env->FindClass("android/graphics/Typeface"); clearJava(env);
    jobject face = env->CallStaticObjectMethod(tf, env->GetStaticMethodID(tf, "create", "(Ljava/lang/String;I)Landroid/graphics/Typeface;"), env->NewStringUTF(serif ? "serif" : "sans-serif"), weight >= 600 ? 1 : 0); clearJava(env);
    jclass paintCls = env->FindClass("android/graphics/Paint"); clearJava(env);
    jobject paint = env->NewObject(paintCls, env->GetMethodID(paintCls, "<init>", "(I)V"), 1); clearJava(env);  // ANTI_ALIAS_FLAG
    env->CallObjectMethod(paint, env->GetMethodID(paintCls, "setTypeface", "(Landroid/graphics/Typeface;)Landroid/graphics/Typeface;"), face); clearJava(env);
    env->CallVoidMethod(paint, env->GetMethodID(paintCls, "setTextSize", "(F)V"), float(px)); clearJava(env);
    jclass fmCls = env->FindClass("android/graphics/Paint$FontMetrics"); clearJava(env);
    jobject fm = env->NewObject(fmCls, env->GetMethodID(fmCls, "<init>", "()V")); clearJava(env);
    // Paint.getFontMetrics(FontMetrics) returns the line spacing as a float
    env->CallFloatMethod(paint, env->GetMethodID(paintCls, "getFontMetrics", "(Landroid/graphics/Paint$FontMetrics;)F"), fm); clearJava(env);
    float ascent = -env->GetFloatField(fm, env->GetFieldID(fmCls, "ascent", "F")), descent = env->GetFloatField(fm, env->GetFieldID(fmCls, "descent", "F")); clearJava(env);
    f.dc = env->NewGlobalRef(paint); f.ascent = ascent; f.height = ascent + descent;
    return f;
}
GlyphBitmap glyph(const FontFace& f, uint32_t ch) {
    GlyphBitmap g; JNIEnv* env = jni(); if (!env || !f.dc || ch < 32 || ch > 126) return g;
    jobject paint = static_cast<jobject>(f.dc); jclass paintCls = env->GetObjectClass(paint);
    char one[2] = {char(ch), 0}; jstring s = env->NewStringUTF(one);
    g.advance = env->CallFloatMethod(paint, env->GetMethodID(paintCls, "measureText", "(Ljava/lang/String;)F"), s); clearJava(env);
    jclass rectCls = env->FindClass("android/graphics/Rect"); clearJava(env);
    jobject rect = env->NewObject(rectCls, env->GetMethodID(rectCls, "<init>", "()V")); clearJava(env);
    env->CallVoidMethod(paint, env->GetMethodID(paintCls, "getTextBounds", "(Ljava/lang/String;IILandroid/graphics/Rect;)V"), s, 0, 1, rect); clearJava(env);
    int left = env->GetIntField(rect, env->GetFieldID(rectCls, "left", "I")), top = env->GetIntField(rect, env->GetFieldID(rectCls, "top", "I"));
    int right = env->GetIntField(rect, env->GetFieldID(rectCls, "right", "I")), bottom = env->GetIntField(rect, env->GetFieldID(rectCls, "bottom", "I")); clearJava(env);
    int w = right - left, h = bottom - top;
    if (w <= 0 || h <= 0) return g;
    g.w = w; g.h = h; g.ox = left; g.oy = -top;
    // draw the glyph into an alpha-only bitmap and keep the pixels that are mostly ink
    jclass bmpCls = env->FindClass("android/graphics/Bitmap"); clearJava(env);
    jclass cfgCls = env->FindClass("android/graphics/Bitmap$Config"); clearJava(env);
    jobject alpha8 = env->GetStaticObjectField(cfgCls, env->GetStaticFieldID(cfgCls, "ALPHA_8", "Landroid/graphics/Bitmap$Config;")); clearJava(env);
    jobject bmp = env->CallStaticObjectMethod(bmpCls, env->GetStaticMethodID(bmpCls, "createBitmap", "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;"), w, h, alpha8); clearJava(env);
    if (!bmp) return g;
    jclass canCls = env->FindClass("android/graphics/Canvas"); clearJava(env);
    jobject canvas = env->NewObject(canCls, env->GetMethodID(canCls, "<init>", "(Landroid/graphics/Bitmap;)V"), bmp); clearJava(env);
    env->CallVoidMethod(paint, env->GetMethodID(paintCls, "setColor", "(I)V"), int(0xFFFFFFFFu)); clearJava(env);
    env->CallVoidMethod(canvas, env->GetMethodID(canCls, "drawText", "(Ljava/lang/String;FFLandroid/graphics/Paint;)V"), s, float(-left), float(-top), paint); clearJava(env);
    void* px = nullptr; AndroidBitmapInfo info{};
    if (AndroidBitmap_getInfo(env, bmp, &info) == 0 && AndroidBitmap_lockPixels(env, bmp, &px) == 0) {
        g.on.assign(size_t(w) * size_t(h), 0);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) g.on[size_t(y * w + x)] = static_cast<uint8_t*>(px)[size_t(y) * info.stride + size_t(x)] >= 128;
        AndroidBitmap_unlockPixels(env, bmp);
    }
    return g;
}
void closeFont(FontFace& f) {
    JNIEnv* env = jni();
    if (env && f.dc) env->DeleteGlobalRef(static_cast<jobject>(f.dc));
    f = {};
}

bool startAudio(std::function<void(float*, int)> fill) {
    fillSound = std::move(fill);
    if (startAAudio()) { note("sound: AAudio"); return true; }
    if (startSl()) { note("sound: OpenSL ES"); return true; }
    note("sound: none available");
    return false;
}
void stopAudio() { stopAAudio(); stopSl(); }

bool touchScreen() { return true; }
float uiDensity() {
    int dpi = app && app->config ? AConfiguration_getDensity(app->config) : 0;
    if (dpi <= 0 || dpi > 1000) dpi = 160;  // "any" or unknown: assume the baseline density
    return float(dpi) / 160.f;
}
void showKeyboard(bool on) { if (act) { if (on) ANativeActivity_showSoftInput(act, 0x2); else ANativeActivity_hideSoftInput(act, 0); } }
void wifiLock(bool on) {
    JNIEnv* env = jni(); if (!env || !act) return;
    if (!multicast && on) {  // Wi-Fi drops broadcasts unless a multicast lock is held, and the shop list is found by broadcast
        jclass ctx = env->GetObjectClass(act->clazz);
        jobject wm = env->CallObjectMethod(act->clazz, env->GetMethodID(ctx, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"), env->NewStringUTF("wifi")); clearJava(env);
        if (!wm) return;
        jclass wmCls = env->GetObjectClass(wm);
        jmethodID create = env->GetMethodID(wmCls, "createMulticastLock", "(Ljava/lang/String;)Landroid/net/wifi/WifiManager$MulticastLock;"); clearJava(env);
        jobject lock = create ? env->CallObjectMethod(wm, create, env->NewStringUTF("saltmarket")) : nullptr; clearJava(env);
        if (!lock) return;
        multicast = env->NewGlobalRef(lock);
        jmethodID ref = env->GetMethodID(env->GetObjectClass(multicast), "setReferenceCounted", "(Z)V"); clearJava(env);
        if (ref) { env->CallVoidMethod(multicast, ref, JNI_FALSE); clearJava(env); }
    }
    if (!multicast) return;
    jmethodID acquire = env->GetMethodID(env->GetObjectClass(multicast), on ? "acquire" : "release", "()V"); clearJava(env);
    if (acquire && on != lockHeld) { env->CallVoidMethod(multicast, acquire); clearJava(env); lockHeld = on; }
}
bool takeSuspend() { bool v = suspendPending; suspendPending = false; return v; }
bool takeResume() { bool v = resumePending; resumePending = false; return v; }
bool takeLowMemory() { bool v = lowMemory; lowMemory = false; return v; }
unsigned contextGeneration() { return generation; }
std::string launchMode() { return intentExtra("saltmarket.mode"); }
std::string launchExtra(const std::string& key) { return intentExtra(key); }
float residentMb() {
    long pages = 0, rss = 0; FILE* f = fopen("/proc/self/statm", "r");
    if (!f) return 0;
    if (fscanf(f, "%ld %ld", &pages, &rss) != 2) rss = 0;
    fclose(f);
    return float(rss) * float(sysconf(_SC_PAGESIZE)) / (1024.f * 1024.f);
}
float totalRamMb() {
    FILE* f = fopen("/proc/meminfo", "r"); if (!f) return 0;
    char line[256]; float mb = 0;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "MemTotal: %f kB", &mb) == 1) break;
    fclose(f);
    return mb / 1024.f;
}
}  // namespace platform

// The system calls this on its own thread. Everything else runs from runGame, as on Windows.
void android_main(android_app* a) {
    app = a; act = a->activity; vm = act->vm;
    jni();  // attaches this thread to the Java VM
    a->onAppCmd = onCommand; a->onInputEvent = onInput;
    redirectStdio();
    std::string mode = platform::launchMode();
    char program[] = "saltmarket"; std::string arg = mode;
    char* argv[] = {program, arg.empty() ? nullptr : arg.data(), nullptr};
    int argc = arg.empty() ? 1 : 2;
    int code = runGame(argc, argv);
    platform::log("exit " + std::to_string(code));
    if (code == 2) {  // no OpenGL ES 3.0: the message is shown, then the app closes without a crash
        std::this_thread::sleep_for(std::chrono::seconds(4));
        ANativeActivity_finish(act);
        return;
    }
    if (!mode.empty()) _exit(code);  // a test run ends the process so the caller can read the code
}
