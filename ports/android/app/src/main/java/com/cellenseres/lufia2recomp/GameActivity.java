package com.cellenseres.lufia2recomp;

import android.app.AlertDialog;
import android.content.pm.ActivityInfo;
import android.content.res.AssetManager;
import android.content.res.Configuration;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Process;
import android.provider.OpenableColumns;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;

public class GameActivity extends SDLActivity {
    private static final String TAG = "Lufia2";

    private TouchControls controls;
    private final Runnable hideSystemBars = this::hideSystemBars;

    static native void nativeSetButtons(int buttons);
    static native void nativeSetTurbo(boolean held);
    static native void nativeMenuTap();

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }

    @Override
    protected void onCreate(Bundle state) {
        try {
            unpackAssets();
        } catch (IOException e) {
            Log.e(TAG, "Could not unpack the launcher files", e);
        }
        File[] imports = new File(getCacheDir(), "import").listFiles();
        if (imports != null)
            for (File file : imports)
                file.delete();
        super.onCreate(state);
    }

    /** SDL would allow portrait for the resizable game window. */
    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_USER_LANDSCAPE);
    }

    @Override
    protected void onPause() {
        releaseControls();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        // The native code keeps its state in globals and cannot start twice.
        Process.killProcess(Process.myPid());
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus)
            hideSystemBarsSoon();
        else
            releaseControls();
    }

    @Override
    public void onSystemUiVisibilityChange(int visibility) {
        if ((visibility & View.SYSTEM_UI_FLAG_HIDE_NAVIGATION) == 0)
            hideSystemBarsSoon();
    }

    /** The bars can come back when the launcher hands its window over to the game. */
    private void hideSystemBarsSoon() {
        View decor = getWindow().getDecorView();
        decor.removeCallbacks(hideSystemBars);
        decor.postDelayed(hideSystemBars, 500);
    }

    private void hideSystemBars() {
        View decor = getWindow().getDecorView();
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController bars = decor.getWindowInsetsController();
            if (bars != null) {
                bars.setSystemBarsBehavior(
                    WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                bars.hide(WindowInsets.Type.systemBars());
            }
        } else {
            decor.setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    @Override
    public void onBackPressed() {
        if (controls == null) {
            super.onBackPressed();
            return;
        }
        pauseNativeThread();
        new AlertDialog.Builder(this)
            .setTitle(R.string.quit_title)
            .setMessage(R.string.quit_message)
            .setPositiveButton(R.string.quit, (dialog, which) -> finish())
            .setNegativeButton(R.string.resume, null)
            .setOnDismissListener(dialog -> {
                if (!isFinishing())
                    resumeNativeThread();
            })
            .show();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        boolean gamepad = event.isFromSource(InputDevice.SOURCE_GAMEPAD);
        if (gamepad && controls != null)
            controls.hide();
        // SDL would pass the Back key to the game as an ordinary key.
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK && !gamepad && controls != null) {
            if (event.getAction() == KeyEvent.ACTION_UP && !event.isCanceled())
                onBackPressed();
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (event.isFromSource(InputDevice.SOURCE_JOYSTICK) && controls != null)
            controls.hide();
        return super.dispatchGenericMotionEvent(event);
    }

    private void releaseControls() {
        if (controls != null)
            controls.release();
    }

    /** Called from native code. */
    public void setGameRunning(boolean running) {
        runOnUiThread(() -> {
            if (running && controls == null && mLayout != null) {
                controls = new TouchControls(this);
                mLayout.addView(controls, new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
                if (getResources().getConfiguration().touchscreen
                        == Configuration.TOUCHSCREEN_NOTOUCH)
                    controls.hide();
                hideSystemBarsSoon();
            } else if (!running && controls != null) {
                controls.release();
                mLayout.removeView(controls);
                controls = null;
            }
        });
    }

    /** Called from native code. */
    public String documentName(String uri) {
        try (Cursor cursor = getContentResolver().query(Uri.parse(uri),
                new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            return cursor != null && cursor.moveToFirst() ? cursor.getString(0) : null;
        } catch (RuntimeException e) {
            Log.w(TAG, "No name for the selected file", e);
            return null;
        }
    }

    private void unpackAssets() throws IOException {
        File stamp = new File(getFilesDir(), "assets/version");
        String version;
        try {
            version = Long.toString(
                getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime);
        } catch (android.content.pm.PackageManager.NameNotFoundException e) {
            throw new IOException(e);
        }
        if (stamp.exists() && version.equals(new String(
                Files.readAllBytes(stamp.toPath()), StandardCharsets.UTF_8)))
            return;
        unpack(getAssets(), "assets");
        Files.write(stamp.toPath(), version.getBytes(StandardCharsets.UTF_8));
    }

    private void unpack(AssetManager assets, String path) throws IOException {
        File target = new File(getFilesDir(), path);
        String[] children = assets.list(path);
        if (children != null && children.length > 0) {
            if (!target.isDirectory() && !target.mkdirs())
                throw new IOException("Could not create " + target);
            for (String child : children)
                unpack(assets, path + "/" + child);
            return;
        }
        byte[] buffer = new byte[64 * 1024];
        try (InputStream in = assets.open(path); OutputStream out = new FileOutputStream(target)) {
            for (int count; (count = in.read(buffer)) > 0; )
                out.write(buffer, 0, count);
        }
    }
}
