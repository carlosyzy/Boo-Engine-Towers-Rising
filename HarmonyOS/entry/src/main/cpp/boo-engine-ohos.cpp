#include "napi/native_api.h"
#include <native_window/external_window.h>
#include <js_native_api.h>
#include <js_native_api_types.h>
#include "rawfile/raw_file_manager.h"
#include "rawfile/raw_file.h"
#include "rawfile/raw_dir.h"

#include "engine.h"
#include "boo.h"
#include "log.h"
#include "core/platforms/harmonyos/harmonyos.h"
#include "src/launch.h"

static Engine *_mEngine;
static HarmonyOS *_mHarmonyOS;
static Launch *_mLaunch;
static OHNativeWindow* _mNativeWindow = nullptr;

static napi_value Add(napi_env env, napi_callback_info info) {
    size_t argc = 2;
    napi_value args[2] = {nullptr};

    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);

    napi_valuetype valuetype0;
    napi_typeof(env, args[0], &valuetype0);

    napi_valuetype valuetype1;
    napi_typeof(env, args[1], &valuetype1);

    double value0;
    napi_get_value_double(env, args[0], &value0);

    double value1;
    napi_get_value_double(env, args[1], &value1);

    napi_value sum;
    napi_create_double(env, value0 + value1, &sum);

    return sum;
}
static bool ReadUtf8(napi_env env, napi_value value, std::string& out) {
    size_t length = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &length) != napi_ok) {
        return false;
    }

    out.resize(length + 1);
    size_t written = 0;
    if (napi_get_value_string_utf8(env, value, out.data(), out.size(), &written) != napi_ok) {
        return false;
    }

    out.resize(written);
    return true;
}

static napi_value EngineInit(napi_env env, napi_callback_info info) {
    LOGI("[Boo:NAPI]::EngineInit");
    napi_value argv[3]{};
    size_t argc = sizeof(argv) / sizeof(argv[0]);
    if (napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr) != napi_ok || argc < 3) {
        napi_throw_type_error(env, nullptr, "EngineInit 需要name,resourceManager 和 filesDir");
        return nullptr;
    }
    // name
    std::string name;
    if (!ReadUtf8(env, argv[0], name)) {
        napi_throw_type_error(env, nullptr, "无法读取 name");
        return nullptr;
    }
    LOGI("[Boo:NAPI]::Engine Init name:%s",name.c_str());
    // NativeResourceManager
    NativeResourceManager *mNativeResMgr = OH_ResourceManager_InitNativeResourceManager(env, argv[1]);
    if (mNativeResMgr == nullptr) {
        napi_throw_type_error(env, nullptr, "无法初始化 resourceManager");
        return nullptr;
    }
    // filesDir
    std::string localCacheRoot;
    if (!ReadUtf8(env, argv[2], localCacheRoot)) {
        napi_throw_type_error(env, nullptr, "无法读取 localCacheRoot");
        return nullptr;
    }
    LOGI("[Boo:NAPI]::Engine Init localCacheRoot:%s",localCacheRoot.c_str());
    
    _mEngine = new Engine(name);
    _mHarmonyOS = new HarmonyOS(mNativeResMgr,localCacheRoot);
    //启动器
    _mLaunch = new Launch();
     //初始引擎
    _mEngine->init(_mHarmonyOS);
    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined

    return result;
}
static napi_value EngineStart(napi_env env, napi_callback_info info) {
    LOGI("[Boo:NAPI]::EngineStart");
    if (Boo::game!=nullptr) {
       Boo::game->post([](Boo::Game &game) mutable {
            game.start();
        });
    }
    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined
    return result;
}
static napi_value EngineStop(napi_env env, napi_callback_info info) {
    LOGI("[Boo:NAPI]::EngineStop");
    if (Boo::game!=nullptr) {
       Boo::game->post([](Boo::Game &game) mutable {
            game.stop();
        });
    }
    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined
    return result;
}
static napi_value EngineDestroy(napi_env env, napi_callback_info info) {
    LOGI("[Boo:NAPI]::EngineClose");
    if (Boo::game!=nullptr) {
       Boo::game->post([](Boo::Game &game) mutable {
//            game.destroy();
        });
    }
    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined
    return result;
}
static napi_value EngineSetSurface(napi_env env, napi_callback_info info) {
    LOGI("[Boo:NAPI]::EngineSetSurface");
    size_t argc = 1;
    napi_value args[1] = {nullptr};
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    // 1. 将ArkTS传入的字符串转换为C++字符串
    char surfaceIdStr[128] = {0};
    size_t strLen = 0;
    napi_get_value_string_utf8(env, args[0], surfaceIdStr, sizeof(surfaceIdStr), &strLen);
    // 2. 将字符串转换为uint64_t类型的Surface ID
    uint64_t surfaceId = strtoull(surfaceIdStr, nullptr, 10);
    OH_LOG_INFO(LOG_APP, "Received Surface ID from ArkTS: %{public}s", surfaceIdStr);
    // 3. 关键：通过Surface ID创建OHNativeWindow
    int32_t ret = OH_NativeWindow_CreateNativeWindowFromSurfaceId(surfaceId, &_mNativeWindow);
    if (ret != 0 || _mNativeWindow == nullptr||_mHarmonyOS==nullptr) {
        OH_LOG_ERROR(LOG_APP, "Failed to create native window from surface ID.");
        return nullptr;
    }
    _mHarmonyOS->setANativeWindow(_mNativeWindow);

    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined
    return result;
}

static napi_value EngineSurfaceResize(napi_env env, napi_callback_info info) {
    LOGI("[Boo:NAPI]::EngineSurfaceResize");
    if(_mHarmonyOS){
       _mHarmonyOS->updateSize();
    }
    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined
    return result;
}

static napi_value EngineSurfaceTouch(napi_env env, napi_callback_info info) {
 // 1. 获取参数数量和参数数组
    size_t argc = 3;
    napi_value args[3] = {nullptr};
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    // 2. 检查参数数量是否正确（防御性编程）
    if (argc < 3) {
        napi_throw_error(env, nullptr, "需要 3 个参数: action, x, y");
        return nullptr;
    }
    // 3. 解析第一个参数：action (int32)
    int32_t action = 0;
    napi_status status = napi_get_value_int32(env, args[0], &action);
    if (status != napi_ok) {
        napi_throw_type_error(env, nullptr, "参数 1 (action) 必须是数字");
        return nullptr;
    }
    // 4. 解析第二个参数：x (double)
    double x = 0.0;
    status = napi_get_value_double(env, args[1], &x);
    if (status != napi_ok) {
        napi_throw_type_error(env, nullptr, "参数 2 (x) 必须是数字");
        return nullptr;
    }
    // 5. 解析第三个参数：y (double)
    double y = 0.0;
    status = napi_get_value_double(env, args[2], &y);
    if (status != napi_ok) {
        napi_throw_type_error(env, nullptr, "参数 3 (y) 必须是数字");
        return nullptr;
    }
    // 6. 日志输出，验证数据
    if(_mHarmonyOS){
        _mHarmonyOS->onTouch(action,x,y);
    }
    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined
    return result;
}

static napi_value EngineSurfaceDestroy(napi_env env, napi_callback_info info) {
    LOGI("[Boo:NAPI]::EngineSurfaceDestroy");
    if(_mHarmonyOS){
        _mHarmonyOS->destroyANativeWindow();
    }
    napi_value result;
    napi_get_undefined(env, &result); // 返回 undefined
    return result;
}

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports) {
    napi_property_descriptor desc[] = {
        {"add", nullptr, Add, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineInit", nullptr, EngineInit, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineStart", nullptr, EngineStart, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineStop", nullptr, EngineStop, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineDestroy", nullptr, EngineDestroy, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineSetSurface", nullptr, EngineSetSurface, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineSurfaceResize", nullptr, EngineSurfaceResize, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineSurfaceTouch", nullptr, EngineSurfaceTouch, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"EngineSurfaceDestroy", nullptr, EngineSurfaceDestroy, nullptr, nullptr, nullptr, napi_default, nullptr}};
    napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
    return exports;
}
EXTERN_C_END

static napi_module demoModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "booengine",
    .nm_priv = ((void *)0),
    .reserved = {0},
};

extern "C" __attribute__((constructor)) void RegisterModule(void) { napi_module_register(&demoModule); }















// class BooEngineOHOS{
////private:
////    BooEngineOHOS(){}
////    ~BooEngineOHOS(){}
////    BooEngineOHOS(const BooEngineOHOS&) = delete;
////    BooEngineOHOS& operator=(const BooEngineOHOS&) = delete;
////private:
////    std::thread renderThread_;
////    void RenderLoop() {
////       this->_initEngine();
////    }
////    void _initEngine(){
////        
////    }
////    void _tickEngine(){
////        
////    }
////public:
////    public:
////    static BooEngineOHOS& getInstance(){
////        static BooEngineOHOS instance;
////        return instance;
////    }
////    void init(){
////        renderThread_ = std::thread(&BooEngineOHOS::RenderLoop, this);
////    }
//    
//};

// private:
////    std::thread* _mThread;
////    OHNativeWindow* _mWindow;
////    Engine* _mEngine;
////    HarmonyOS *_mHarmonyOS;
////    Launch *_mLaunch;
////    bool _mInitialized;

////    bool _engineInit(){
////        try{
////            this->_mEngine = new Engine();
////            this->_mHarmonyOS=new HarmonyOS(this->_mWindow);
////            Boo::InitConfig initConfig;
////            initConfig.designWidth=720;
////            initConfig.designHeight=1280;
////            initConfig.fitMode=Boo::UIDesignFitMode::Width;
////            this->_mEngine->init(this->_mHarmonyOS,initConfig);
////            this->_mLaunch=new Launch();
////            this->_mLaunch->init();
////            return true;
////        } catch (const std::exception &e)
////        {
////            LOGE("JNI:initialized Exception %s", e.what());
////            return false;
////        }
////    }
//    void _engineTick(){
////        this->_mHarmonyOS->tick();
////        this->_mEngine->tick();
//    }
// public:
//    static BooEngineOHOS& getInstance(){
//        static BooEngineOHOS instance;
//        return instance;
//    }
//    void Start(OHNativeWindow* window) {
////        this->_mWindow=window;
////        this->_mThread = new std::thread(&BooEngineOHOS::Run, this);
//    }
//    void resize(int width,int height){
//        
//    }
//    void touch(float x,float y){
//        
//    }
//    void resume(){
//        
//    }
//    void pause(){
//        
//    }
//    void stop(){
//        
//    }
//    void Run(){
////        this->_mInitialized=this->_engineInit();
////        while (this->_mInitialized){
////            this->_engineTick();
////        }
//    }
//