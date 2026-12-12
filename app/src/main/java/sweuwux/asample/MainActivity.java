package sweuwux.asample;

import android.app.Activity;
import android.os.Bundle;

// import android.content.Context;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.Surface;

import androidx.annotation.NonNull;


public class MainActivity extends Activity implements SurfaceHolder.Callback {

    static {
        System.loadLibrary("asample");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        SurfaceView view = new SurfaceView(this);
        view.getHolder().addCallback(this);

        setContentView(view);

        nativeOnCreate();
    }

    @Override
    public void surfaceChanged(@NonNull SurfaceHolder holder, int format, int width, int height) {
        nativeSetSurface(holder.getSurface());
    }

    @Override
    public void surfaceCreated(@NonNull SurfaceHolder holder) {
        nativeSetSurface(holder.getSurface());
    }

    @Override
    public void surfaceDestroyed(@NonNull SurfaceHolder holder) {
        nativeDestroySurface();
    }

    @Override
    protected void onDestroy() {
        if (isFinishing()) {
            nativeOnDestroy();
        }
        super.onDestroy();
    }

    public native void nativeOnCreate();
    public native void nativeOnDestroy();
    public native void nativeSetSurface(Surface surface);
    public native void nativeDestroySurface();
}