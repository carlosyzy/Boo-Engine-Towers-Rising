package com.booengine_template.android;
import android.content.res.Configuration;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;

import com.booengine.sdk.BooEngineSdk;

public class MainActivity extends AppCompatActivity implements View.OnTouchListener, SurfaceHolder.Callback {
    @Override
    protected void onCreate(@Nullable Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        //让应用全屏显示，隐藏状态栏（显示时间、电量、信号的那一栏）。
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        //防止屏幕自动休眠/熄屏。
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        setContentView(R.layout.main_activity);
        BooEngineSdk.getInstance().init("TowersRising",this);

        SurfaceView surfaceView=findViewById(R.id.surfaceView);
        surfaceView.setClickable(true);
        surfaceView.setFocusable(true);
        surfaceView.setOnTouchListener(this);
        SurfaceHolder surfaceHolder = surfaceView.getHolder();
        surfaceHolder.addCallback(this);
    }

    @Override
    public void surfaceCreated(@NonNull SurfaceHolder surfaceHolder) {
        BooEngineSdk.getInstance().setSurface(surfaceHolder.getSurface());
    }

    @Override
    public void surfaceChanged(@NonNull SurfaceHolder surfaceHolder, int i, int i1, int i2) {
        BooEngineSdk.getInstance().resizeSurface();
    }


    @Override
    public void surfaceDestroyed(@NonNull SurfaceHolder surfaceHolder) {
        BooEngineSdk.getInstance().detroySurface();
    }
    @Override
    public boolean onTouch(View view, MotionEvent event) {
        return  BooEngineSdk.getInstance().touchSurface(event);
//        return  false;
    }


    @Override
    protected void onStart() {
        super.onStart();
    }

    @Override
    protected void onPause() {
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
    }
    @Override
    public void onConfigurationChanged(@NonNull Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
    }


}
