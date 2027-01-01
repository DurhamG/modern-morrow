package io.github.durhamg.modernmorrow;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;

public class GameConfigTest {
    @Rule
    public TemporaryFolder mTemp = new TemporaryFolder();

    private static void write(File file, String text) throws IOException {
        file.getParentFile().mkdirs();
        try (OutputStream out = new FileOutputStream(file)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));
        }
    }

    private static String read(File file) throws IOException {
        return new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8);
    }

    /** A Data Files folder that holds these files. */
    private File dataFiles(String... names) throws IOException {
        File dir = new File(mTemp.newFolder("Morrowind"), "Data Files");
        dir.mkdirs();
        for (String name : names)
            write(new File(dir, name), name);
        return dir;
    }

    /** The user openmw.cfg's lines, without comments. */
    private static List<String> settings(File configDir) throws IOException {
        List<String> lines = new ArrayList<>();
        for (String line : Files.readAllLines(new File(configDir, "openmw.cfg").toPath()))
            if (!line.isEmpty() && !line.startsWith("#"))
                lines.add(line);
        return lines;
    }

    /** The user openmw.cfg's lines after the data folder, without comments. */
    private static List<String> gameFiles(File configDir) throws IOException {
        List<String> lines = settings(configDir);
        return lines.subList(1, lines.size());
    }

    private static void append(File file, String text) throws IOException {
        write(file, read(file) + text);
    }

    private static String dataLine(File data) {
        return "data=\"" + data.getAbsolutePath() + "\"";
    }

    /** The openmw.cfg that versions up to 0.1.4 wrote on each start. */
    private static String oldConfig(File data) {
        return "# Written by the app on each start. Changes here are lost.\n" + dataLine(data) + "\n"
            + "content=Morrowind.esm\nfallback-archive=Morrowind.bsa\n";
    }

    @Test
    public void userConfigShouldNameTheDataFolderInQuotes() throws IOException {
        File data = dataFiles("Morrowind.esm");
        File config = mTemp.newFolder("config");
        GameConfig.writeUserConfig(config, data);
        List<String> lines = Files.readAllLines(new File(config, "openmw.cfg").toPath());
        assertTrue(lines.get(0).startsWith("#"));
        assertEquals("data=\"" + data.getAbsolutePath() + "\"", lines.get(1));
        assertTrue(lines.get(1).contains("Data Files"));
    }

    @Test
    public void userConfigShouldListOnlyTheGameFilesThatExist() throws IOException {
        File config = mTemp.newFolder("config");
        GameConfig.writeUserConfig(config, dataFiles("Morrowind.esm", "Morrowind.bsa", "Tribunal.esm"));
        assertEquals(Arrays.asList("content=Morrowind.esm", "fallback-archive=Morrowind.bsa", "content=Tribunal.esm"),
            gameFiles(config));
    }

    @Test
    public void userConfigShouldListGameFilesInMorrowindTribunalBloodmoonOrder() throws IOException {
        File config = mTemp.newFolder("config");
        GameConfig.writeUserConfig(config, dataFiles("Bloodmoon.bsa", "Bloodmoon.esm", "Tribunal.bsa", "Tribunal.esm",
            "Morrowind.bsa", "Morrowind.esm"));
        assertEquals(Arrays.asList("content=Morrowind.esm", "fallback-archive=Morrowind.bsa", "content=Tribunal.esm",
                         "fallback-archive=Tribunal.bsa", "content=Bloodmoon.esm", "fallback-archive=Bloodmoon.bsa"),
            gameFiles(config));
    }

    @Test
    public void userConfigShouldKeepThePlayersLinesBelowItsOwn() throws IOException {
        File config = mTemp.newFolder("config");
        File cfg = new File(config, "openmw.cfg");
        File data = dataFiles("Morrowind.esm", "Morrowind.bsa");
        GameConfig.writeUserConfig(config, data);
        append(cfg, "# My mods\ndata=\"/sdcard/Mods/Trees\"\ncontent=Trees.esp\n");
        GameConfig.writeUserConfig(config, data);
        assertEquals(Arrays.asList(dataLine(data), "content=Morrowind.esm", "fallback-archive=Morrowind.bsa",
                         "data=\"/sdcard/Mods/Trees\"", "content=Trees.esp"),
            settings(config));
        assertTrue(read(cfg).contains("# My mods\n"));
    }

    @Test
    public void userConfigShouldStayTheSameWhenNothingChanged() throws IOException {
        File config = mTemp.newFolder("config");
        File cfg = new File(config, "openmw.cfg");
        File data = dataFiles("Morrowind.esm");
        GameConfig.writeUserConfig(config, data);
        append(cfg, "\ncontent=Trees.esp\n\n# The end");
        GameConfig.writeUserConfig(config, data);
        String first = read(cfg);
        GameConfig.writeUserConfig(config, data);
        assertEquals(first, read(cfg));
    }

    @Test
    public void userConfigShouldFollowTheDataFolderWhenItMoves() throws IOException {
        File config = mTemp.newFolder("config");
        GameConfig.writeUserConfig(config, dataFiles("Morrowind.esm", "Tribunal.esm"));
        append(new File(config, "openmw.cfg"), "content=Trees.esp\n");
        File moved = new File(mTemp.newFolder("SD card"), "Data Files");
        write(new File(moved, "Morrowind.esm"), "");
        GameConfig.writeUserConfig(config, moved);
        assertEquals(Arrays.asList(dataLine(moved), "content=Morrowind.esm", "content=Trees.esp"), settings(config));
    }

    @Test
    public void userConfigShouldReplaceTheOneOldVersionsWrote() throws IOException {
        File config = mTemp.newFolder("config");
        File cfg = new File(config, "openmw.cfg");
        write(cfg, oldConfig(new File("/somewhere/else")));
        File data = dataFiles("Morrowind.esm");
        GameConfig.writeUserConfig(config, data);
        assertEquals(Arrays.asList(dataLine(data), "content=Morrowind.esm"), settings(config));
        assertFalse(read(cfg).contains("Changes here are lost"));
    }

    @Test
    public void userConfigShouldKeepLinesAddedToTheOneOldVersionsWrote() throws IOException {
        File config = mTemp.newFolder("config");
        File data = dataFiles("Morrowind.esm");
        write(new File(config, "openmw.cfg"),
            oldConfig(data).replace("content=Morrowind.esm\n", "content=Morrowind.esm\ncontent=Trees.esp\n")
                + "data=\"/sdcard/Mods\"\n");
        GameConfig.writeUserConfig(config, data);
        assertEquals(
            Arrays.asList(dataLine(data), "content=Morrowind.esm", "content=Trees.esp", "data=\"/sdcard/Mods\""),
            settings(config));
    }

    @Test
    public void userConfigShouldKeepLinesAddedAmongItsOwn() throws IOException {
        File config = mTemp.newFolder("config");
        File cfg = new File(config, "openmw.cfg");
        File data = dataFiles("Morrowind.esm");
        GameConfig.writeUserConfig(config, data);
        // Above the app's own data folder, and after the game's files.
        write(cfg, read(cfg)
                       .replace(dataLine(data), "data=\"/sdcard/Mods\"\n" + dataLine(data))
                       .replace("content=Morrowind.esm\n", "content=Morrowind.esm\ncontent=Trees.esp\n"));
        GameConfig.writeUserConfig(config, data);
        assertEquals(
            Arrays.asList(dataLine(data), "content=Morrowind.esm", "data=\"/sdcard/Mods\"", "content=Trees.esp"),
            settings(config));
    }

    @Test
    public void userConfigShouldUseThePlayersOwnLoadOrder() throws IOException {
        // The engine stops when a game file is listed twice, such as when a player copies their computer's openmw.cfg.
        File config = mTemp.newFolder("config");
        String own = "fallback-archive=Morrowind.bsa\ncontent=morrowind.esm\ncontent=Trees.esm\ncontent=Tribunal.esm\n";
        write(new File(config, "openmw.cfg"), own);
        File data = dataFiles("Morrowind.esm", "Morrowind.bsa", "Tribunal.esm", "Tribunal.bsa");
        for (int start = 0; start < 2; ++start) {
            GameConfig.writeUserConfig(config, data);
            assertEquals(Arrays.asList(dataLine(data), "fallback-archive=Morrowind.bsa", "content=morrowind.esm",
                             "content=Trees.esm", "content=Tribunal.esm"),
                settings(config));
        }
    }

    @Test
    public void userConfigShouldReadFilesSavedOnWindows() throws IOException {
        File config = mTemp.newFolder("config");
        File cfg = new File(config, "openmw.cfg");
        File data = dataFiles("Morrowind.esm");
        GameConfig.writeUserConfig(config, data);
        // Notepad can start the file with a byte order mark, and ends lines with a carriage return too.
        write(cfg, "\uFEFF" + (read(cfg) + "content=Trees.esp\n").replace("\n", "\r\n"));
        GameConfig.writeUserConfig(config, data);
        assertEquals(Arrays.asList(dataLine(data), "content=Morrowind.esm", "content=Trees.esp"), settings(config));
        assertTrue(read(cfg).startsWith("#"));
    }

    @Test
    public void userConfigShouldCreateItsFolder() throws IOException {
        File config = new File(new File(mTemp.getRoot(), "files"), "config");
        GameConfig.writeUserConfig(config, dataFiles("Morrowind.esm"));
        assertTrue(new File(config, "openmw.cfg").isFile());
    }

    @Test
    public void globalConfigShouldPointResourcesAtTheCopiedFolder() throws IOException {
        File cfg = new File(mTemp.getRoot(), "openmw.cfg");
        write(cfg, "resources=./resources\n");
        File resources = mTemp.newFolder("files", "resources");
        GameConfig.fixGlobalConfig(cfg, resources);
        assertEquals("resources=\"" + resources.getAbsolutePath() + "\"\n", read(cfg));
    }

    @Test
    public void globalConfigShouldPointDataFoldersUnderResourcesAtTheCopiedFolder() throws IOException {
        File cfg = new File(mTemp.getRoot(), "openmw.cfg");
        write(cfg, "data=./resources/vfs\ndata=./resources/vfs-mw\n");
        File resources = mTemp.newFolder("files", "resources");
        GameConfig.fixGlobalConfig(cfg, resources);
        String path = resources.getAbsolutePath();
        assertEquals("data=\"" + path + "/vfs\"\ndata=\"" + path + "/vfs-mw\"\n", read(cfg));
    }

    @Test
    public void globalConfigShouldKeepOtherLines() throws IOException {
        // The start of the build's openmw.cfg, and lines that android/morrowind-ini.cfg adds to it.
        String before = "# This is the local openmw.cfg file. Do not modify!\n"
            + "\n"
            + "data-local=\"?userdata?data\"\n"
            + "user-data=\"?userdata?\"\n"
            + "config=\"?userconfig?\"\n"
            + "resources=./resources\n"
            + "data=./resources/vfs-mw\n"
            + "data=./elsewhere/resources/vfs\n"
            + "\n"
            + "# lighting\n"
            + "fallback=LightAttenuation_UseConstant,0\n"
            + "fallback=Weather_Ashstorm_Cloud_Texture,Tx_Sky_Ashstorm.tga\n"
            + "fallback=Weather_Ashstorm_Transition_Delta,.035\n"
            + "fallback=General_Werewolf_FOV,100\n";
        File cfg = new File(mTemp.getRoot(), "openmw.cfg");
        write(cfg, before);
        File resources = mTemp.newFolder("files", "resources");
        GameConfig.fixGlobalConfig(cfg, resources);

        String path = resources.getAbsolutePath();
        String after = before.replace("resources=./resources\n", "resources=\"" + path + "\"\n")
                           .replace("data=./resources/vfs-mw\n", "data=\"" + path + "/vfs-mw\"\n");
        assertEquals(after, read(cfg));
    }
}
