// Android: a NativeActivity with OpenGL ES 3.0, AAudio, the APK's assets, and JNI for the few services only Java has
// (fonts, PNG decoding, the Wi-Fi multicast lock, the soft keyboard's characters, the start-up intent).
#include <aaudio/AAudio.h>
#include <android/asset_manager.h>
#include <android/configuration.h>
#include <android/bitmap.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <jni.h>
#include <unistd.h>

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
bool windowUp = false, paused = false, suspendPending = false, resumePending = false, lockHeld = false;
unsigned generation = 0;
Input* input = nullptr;
AAudioStream* stream = nullptr; std::function<void(float*, int)> fillSound;
jobject multicast = nullptr, charMap = nullptr;  // global references

JNIEnv* jni() {
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) vm->AttachCurrentThread(&env, nullptr);
    return env;
}
void clearJava(JNIEnv* env) { if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); } }
double clockNow() { timespec t{}; clock_gettime(CLOCK_MONOTONIC, &t); return double(t.tv_sec) + double(t.tv_nsec) * 1e-9; }
const char* const ASSET = "@asset/";

// ---------------------------------------------------------------- graphics context

bool makeContext(ANativeWindow* win) {
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) return false;
    const EGLint attribs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_NONE};
    EGLConfig config = nullptr; EGLint count = 0;
    if (!eglChooseConfig(display, attribs, &config, 1, &count) || !count) return false;
    EGLint format = 0; eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &format); ANativeWindow_setBuffersGeometry(win, 0, 0, format);
    surface = eglCreateWindowSurface(display, config, win, nullptr); if (surface == EGL_NO_SURFACE) return false;
    const EGLint ctx[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctx); if (context == EGL_NO_CONTEXT) return false;
    if (!eglMakeCurrent(display, surface, surface, context)) return false;
    eglSwapInterval(display, 1);
    platform::log(std::string("graphics ") + reinterpret_cast<const char*>(glGetString(GL_RENDERER)) + ", " + reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
    platform::log(std::string("driver ") + reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    return true;
}
void dropContext() {
    if (display == EGL_NO_DISPLAY) return;
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
    if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
    surface = EGL_NO_SURFACE; context = EGL_NO_CONTEXT;
}

// Keeps the screen on, stays out of camera cut-outs and hides the navigation bar where the phone allows it.
void setupWindow() {
    JNIEnv* env = jni(); if (!env || !act->clazz) return;
    jclass ctx = env->GetObjectClass(act->clazz);
    jmethodID getWindow = env->GetMethodID(ctx, "getWindow", "()Landroid/view/Window;"); clearJava(env);
    if (!getWindow) return;
    jobject window = env->CallObjectMethod(act->clazz, getWindow); clearJava(env); if (!window) return;
    jclass winCls = env->GetObjectClass(window);
    jmethodID addFlags = env->GetMethodID(winCls, "addFlags", "(I)V");
    if (addFlags) { env->CallVoidMethod(window, addFlags, 0x80); clearJava(env); }  // FLAG_KEEP_SCREEN_ON
    jmethodID getAttrs = env->GetMethodID(winCls, "getAttributes", "()Landroid/view/WindowManager$LayoutParams;"); clearJava(env);
    jmethodID setAttrs = env->GetMethodID(winCls, "setAttributes", "(Landroid/view/WindowManager$LayoutParams;)V"); clearJava(env);
    if (getAttrs && setAttrs) {
        jobject attrs = env->CallObjectMethod(window, getAttrs); clearJava(env);
        if (attrs) {
            jclass lp = env->GetObjectClass(attrs);
            jfieldID cutout = env->GetFieldID(lp, "layoutInDisplayCutoutMode", "I"); clearJava(env);  // Android 9 and later
            if (cutout) env->SetIntField(attrs, cutout, 2);  // LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER
            env->CallVoidMethod(window, setAttrs, attrs); clearJava(env);
        }
    }
    jmethodID getDecor = env->GetMethodID(winCls, "getDecorView", "()Landroid/view/View;"); clearJava(env);
    if (!getDecor) return;
    jobject decor = env->CallObjectMethod(window, getDecor); clearJava(env); if (!decor) return;
    jmethodID setVis = env->GetMethodID(env->GetObjectClass(decor), "setSystemUiVisibility", "(I)V"); clearJava(env);
    // immersive sticky | hide navigation | fullscreen | layout stable | layout hide navigation | layout fullscreen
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
    jchar c = env->CallCharMethod(charMap, env->GetMethodID(env->GetObjectClass(charMap), "get", "(II)C"), code, meta); clearJava(env);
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
            if (a->window && makeContext(a->window)) { windowUp = true; generation++; setupWindow(); }
            break;
        case APP_CMD_TERM_WINDOW: dropContext(); windowUp = false; break;
        case APP_CMD_PAUSE: if (!paused) { paused = true; suspendPending = true; } break;
        case APP_CMD_RESUME: if (paused) { paused = false; resumePending = true; } break;
    }
}

// Waits for the system's events, or for at least the ones already here when the game is running.
void processOne(bool block) {
    void* data = nullptr;
    int ident = ALooper_pollOnce(block ? -1 : 0, nullptr, nullptr, &data);
    if (data) { auto* source = static_cast<android_poll_source*>(data); source->process(app, source); }
    (void)ident;
}

// ---------------------------------------------------------------- sound

aaudio_data_callback_result_t onSound(AAudioStream*, void*, void* data, int32_t frames) {
    fillSound(static_cast<float*>(data), frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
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

std::string intentMode() {
    JNIEnv* env = jni(); if (!env) return "";
    jclass ctx = env->GetObjectClass(act->clazz);
    jobject intent = env->CallObjectMethod(act->clazz, env->GetMethodID(ctx, "getIntent", "()Landroid/content/Intent;")); clearJava(env);
    if (!intent) return "";
    jmethodID extra = env->GetMethodID(env->GetObjectClass(intent), "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;"); clearJava(env);
    jstring value = extra ? static_cast<jstring>(env->CallObjectMethod(intent, extra, env->NewStringUTF("saltmarket.mode"))) : nullptr; clearJava(env);
    if (!value) return "";
    const char* c = env->GetStringUTFChars(value, nullptr); std::string s = c; env->ReleaseStringUTFChars(value, c);
    return s;
}
}  // namespace

// ---------------------------------------------------------------- the platform interface

namespace platform {
bool create(int, int, const char*, bool) {
    // the system hands over the window a little after the activity starts
    while (!windowUp && !app->destroyRequested) processOne(true);
    return windowUp;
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
double now() { static double start = clockNow(); return clockNow() - start; }
void fatal(const std::string& m) {
    log("STOPPED: " + m);
    __android_log_print(ANDROID_LOG_FATAL, "Saltmarket", "%s", m.c_str());
    _exit(1);
}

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
    env->CallVoidMethod(paint, env->GetMethodID(paintCls, "getFontMetrics", "(Landroid/graphics/Paint$FontMetrics;)V"), fm); clearJava(env);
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
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT); AAudioStreamBuilder_setChannelCount(b, 2); AAudioStreamBuilder_setSampleRate(b, 44100);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY); AAudioStreamBuilder_setDataCallback(b, onSound, nullptr);
    bool ok = AAudioStreamBuilder_openStream(b, &stream) == AAUDIO_OK;
    AAudioStreamBuilder_delete(b);
    if (ok) ok = AAudioStream_requestStart(stream) == AAUDIO_OK;
    if (!ok && stream) { AAudioStream_close(stream); stream = nullptr; }
    return ok;
}
void stopAudio() {
    if (!stream) return;
    AAudioStream_requestStop(stream); AAudioStream_close(stream); stream = nullptr;
}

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
        jobject lock = env->CallObjectMethod(wm, env->GetMethodID(wmCls, "createMulticastLock", "(Ljava/lang/String;)Landroid/net/wifi/WifiManager$MulticastLock;"), env->NewStringUTF("saltmarket")); clearJava(env);
        if (!lock) return;
        multicast = env->NewGlobalRef(lock);
        env->CallVoidMethod(multicast, env->GetMethodID(env->GetObjectClass(multicast), "setReferenceCounted", "(Z)V"), JNI_FALSE); clearJava(env);
    }
    if (!multicast) return;
    jmethodID acquire = env->GetMethodID(env->GetObjectClass(multicast), on ? "acquire" : "release", "()V"); clearJava(env);
    if (acquire && on != lockHeld) { env->CallVoidMethod(multicast, acquire); clearJava(env); lockHeld = on; }
}
bool takeSuspend() { bool v = suspendPending; suspendPending = false; return v; }
bool takeResume() { bool v = resumePending; resumePending = false; return v; }
unsigned contextGeneration() { return generation; }
std::string launchMode() { return intentMode(); }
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
    if (!mode.empty()) _exit(code);  // a test run ends the process so the caller can read the code
}
