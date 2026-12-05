package io.github.newbie1337x.provingground;

import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.provider.Settings;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;

/** Runs the game: SDL's activity loads librexruntime.so (which holds SDL) and libmain.so. */
public class GameActivity extends SDLActivity {
    private static final String TAG = "ProvingGround";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Saves, settings, logs and the shader cache go to Android/data/<package>/files, which
        // the runtime reaches as XDG_DATA_HOME (it adds ProvingGroundRecomp/ itself).
        File files = getExternalFilesDir(null);
        if (files == null) files = getFilesDir();
        try {
            Os.setenv("XDG_DATA_HOME", files.getAbsolutePath(), true);
            Os.setenv("HOME", files.getAbsolutePath(), true);
            Os.setenv("TMPDIR", getCacheDir().getAbsolutePath(), true);
        } catch (ErrnoException e) {
            Log.e(TAG, "setenv failed", e);
        }
        super.onCreate(savedInstanceState);
    }

    private static final int REQUEST_PICK_FOLDER = 2;
    private boolean pickAfterPermission;

    /** Hands the launcher a new game folder (libmain.so, pg_ui.cpp). */
    private static native void nativeSetGameFolder(String folder);

    /** The launcher's "Change game folder" (called from the game's thread). */
    public void chooseGameFolder() {
        runOnUiThread(() -> {
            if (!SetupActivity.hasAllFilesAccess()) {
                // Reading the game by path needs "All files access"; the picker follows it.
                pickAfterPermission = true;
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                        Uri.parse("package:" + getPackageName())));
                return;
            }
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), REQUEST_PICK_FOLDER);
        });
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (pickAfterPermission && SetupActivity.hasAllFilesAccess()) {
            pickAfterPermission = false;
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), REQUEST_PICK_FOLDER);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_PICK_FOLDER || resultCode != RESULT_OK || data == null) return;
        File folder = SetupActivity.treeUriToPath(data.getData());
        File game = folder != null ? SetupActivity.resolveGameFolder(folder) : null;
        // The launcher checks the folder itself and says what is missing; a folder that is not
        // on the device's storage goes to it as it is, so the launcher reports it.
        String path = game != null ? game.getAbsolutePath()
                : folder != null ? folder.getAbsolutePath() : "";
        if (game != null) {
            getSharedPreferences(SetupActivity.PREFS, MODE_PRIVATE).edit()
                    .putString(SetupActivity.KEY_FOLDER, path).apply();
        }
        try {
            nativeSetGameFolder(path);
        } catch (UnsatisfiedLinkError e) {
            Log.e(TAG, "nativeSetGameFolder", e);
        }
    }

    /** Opens or closes the game's options menu (libmain.so, pg_menu_input.cpp). */
    private static native void nativeToggleOptionsMenu();

    @Override
    public void onBackPressed() {
        // Back opens the options menu (resolution and the other settings, and Quit) instead of
        // leaving the game; with a controller View + Menu does the same.
        try {
            nativeToggleOptionsMenu();
        } catch (UnsatisfiedLinkError e) {
            super.onBackPressed();
        }
    }

    @Override
    protected String[] getLibraries() {
        // The last one is the library whose SDL_main runs.
        return new String[] {"c++_shared", "rexruntime", "main"};
    }

    @Override
    protected String[] getArguments() {
        List<String> args = new ArrayList<>();
        String folder = getIntent().getStringExtra(SetupActivity.EXTRA_GAME_FOLDER);
        if (folder != null) args.add("--game_data_root=" + folder);
        // Developer runs: one more argument per line of ProvingGroundRecomp/args.txt (adb push),
        // e.g. an input replay with its own --user_data_root so the player's saves stay untouched.
        File files = getExternalFilesDir(null);
        File extra = files == null ? null : new File(files, "ProvingGroundRecomp/args.txt");
        if (extra != null && extra.isFile()) {
            try (BufferedReader reader = new BufferedReader(new FileReader(extra))) {
                String line;
                while ((line = reader.readLine()) != null) {
                    line = line.trim();
                    if (!line.isEmpty() && !line.startsWith("#")) args.add(line);
                }
            } catch (IOException e) {
                Log.e(TAG, "Cannot read " + extra, e);
            }
            Log.i(TAG, "Arguments: " + args);
        }
        return args.toArray(new String[0]);
    }
}
