package io.github.durhamg.modernmorrow;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** The openmw.cfg files that Files writes, with nothing from Android, so that the JVM unit tests can run them. */
final class GameConfig {
    private GameConfig() {}

    /** The first and last lines of the app's part of the user openmw.cfg. */
    private static final String sStart = "# Modern Morrow writes this part of the file again on each start.";
    private static final String sEnd
        = "# Add your own lines below this one, such as data= and content= lines for mods. They are kept.";
    /** The first line in versions up to 0.1.4, which wrote the whole file again on each start. */
    private static final String sOldStart = "# Written by the app on each start. Changes here are lost.";

    private static final String[] sGames = { "Morrowind", "Tribunal", "Bloodmoon" };

    /**
     * The user openmw.cfg starts with the app's part, which lists the data folder and the game files in it. It is
     * written again on each start, so it follows the data if the player moves it. The player's own lines, such as
     * those for mods, come after it and are kept. Settings live in settings.cfg, which this leaves alone.
     */
    static void writeUserConfig(File configDir, File dataFiles) throws IOException {
        if (!configDir.isDirectory() && !configDir.mkdirs())
            throw new IOException("can't create " + configDir);
        File cfg = new File(configDir, "openmw.cfg");
        String before = cfg.isFile() ? readFile(cfg) : "";
        String after = userConfig(before, dataFiles);
        if (after.equals(before))
            return;
        // Written beside the file first, so the player's lines survive if the app is stopped halfway.
        File written = new File(configDir, "openmw.cfg.new");
        try (OutputStream out = new FileOutputStream(written)) {
            out.write(after.getBytes(StandardCharsets.UTF_8));
        }
        if (!written.renameTo(cfg))
            throw new IOException("can't write " + cfg);
    }

    /** The user openmw.cfg's new text, from its text before. */
    private static String userConfig(String before, File dataFiles) {
        String data = "data=\"" + dataFiles.getAbsolutePath() + "\"";
        List<String> own = playersLines(before, data);
        // The engine stops when a game file is listed twice. A player who lists Morrowind.esm has written the load
        // order themself, such as by copying their computer's openmw.cfg, so the app leaves it to them. The same goes
        // for the archives.
        boolean listsContent = false;
        boolean listsArchives = false;
        for (String line : own) {
            listsContent |= isSetting(line, "content", "Morrowind.esm");
            listsArchives |= isSetting(line, "fallback-archive", "Morrowind.bsa");
        }
        StringBuilder text = new StringBuilder();
        text.append(sStart).append('\n').append(data).append('\n');
        for (String name : sGames) {
            if (!listsContent && new File(dataFiles, name + ".esm").isFile())
                text.append("content=").append(name).append(".esm\n");
            if (!listsArchives && new File(dataFiles, name + ".bsa").isFile())
                text.append("fallback-archive=").append(name).append(".bsa\n");
        }
        text.append(sEnd).append('\n');
        for (String line : own)
            text.append(line).append('\n');
        return text.toString();
    }

    /**
     * The lines of the user openmw.cfg that the app didn't write. A line the player added inside the app's part, or to
     * the file an older version wrote, counts as theirs too. A file with no app's part is all theirs.
     */
    private static List<String> playersLines(String text, String data) {
        List<String> lines = new ArrayList<>(Arrays.asList(text.split("\n", -1)));
        // readFile ends each line with a newline, so the last part is empty, and isn't a line.
        lines.remove(lines.size() - 1);
        // Windows' Notepad can start a file with a byte order mark.
        if (!lines.isEmpty() && lines.get(0).startsWith("\uFEFF"))
            lines.set(0, lines.get(0).substring(1));

        int start = lines.indexOf(sStart);
        if (start < 0)
            start = lines.indexOf(sOldStart);
        if (start < 0)
            return lines;
        int end = lines.indexOf(sEnd);
        if (end < start)
            end = lines.size();

        List<String> appsPart = new ArrayList<>(lines.subList(start + 1, end));
        // The app writes one data folder. It is the current one, or the first one when the data has moved since.
        if (!appsPart.remove(data)) {
            for (int i = 0; i < appsPart.size(); ++i) {
                if (appsPart.get(i).startsWith("data=")) {
                    appsPart.remove(i);
                    break;
                }
            }
        }
        for (String name : sGames) {
            appsPart.remove("content=" + name + ".esm");
            appsPart.remove("fallback-archive=" + name + ".bsa");
        }

        List<String> own = new ArrayList<>(lines.subList(0, start));
        own.addAll(appsPart);
        if (end < lines.size())
            own.addAll(lines.subList(end + 1, lines.size()));
        return own;
    }

    /** Whether a line gives a setting this value, as the engine reads it: any case, and with or without quotes. */
    private static boolean isSetting(String line, String key, String value) {
        int equals = line.indexOf('=');
        if (equals < 0 || !line.substring(0, equals).trim().equals(key))
            return false;
        String found = line.substring(equals + 1).trim();
        if (found.length() >= 2 && found.startsWith("\"") && found.endsWith("\""))
            found = found.substring(1, found.length() - 1);
        return found.equalsIgnoreCase(value);
    }

    /** The build's openmw.cfg points at ./resources. The engine needs the folder the app copied them to. */
    static void fixGlobalConfig(File cfg, File resources) throws IOException {
        StringBuilder text = new StringBuilder();
        String[] lines = readFile(cfg).split("\n", -1);
        // readFile ends each line with a newline, so the last part is empty, and isn't a line.
        for (int i = 0; i < lines.length - 1; ++i) {
            String line = lines[i];
            if (line.startsWith("resources="))
                line = "resources=\"" + resources.getAbsolutePath() + "\"";
            else if (line.startsWith("data=./resources/"))
                line = "data=\"" + resources.getAbsolutePath() + line.substring("data=./resources".length()) + "\"";
            text.append(line).append('\n');
        }
        try (OutputStream out = new FileOutputStream(cfg)) {
            out.write(text.toString().getBytes(StandardCharsets.UTF_8));
        }
    }

    static String readFile(File file) throws IOException {
        try (InputStream in = new java.io.FileInputStream(file)) {
            return readStream(in);
        }
    }

    static String readStream(InputStream in) throws IOException {
        StringBuilder text = new StringBuilder();
        BufferedReader reader = new BufferedReader(new InputStreamReader(in, StandardCharsets.UTF_8));
        String line;
        while ((line = reader.readLine()) != null)
            text.append(line).append('\n');
        return text.toString();
    }
}
