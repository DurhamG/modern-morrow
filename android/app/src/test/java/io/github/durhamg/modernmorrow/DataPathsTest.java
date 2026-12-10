package io.github.durhamg.modernmorrow;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNull;

import java.io.File;
import java.io.IOException;
import java.util.Arrays;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;

public class DataPathsTest {
    @Rule
    public TemporaryFolder mTemp = new TemporaryFolder();

    private static final File sInternal = new File("/storage/emulated/0");
    private static final File sCard = new File("/storage/1A2B-3C4D");

    private static Map<String, File> volumes() {
        Map<String, File> volumes = new LinkedHashMap<>();
        volumes.put(DataPaths.sPrimary, sInternal);
        volumes.put("1A2B-3C4D", sCard);
        return volumes;
    }

    private static File path(String authority, String documentId) {
        return DataPaths.folderPath(authority, documentId, volumes());
    }

    @Test
    public void folderOnTheDevicesOwnStorage() {
        assertEquals(new File(sInternal, "Games/Morrowind"), path(DataPaths.sExternalStorage, "primary:Games/Morrowind"));
    }

    @Test
    public void folderOnAnSdCardOrUsbDrive() {
        assertEquals(new File(sCard, "Morrowind/Data Files"),
            path(DataPaths.sExternalStorage, "1A2B-3C4D:Morrowind/Data Files"));
    }

    @Test
    public void topOfAVolume() {
        assertEquals(sCard, path(DataPaths.sExternalStorage, "1A2B-3C4D:"));
    }

    @Test
    public void homeIsTheDocumentsFolder() {
        assertEquals(new File(sInternal, "Documents/Morrowind"), path(DataPaths.sExternalStorage, "home:Morrowind"));
    }

    @Test
    public void volumeThatIsntThere() {
        // An SD card that was taken out after the picker listed it.
        assertNull(path(DataPaths.sExternalStorage, "9999-0000:Morrowind"));
    }

    @Test
    public void idWithoutAVolume() {
        assertNull(path(DataPaths.sExternalStorage, "Morrowind"));
    }

    @Test
    public void pathThatClimbsOutOfTheVolume() {
        assertNull(path(DataPaths.sExternalStorage, "primary:Games/../../../data"));
        assertNull(path(DataPaths.sDownloads, "raw:/storage/emulated/0/../../../data"));
    }

    @Test
    public void rawDownloadsFolder() {
        assertEquals(new File("/storage/emulated/0/Download/Morrowind"),
            path(DataPaths.sDownloads, "raw:/storage/emulated/0/Download/Morrowind"));
    }

    @Test
    public void indexedDownloadsFolderHasNoPath() {
        assertNull(path(DataPaths.sDownloads, "msf:1234"));
        assertNull(path(DataPaths.sDownloads, "1234"));
        assertNull(path(DataPaths.sDownloads, "raw:Download/Morrowind"));
    }

    @Test
    public void otherProvidersHaveNoPath() {
        assertNull(path("com.google.android.apps.docs.storage", "primary:Morrowind"));
        assertNull(path(null, "primary:Morrowind"));
        assertNull(path(DataPaths.sExternalStorage, null));
    }

    @Test
    public void chosenFolderFirstThenAppFolderThenEachVolume() {
        File chosen = new File(sCard, "Games/Data Files");
        File app = new File("/app/Morrowind");
        assertEquals(Arrays.asList(chosen, new File(app, "Data Files"), new File(sInternal, "Morrowind/Data Files"),
                         new File(sCard, "Morrowind/Data Files")),
            DataPaths.dataFilesFolders(chosen, app, Arrays.asList(sInternal, sCard), true));
    }

    @Test
    public void withoutAllFilesAccessOnlyTheAppFolder() {
        File app = new File("/app/Morrowind");
        assertEquals(Collections.singletonList(new File(app, "Data Files")),
            DataPaths.dataFilesFolders(new File(sCard, "Data Files"), app, Arrays.asList(sInternal, sCard), false));
    }

    @Test
    public void nothingChosen() {
        File app = new File("/app/Morrowind");
        assertEquals(Arrays.asList(new File(app, "Data Files"), new File(sInternal, "Morrowind/Data Files")),
            DataPaths.dataFilesFolders(null, app, Collections.singletonList(sInternal), true));
    }

    @Test
    public void firstFolderWithMorrowindEsm() throws IOException {
        File empty = mTemp.newFolder("empty");
        File onlyTribunal = mTemp.newFolder("tribunal");
        new File(onlyTribunal, "Tribunal.esm").createNewFile();
        File first = mTemp.newFolder("first");
        new File(first, "Morrowind.esm").createNewFile();
        File second = mTemp.newFolder("second");
        new File(second, "Morrowind.esm").createNewFile();
        File missing = new File(mTemp.getRoot(), "missing");

        List<File> folders = Arrays.asList(missing, empty, onlyTribunal, first, second);
        assertEquals(first, DataPaths.firstWithData(folders));
        assertNull(DataPaths.firstWithData(Arrays.asList(missing, empty, onlyTribunal)));
    }
}
