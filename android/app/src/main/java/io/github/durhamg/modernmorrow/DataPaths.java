package io.github.durhamg.modernmorrow;

import java.io.File;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

/**
 * Where the game looks for Morrowind's Data Files, with nothing from Android, so that the JVM unit tests can run it.
 *
 * With access to all files, the engine can read the data where it is, on the device's own storage, an SD card or a USB
 * drive. Android's folder picker only gives a content URI, so the folder it gives is turned back into a path.
 */
final class DataPaths {
    private DataPaths() {}

    /** The provider of the device's storage volumes: the device's own storage, SD cards and USB drives. */
    static final String sExternalStorage = "com.android.externalstorage.documents";
    /** The provider behind the picker's Downloads entry. */
    static final String sDownloads = "com.android.providers.downloads.documents";

    /** The ID of the device's own storage among the volumes. Other volumes go by their UUID, such as 1A2B-3C4D. */
    static final String sPrimary = "primary";

    /**
     * The path of a folder the picker gave, from its provider and document ID, or null if it can't be read by path.
     *
     * The storage provider's IDs are the volume's ID, a colon and the path in the volume, such as primary:Games or
     * 1A2B-3C4D:Morrowind/Data Files. Its home volume is the Documents folder of the device's own storage. The Downloads
     * provider gives a raw path for a folder it doesn't index, and other IDs for what it does, which have no path.
     *
     * @param volumes maps each volume's ID to its folder.
     */
    static File folderPath(String authority, String documentId, Map<String, File> volumes) {
        if (authority == null || documentId == null)
            return null;
        if (authority.equals(sDownloads)) {
            if (!documentId.startsWith("raw:"))
                return null;
            File path = new File(documentId.substring("raw:".length()));
            return path.isAbsolute() && !climbs(path.getPath()) ? path : null;
        }
        if (!authority.equals(sExternalStorage))
            return null;
        int colon = documentId.indexOf(':');
        if (colon < 0)
            return null;
        String volume = documentId.substring(0, colon);
        String inside = documentId.substring(colon + 1);
        File root;
        if (volume.equals("home")) {
            File primary = volumes.get(sPrimary);
            root = primary == null ? null : new File(primary, "Documents");
        } else {
            root = volumes.get(volume);
        }
        if (root == null || climbs(inside))
            return null;
        return inside.isEmpty() ? root : new File(root, inside);
    }

    /**
     * The Data Files folders to look in, in order. The folder the player chose comes first, as the last thing they
     * asked for, then the app's own Morrowind folder, then a Morrowind folder at the top of each volume. The chosen
     * folder and the volumes need access to all files, so they're left out without it.
     *
     * @param chosen the Data Files folder the player chose, or null.
     * @param volumeRoots the volumes' folders, with the device's own storage first.
     */
    static List<File> dataFilesFolders(File chosen, File appMorrowind, List<File> volumeRoots, boolean allFiles) {
        List<File> folders = new ArrayList<>();
        if (allFiles && chosen != null)
            folders.add(chosen);
        folders.add(new File(appMorrowind, "Data Files"));
        if (allFiles) {
            for (File root : volumeRoots)
                folders.add(new File(new File(root, "Morrowind"), "Data Files"));
        }
        return folders;
    }

    /** The first of the folders that holds Morrowind.esm, or null. */
    static File firstWithData(List<File> folders) {
        for (File folder : folders) {
            if (new File(folder, "Morrowind.esm").isFile())
                return folder;
        }
        return null;
    }

    private static boolean climbs(String path) {
        for (String part : path.split("/")) {
            if (part.equals(".."))
                return true;
        }
        return false;
    }
}
