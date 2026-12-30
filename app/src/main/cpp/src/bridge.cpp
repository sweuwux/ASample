#include "bridge.h"

#include <thread>
#include <chrono>
#include <atomic>
#include <mutex>
#include <condition_variable>

#include <jni.h>
#include <android/native_window_jni.h>
#include <android/log.h>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include "back/files.h"

namespace bridge {
    namespace {
        struct {
            std::atomic<bool> running = false;
            std::thread loop;
        } thread;

        struct {
            JavaVM* jvm = nullptr;
            jobject mainActivity = nullptr;
            jmethodID requestStoragePerm = nullptr;
        } jni;

        struct {
            std::mutex mtx;
            std::condition_variable cv;
            ANativeWindow* current = nullptr;
            ANativeWindow* pending = nullptr;
            bool dirty = false;
        } win;

        struct {
            EGLDisplay display = EGL_NO_DISPLAY;
            EGLConfig config = nullptr;
            EGLContext context = EGL_NO_CONTEXT;
            EGLSurface surface = EGL_NO_SURFACE;
        } egl;

        inline JNIEnv* attachEnv() {
            JNIEnv* env = nullptr;
            if (!jni.jvm) return nullptr;
            jni.jvm->AttachCurrentThread(&env, nullptr);
            return env;
        }

        inline void detachEnv() {
            if (jni.jvm) jni.jvm->DetachCurrentThread();
        }

        void loop() {

            egl.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
            eglInitialize(egl.display, nullptr, nullptr);

            const EGLint configAttrs[] = {
                EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                EGL_RED_SIZE, 8,
                EGL_GREEN_SIZE, 8,
                EGL_BLUE_SIZE, 8,
                EGL_ALPHA_SIZE, 8,
                EGL_NONE
            };
            int configs = 0;
            eglChooseConfig(egl.display, configAttrs, &egl.config, 1, &configs);
            __android_log_print(ANDROID_LOG_INFO, "ASample", configs ? "EGLConfig good" : "EGLConfig bad");

            const EGLint contextAttrs[] = {
                EGL_CONTEXT_CLIENT_VERSION, 3,
                EGL_NONE
            };
            egl.context = eglCreateContext(egl.display, egl.config, EGL_NO_CONTEXT, contextAttrs);

            __android_log_print(ANDROID_LOG_INFO, "ASample", "Loop have begun");
            while (thread.running.load()) {
                {
                    std::lock_guard<std::mutex> lock(win.mtx);
                    if (win.dirty) {
                        if (egl.surface != EGL_NO_SURFACE) {
                            eglMakeCurrent(egl.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
                            eglDestroySurface(egl.display, egl.surface);
                            egl.surface = EGL_NO_SURFACE;
                        }
                        if (win.current) ANativeWindow_release(win.current);
                        win.current = win.pending;
                        win.pending = nullptr;
                        win.dirty = false;
                        win.cv.notify_all();
                        if (win.current) {
                            egl.surface = eglCreateWindowSurface(egl.display, egl.config, win.current, nullptr);
                            eglMakeCurrent(egl.display, egl.surface, egl.surface, egl.context);
                        }
                    }
                }


                if (egl.surface != EGL_NO_SURFACE && win.current) { // Развернуто
                    int w = ANativeWindow_getWidth(win.current);
                    int h = ANativeWindow_getHeight(win.current);

                    glViewport(0, 0, w, h);

                    static bool permGood = false;
                    static bool permRequested = false;
                    if (!hasStoragePerm()) {
                        if (!permRequested) {
                            permRequested = true;
                            requestStoragePerm();
                        }
                    } else {
                        // Права выданы (тест для откладки)
                        if (!permGood) {
                            permGood = true;
                            __android_log_print(ANDROID_LOG_INFO, "ASample", "Perm good");
                            char tmp[] = "Hello, world!\n";
                            int fd = -1;
                            if (files::open(files::NO_DIR_FD, "/sdcard/test.txt", files::OPEN_WRITE, &fd) == files::GOOD) {
                                files::changeSize(fd, sizeof(tmp)-1);
                                size_t wr;
                                files::writeAt(fd, 0, tmp, sizeof(tmp)-1, &wr);
                                files::flush(fd);
                                files::close(fd);
                                __android_log_print(ANDROID_LOG_INFO, "ASample", wr == sizeof(tmp)-1 ? "Files good" : "Files bad");
                            } else {
                                __android_log_print(ANDROID_LOG_INFO, "ASample", "Files bad");
                            }
                        }
                    }

                    glClearColor(0.05f, 0.05f, 0.05f, 1.0f);
                    glClear(GL_COLOR_BUFFER_BIT);

                    eglSwapBuffers(egl.display, egl.surface);
                } else { // Свернуто
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
            }

            {
                std::lock_guard<std::mutex> lock(win.mtx);
                eglMakeCurrent(egl.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
                if (egl.surface != EGL_NO_SURFACE) eglDestroySurface(egl.display, egl.surface);
                if (egl.context != EGL_NO_CONTEXT) eglDestroyContext(egl.display, egl.context);
                if (egl.display != EGL_NO_DISPLAY) eglTerminate(egl.display);
                if (win.current) ANativeWindow_release(win.current);
                win.current = nullptr;
            }

            __android_log_print(ANDROID_LOG_INFO, "ASample", "Loop have ended");
        }
    }


    void requestStoragePerm() {
        JNIEnv* env = attachEnv();
        if (!env) return;
        if (!jni.mainActivity || !jni.requestStoragePerm) {
            detachEnv();
            return;
        }
        env->CallVoidMethod(jni.mainActivity, jni.requestStoragePerm);
        detachEnv();
    }
}

extern "C" {
// TODO: Доделать

JNIEXPORT jint JNI_OnLoad(JavaVM* vm, void* reserved) {
    bridge::jni.jvm = vm;
    return JNI_VERSION_1_6;
}

JNIEXPORT void JNICALL Java_sweuwux_asample_MainActivity_nativeOnCreate(JNIEnv* env, jobject act) {

    if (!bridge::jni.mainActivity) {
        bridge::jni.mainActivity = env->NewGlobalRef(act);
        jclass cls = env->GetObjectClass(act);
        bridge::jni.requestStoragePerm = env->GetMethodID(cls, "requestStoragePerm", "()V");
        env->DeleteLocalRef(cls);
    }

    bool expected = false;
    if (bridge::thread.running.compare_exchange_strong(expected, true)) {
        bridge::thread.loop = std::thread(bridge::loop);
    }


    __android_log_print(ANDROID_LOG_INFO, "ASample", "Activity have created");
}

JNIEXPORT void JNICALL Java_sweuwux_asample_MainActivity_nativeOnDestroy(JNIEnv* env, jobject act) {

    bridge::thread.running.store(false);
    bridge::win.cv.notify_all();
    if (bridge::thread.loop.joinable()) bridge::thread.loop.join();

    if (bridge::jni.mainActivity) {
        env->DeleteGlobalRef(bridge::jni.mainActivity);
        bridge::jni.mainActivity = nullptr;
        bridge::jni.requestStoragePerm = nullptr;
    }

    __android_log_print(ANDROID_LOG_INFO, "ASample", "Activity have destroyed");
}

JNIEXPORT void JNICALL Java_sweuwux_asample_MainActivity_nativeSetSurface(JNIEnv* env, jobject act, jobject surface) {
    std::lock_guard<std::mutex> lock(bridge::win.mtx);

    if (bridge::win.pending) ANativeWindow_release(bridge::win.pending);
    bridge::win.pending = ANativeWindow_fromSurface(env, surface);
    bridge::win.dirty = true;
    __android_log_print(ANDROID_LOG_INFO, "ASample", bridge::win.pending ? "Surface good" : "Surface bad");

}

JNIEXPORT void JNICALL Java_sweuwux_asample_MainActivity_nativeDestroySurface(JNIEnv* env, jobject act) {
    std::unique_lock<std::mutex> lock(bridge::win.mtx);

    if (bridge::win.pending) {
        ANativeWindow_release(bridge::win.pending);
        bridge::win.pending = nullptr;
    }
    bridge::win.dirty = true;

    bridge::win.cv.wait(
        lock, []() -> bool { return !bridge::win.dirty || !bridge::thread.running.load(); }
    );
    __android_log_print(ANDROID_LOG_INFO, "ASample", "Surface have destroyed");
}


}