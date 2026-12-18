package sweuwux.asample;

import android.app.Activity;
import android.os.Bundle;
import android.os.Build;
import android.os.Environment;
import android.provider.Settings;

import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.Surface;

import android.Manifest;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;

import androidx.annotation.NonNull;


public class MainActivity extends Activity implements SurfaceHolder.Callback {

    private static final int REQUEST_CODE_STORAGE_PERM = 1;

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

    public void requestStoragePerm() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            if (!Environment.isExternalStorageManager()) {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName())));
            }
        } else {
            if (checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
                requestPermissions(
                    new String[]{
                        Manifest.permission.READ_EXTERNAL_STORAGE,
                        Manifest.permission.WRITE_EXTERNAL_STORAGE
                    },
                    REQUEST_CODE_STORAGE_PERM
                );
            }
        }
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