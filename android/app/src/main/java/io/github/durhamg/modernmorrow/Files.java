package io.github.durhamg.modernmorrow;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.res.AssetManager;
import android.os.Build;
import android.os.Environment;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * The folders the engine uses, and the files the app puts in them before it starts.
 *
 * - The global folder is the app's private data folder. It holds the engine's resources, the global openmw.cfg,
 *   defaults.bin and settings.cfg, all copied out of the APK's assets whenever the APK changes.
 * - The user folder is the app's folder on shared storage, /sdcard/Android/data/io.github.durhamg.modernmorrow/files.
 *   It holds settings, saves and logs, and players can reach it over USB.
 *
 * The Morrowind data is looked for in the order DataPaths.dataFilesFolders gives: the Data Files folder the player
 * chose, the user folder's Morrowind folder, which needs no permission, then a Morrowind folder at the top of the
 * device's storage, each SD card and each USB drive. All but the user folder need "All files access". The user folder's
 * Morrowind folder is made empty at the start, so that it's there to copy into over USB. DataImport copies into it too,
 * from a folder or zip file the player picks.
 */
final class Files {
    private Files() {}

    static File globalDir(Context context) {
        return new File(context.getApplicationInfo().dataDir);
    }

    static File userDir(Context context) {
        return context.getExternalFilesDir(null);
    }

    // Matches AndroidPath::getGlobalConfigPath and getUserConfigPath.
    static File globalConfigDir(Context context) {
        return new File(new File(globalDir(context), "files"), "config");
    }

    static File userConfigDir(Context context) {
        return new File(userDir(context), "config");
    }

    /** The Morrowind folder in the app's own folder, which needs no permission. */
    static File appMorrowindDir(Context context) {
        return new File(userDir(context), "Morrowind");
    }

    /** Whether the app may read any file on shared storage, which Android 11 brought in. */
    static boolean canReadAllFiles() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && Environment.isExternalStorageManager();
    }

    /**
     * The folders of the storage volumes that are there now, by their IDs: the device's own storage as "primary",
     * first, then each SD card and USB drive by its UUID. Empty before Android 11, which can't give their folders.
     */
    static Map<String, File> volumes(Context context) {
        Map<String, File> volumes = new LinkedHashMap<>();
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R)
            return volumes;
        volumes.put(DataPaths.sPrimary, Environment.getExternalStorageDirectory());
        StorageManager storage = context.getSystemService(StorageManager.class);
        for (StorageVolume volume : storage.getStorageVolumes()) {
            File dir = volume.getDirectory();
            if (volume.isPrimary() || volume.getUuid() == null || dir == null)
                continue;
            volumes.put(volume.getUuid(), dir);
        }
        return volumes;
    }

    private static SharedPreferences preferences(Context context) {
        return context.getSharedPreferences("data", Context.MODE_PRIVATE);
    }

    /** The Data Files folder the player chose to read in place, or null. */
    static File chosenDataFiles(Context context) {
        String path = preferences(context).getString("chosen", null);
        return path == null ? null : new File(path);
    }

    /** Remembers the Data Files folder the player chose, or forgets it with null. */
    static void setChosenDataFiles(Context context, File dataFiles) {
        SharedPreferences.Editor editor = preferences(context).edit();
        if (dataFiles == null)
            editor.remove("chosen");
        else
            editor.putString("chosen", dataFiles.getAbsolutePath());
        editor.apply();
    }

    /** Returns true when the game can start, or false when the Morrowind data hasn't been found. */
    static boolean prepare(Context context) throws IOException {
        copyAssetsIfChanged(context);
        appMorrowindDir(context).mkdirs();

        File dataFiles = findDataFiles(context);
        if (dataFiles == null)
            return false;
        GameConfig.writeUserConfig(userConfigDir(context), dataFiles);
        return true;
    }

    private static File findDataFiles(Context context) {
        List<File> roots = new ArrayList<>(volumes(context).values());
        return DataPaths.firstWithData(DataPaths.dataFilesFolders(
            chosenDataFiles(context), appMorrowindDir(context), roots, canReadAllFiles()));
    }

    private static void copyAssetsIfChanged(Context context) throws IOException {
        AssetManager assets = context.getAssets();
        String version = readAsset(assets, "version");
        File global = new File(globalDir(context), "files");
        File stamp = new File(global, "assets-version");
        if (stamp.isFile() && version.equals(GameConfig.readFile(stamp)))
            return;

        File resources = new File(global, "resources");
        deleteRecursively(resources);
        copyAssetTree(assets, "resources", resources);

        File config = globalConfigDir(context);
        deleteRecursively(config);
        copyAssetTree(assets, "config", config);
        GameConfig.fixGlobalConfig(new File(config, "openmw.cfg"), resources);

        try (OutputStream out = new FileOutputStream(stamp)) {
            out.write(version.getBytes(StandardCharsets.UTF_8));
        }
    }

    private static void copyAssetTree(AssetManager assets, String path, File target) throws IOException {
        String[] children = assets.list(path);
        if (children == null || children.length == 0) {
            File parent = target.getParentFile();
            if (parent != null && !parent.isDirectory() && !parent.mkdirs())
                throw new IOException("can't create " + parent);
            try (InputStream in = assets.open(path); OutputStream out = new FileOutputStream(target)) {
                byte[] buffer = new byte[1 << 16];
                int count;
                while ((count = in.read(buffer)) > 0)
                    out.write(buffer, 0, count);
            }
            return;
        }
        if (!target.isDirectory() && !target.mkdirs())
            throw new IOException("can't create " + target);
        for (String child : children)
            copyAssetTree(assets, path + "/" + child, new File(target, child));
    }

    private static void deleteRecursively(File file) {
        File[] children = file.listFiles();
        if (children != null) {
            for (File child : children)
                deleteRecursively(child);
        }
        file.delete();
    }

    private static String readAsset(AssetManager assets, String path) throws IOException {
        try (InputStream in = assets.open(path)) {
            return GameConfig.readStream(in);
        }
    }
}
