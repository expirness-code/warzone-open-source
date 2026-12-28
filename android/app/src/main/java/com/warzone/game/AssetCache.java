package com.warzone.game;

import android.content.Context;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;

public class AssetCache {
    private final Context context;

    public AssetCache(Context context) {
        this.context = context;
    }

    public File getCachedFile(String name) throws IOException {
        return ensureCached(name);
    }

    public String readText(String name) throws IOException {
        File file = ensureCached(name);
        return readStream(new FileInputStream(file));
    }

    private File ensureCached(String name) throws IOException {
        File directory = context.getFilesDir();
        if (!directory.exists()) {
            directory.mkdirs();
        }
        File file = new File(directory, name);
        if (!file.exists()) {
            InputStream input = context.getAssets().open(name);
            FileOutputStream output = new FileOutputStream(file);
            copyStream(input, output);
            output.close();
            input.close();
        }
        return file;
    }

    private static String readStream(InputStream input) throws IOException {
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        copyStream(input, output);
        input.close();
        return output.toString("UTF-8");
    }

    private static void copyStream(InputStream input, java.io.OutputStream output) throws IOException {
        byte[] buffer = new byte[8192];
        int read;
        while ((read = input.read(buffer)) != -1) {
            output.write(buffer, 0, read);
        }
    }
}
