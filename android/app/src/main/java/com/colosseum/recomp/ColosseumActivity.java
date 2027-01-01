package com.colosseum.recomp;

import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.view.View;
import java.io.File;
import org.libsdl.app.SDLActivity;

public class ColosseumActivity extends SDLActivity {
    private ColosseumStartupView startupView;
    private volatile boolean stopping;
    private static final int PICK_DISC = 42;
    private static native void nativeTogglePause();
    private static native void nativeDiscSelected(String uri);
    @Override public void onBackPressed() {
        if (startupView != null) return;
        if (!mBrokenLibraries) nativeTogglePause();
    }
    @Override protected String[] getLibraries() { return new String[] { "main" }; }
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (!mBrokenLibraries) {
            if ((getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0
                    && getIntent().getBooleanExtra("profile_startup", false)) {
                // Explicit debug-only launch mode; no persistent settings edits.
                boolean sample = getIntent().getBooleanExtra("profile_sample_guest", false);
                int fields = getIntent().getIntExtra("profile_fields", 900);
                nativeSetenv("STANDALONE_PROFILE_STARTUP", "1");
                if (fields > 0) nativeSetenv("STANDALONE_FIELDS", String.valueOf(fields));
                nativeSetenv("STANDALONE_VERBOSE", sample ? "1" : "0");
                if (getIntent().getBooleanExtra("profile_original_movies", false))
                    nativeSetenv("STANDALONE_NATIVE_THP", "0");
                if (sample) nativeSetenv("STANDALONE_SAMPLE", "1");
            }
            startupView = new ColosseumStartupView(this);
            addContentView(startupView, new android.view.ViewGroup.LayoutParams(-1, -1));
        }
        immersive();
    }
    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        if (android.os.Build.VERSION.SDK_INT >= 28) {
            android.view.WindowManager.LayoutParams params = getWindow().getAttributes();
            params.layoutInDisplayCutoutMode = android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(params);
        }
    }
    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) immersive();
    }
    public String getExternalFilesPath() {
        File dir = getExternalFilesDir(null);
        return (dir != null ? dir : getFilesDir()).getAbsolutePath();
    }
    // Called on SDL's native startup thread. Android's UI thread stays free.
    public String prepareBundledDisc() {
        final String expected;
        final long length;
        try (android.content.res.AssetFileDescriptor asset = getAssets().openFd("game.iso")) {
            length = asset.getLength();
        } catch (java.io.FileNotFoundException absent) { return null; }
        catch (java.io.IOException error) { throw new IllegalStateException("Cannot read bundled disc", error); }
        try (java.io.BufferedReader input = new java.io.BufferedReader(new java.io.InputStreamReader(
                getAssets().open("game.iso.sha256"), java.nio.charset.StandardCharsets.US_ASCII))) {
            expected = input.readLine();
            if (expected == null || !expected.matches("[0-9a-f]{64}") || length <= 0)
                throw new java.io.IOException("Invalid bundled disc metadata");
        } catch (java.io.IOException error) { throw new IllegalStateException("Cannot read bundled disc metadata", error); }
        File directory = new File(getExternalFilesPath());
        File disc = new File(directory, "bundled-game.iso");
        File marker = new File(directory, "bundled-game.iso.sha256");
        try {
            if (disc.isFile() && disc.length() == length && marker.isFile()) {
                try (java.io.BufferedReader input = new java.io.BufferedReader(new java.io.InputStreamReader(
                        new java.io.FileInputStream(marker), java.nio.charset.StandardCharsets.US_ASCII))) {
                    if (expected.equals(input.readLine()))
                        return disc.getAbsolutePath();
                }
            }
        } catch (java.io.IOException ignored) { /* Repair interrupted/incomplete preparation below. */ }
        File temporary = new File(directory, "bundled-game.iso.tmp");
        // Reclaim an interrupted first-launch copy before checking free space.
        if (temporary.exists() && !temporary.delete())
            throw new IllegalStateException("Cannot remove interrupted disc preparation");
        if (directory.getUsableSpace() < length + 16L * 1024 * 1024)
            throw new IllegalStateException("Not enough free storage to unpack the bundled disc");
        updateStartup("Preparing game data", 0);
        try {
            java.security.MessageDigest digest = java.security.MessageDigest.getInstance("SHA-256");
            long copied = 0;
            int lastPercent = -1;
            try (java.io.InputStream input = getAssets().open("game.iso");
                 java.io.FileOutputStream output = new java.io.FileOutputStream(temporary)) {
                byte[] buffer = new byte[1024 * 1024];
                int size;
                while ((size = input.read(buffer)) != -1) {
                    if (stopping) throw new java.io.IOException("Activity stopped during disc preparation");
                    output.write(buffer, 0, size); digest.update(buffer, 0, size); copied += size;
                    final int percent = (int)(copied * 100 / length);
                    if (percent != lastPercent) {
                        lastPercent = percent;
                        updateStartup("Preparing game data", percent);
                    }
                }
                output.getFD().sync();
            }
            StringBuilder actual = new StringBuilder();
            for (byte value : digest.digest()) actual.append(String.format(java.util.Locale.ROOT, "%02x", value & 255));
            if (copied != length || !actual.toString().equals(expected))
                throw new java.io.IOException("Bundled disc checksum mismatch");
            if (!temporary.renameTo(disc)) throw new java.io.IOException("Cannot install bundled disc");
            try (java.io.FileOutputStream output = new java.io.FileOutputStream(marker)) {
                output.write(expected.getBytes(java.nio.charset.StandardCharsets.US_ASCII));
                output.getFD().sync();
            }
            return disc.getAbsolutePath();
        } catch (Exception error) { throw new IllegalStateException("Cannot unpack bundled game data", error); }
        finally {
            temporary.delete();
            updateStartup("Loading game...", -1);
        }
    }
    public void updateStartup(String message, int percent) {
        runOnUiThread(() -> {
            if (startupView != null && !isFinishing() && !isDestroyed())
                startupView.update(message, percent);
        });
    }
    public void finishStartup() {
        runOnUiThread(() -> {
            if (startupView != null) {
                android.view.ViewParent parent = startupView.getParent();
                if (parent instanceof android.view.ViewGroup)
                    ((android.view.ViewGroup)parent).removeView(startupView);
                startupView = null;
            }
            immersive();
        });
    }
    public void pickIsoUri() {
        runOnUiThread(() -> {
            try {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("*/*");
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
                startActivityForResult(intent, PICK_DISC);
            } catch (RuntimeException error) { nativeDiscSelected(null); }
        });
    }
    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (request != PICK_DISC) { super.onActivityResult(request, result, data); return; }
        String selected = null;
        if (result == RESULT_OK && data != null && data.getData() != null) {
            Uri uri = data.getData();
            try {
                getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
                selected = uri.toString();
            } catch (RuntimeException error) { selected = null; }
        }
        nativeDiscSelected(selected);
    }
    public int openUriFd(String uri) {
        try (ParcelFileDescriptor fd = getContentResolver().openFileDescriptor(Uri.parse(uri), "r")) {
            return fd == null ? -1 : fd.detachFd();
        } catch (Exception error) { return -1; }
    }
    @Override protected void onDestroy() {
        stopping = true;
        startupView = null;
        // Wake a native startup picker wait if Android destroys the activity.
        if (mBrokenLibraries == false) nativeDiscSelected(null);
        super.onDestroy();
    }
}
