package com.booengine.sdk;

import android.content.Context;
import android.content.res.AssetManager;
import android.util.Log;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;

import androidx.annotation.NonNull;

import android.os.Looper;

import java.util.concurrent.atomic.AtomicBoolean;

public class BooEngineSdk{

    private static BooEngineSdk instance;
    private static final String TAG = "BooEngine";


    private BooEngineSdk() {
    }

    public static BooEngineSdk getInstance() {
        if (instance == null) {
            instance = new BooEngineSdk();
        }
        return instance;
    }

    // 加载Native库
    static {
        try {
            System.loadLibrary("BooEngine");  // 对应 libBooEngine.so
            Log.i(TAG, "[Boo:BooEngineSdk]::Native library loaded successfully");
        } catch (UnsatisfiedLinkError e) {
            Log.e(TAG, "[Boo:BooEngineSdk]::Failed to load native library", e);
            throw e;
        }
    }


    private Surface _surface;

    public void init(String name,Context context) {
        AssetManager assetManager = context.getAssets();
        String localFilesPath = context.getExternalFilesDir(null).getAbsolutePath();
        EngineInit(name,assetManager,localFilesPath);
    }
    public void start() {
        EngineStart();
    }

    public void stop() {
        EngineStop();
    }

    public void destroy() {
        EngineDestroy();
    }
    public void setSurface(Surface surface) {
        EngineSetSurface(surface);
    }
    public void resizeSurface(){
        EngineSurfaceResize();
    }
    public void detroySurface(){
        EngineSurfaceDestroy();
    }

    public boolean touchSurface(MotionEvent event){
        int action = event.getActionMasked();
        float x = event.getX();
        float y = event.getY();
        boolean isOK = false;
        switch (action) {
            case MotionEvent.ACTION_DOWN:
                EngineSurfaceTouch(0, x, y);
                isOK = true;
                break;
            case MotionEvent.ACTION_MOVE:
                EngineSurfaceTouch(2, x, y);
                isOK = true;
                break;
            case MotionEvent.ACTION_UP:
                EngineSurfaceTouch(1, x, y);
                isOK = true;
                break;
            case MotionEvent.ACTION_CANCEL:
                EngineSurfaceTouch(3, x, y);
                isOK = true;
                break;
        }
        return isOK;
    }
    /**
     * native 函数定义
     */
    private static native void EngineInit(String name,AssetManager assetManager,String localCachePath);
    private static native void EngineSetSurface(Surface surface);

    private static native void EngineSurfaceResize();

    private static native void EngineSurfaceTouch(int action, float x, float y);

    private static native void EngineSurfaceDestroy();

    private static native void EngineStart();

    private static native void EngineStop();

    private static native void EngineDestroy();
}
