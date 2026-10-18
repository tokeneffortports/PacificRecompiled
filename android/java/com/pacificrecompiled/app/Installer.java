package com.pacificrecompiled.app;

import java.util.HashMap;
import java.util.Map;

/**
 * The launcher's installer (tools/launcher, built into libprsetup.so): finds
 * the game, add-ons and saves in a folder the player picked, and lays them
 * out in the PacificRim folder.
 */
final class Installer {
    static {
        System.loadLibrary("prsetup");
    }

    interface Listener {
        void onProgress(double fraction, String what);
        void onLog(String line);
    }

    private static native String scan(String folder);
    private static native String install(String folder, String dest, String userRoot, Listener listener);

    /** What the folder holds: game (description or ""), addons, saves, looked, other. */
    static Map<String, String> find(String folder) {
        Map<String, String> found = new HashMap<>();
        for (String line : scan(folder).split("\n")) {
            int eq = line.indexOf('=');
            if (eq > 0) found.put(line.substring(0, eq), line.substring(eq + 1));
        }
        return found;
    }

    /** Installs; "" on success, else why it stopped. Runs for minutes - not on the UI thread. */
    static String run(String folder, String dest, String userRoot, Listener listener) {
        return install(folder, dest, userRoot, listener);
    }

    private Installer() {
    }
}
