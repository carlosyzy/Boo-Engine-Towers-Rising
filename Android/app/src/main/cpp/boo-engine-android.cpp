#include <jni.h>
#include <string>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>
#include "boo.h"
#include "log.h"
#include "engine.h"
#include "src/launch.h"
#include "core/platforms/android/android.h"
/**
 *  实例
 */
static JavaVM *g_jvm = nullptr;
static Engine *_mEngine = nullptr;
static Launch *_mLaunch = nullptr;
static Android *_mAndroid = nullptr;







// ============================================
// JNI_OnLoad - 库加载时调用
// ============================================
JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *reserved)
{
    LOGI("[Boo:JNI]::library loaded");
    g_jvm = vm;
    JNIEnv *env;
    if (vm->GetEnv((void **)&env, JNI_VERSION_1_6) != JNI_OK)
    {
        LOGE("[Boo:JNI]::Failed to get JNI environment");
        return JNI_ERR;
    }

    return JNI_VERSION_1_6;
}

// ============================================
// JNI_OnUnload - 库卸载时调用
// ============================================
JNIEXPORT void JNI_OnUnload(JavaVM *vm, void *reserved)
{
    LOGI("[Boo:JNI]::library unloading...");
    if (_mEngine != nullptr)
    {
        delete _mEngine;
        _mEngine = nullptr;
    }
    if (_mAndroid != nullptr)
    {
        delete _mAndroid;
        _mAndroid = nullptr;
    }

    g_jvm = nullptr;
}
// 引擎接口=========================================
/**
 * 初始化
 */
extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineInit(JNIEnv *env,jclass clazz,jstring name,jobject assetManager,jstring localFilesPath)  //jobject surface,
{
    LOGI("[Boo:JNI]::init engine");
    const char* nameChars = env->GetStringUTFChars(name, nullptr);
    _mEngine = new Engine(nameChars);
    //启动器
    _mLaunch = new Launch();
    LOGI("[Boo:JNI]::init Android");
    AAssetManager* _mAssetManager = AAssetManager_fromJava(env, assetManager);
    const char* localFilePathchars = env->GetStringUTFChars(localFilesPath, nullptr);
    _mAndroid = new Android(_mAssetManager,localFilePathchars);
    //初始引擎
    _mEngine->init(_mAndroid);
}
extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineSetSurface(JNIEnv *env,jclass clazz,jobject surface){

    if(_mAndroid == nullptr){
        LOGE("[Boo:JNI]::Engine Android Not Init");
        return;
    }
    LOGI("[Boo:JNI]::Engine Set Surface");
    ANativeWindow* _mNativeWindow = ANativeWindow_fromSurface(env, surface);
    _mAndroid->setANativeWindow(_mNativeWindow);
}
extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineSurfaceResize(JNIEnv* env,jclass clazz) {
    if (_mAndroid == nullptr){
        return;
    }
    LOGI("[Boo:JNI]::Engine Resize Surface");
    _mAndroid->updateSize();
}
extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineSurfaceTouch(JNIEnv* env,jclass clazz, jint action,jfloat x,jfloat y) {
    if (_mAndroid == nullptr){
        return;
    }
    _mAndroid->onTouch(action,x,y);
}
extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineSurfaceDestroy(JNIEnv* env,jclass clazz) {
    if (_mAndroid == nullptr){
        return;
    }
    LOGI("[Boo:JNI]::Engine Destroy Surface");
     _mAndroid->destroyANativeWindow();
}

extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineStart(JNIEnv* env,jclass clazz) {
    if(_mEngine== nullptr||Boo::game== nullptr){
        LOGE("[Boo:JNI]::Engine Not Init");
        return;
    }
    LOGI("[Boo:JNI]::Engine Start");
    Boo::game->post([](Boo::Game &game) mutable {
        game.start();
    });
}
extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineStop(JNIEnv* env,jclass clazz) {
    if(_mEngine== nullptr||Boo::game== nullptr){
        LOGE("[Boo:JNI]::Engine Not Init");
        return;
    }
    LOGI("[Boo:JNI]::Engine Stop");
    Boo::game->post([](Boo::Game &game) mutable {
        game.stop();
    });
}
extern "C" JNIEXPORT void JNICALL
Java_com_booengine_sdk_BooEngineSdk_EngineDestroy(JNIEnv* env,jclass clazz) {
    if(_mEngine== nullptr||Boo::game== nullptr){
        LOGE("[Boo:JNI]::Engine Not Init");
        return;
    }
    LOGI("[Boo:JNI]::Engine Stop");
    Boo::game->post([](Boo::Game &game) mutable {
        // game.destroy();
    });
}
