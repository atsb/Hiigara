package org.hiigara.android;

import android.content.Context;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.provider.DocumentsContract;
import android.database.Cursor;
import android.content.ContentResolver;
import java.util.ArrayList;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

final class GameData {
    private static final String[] REQUIRED = {"Homeworld.big", "HW_Comp.vce", "HW_Music.wxd"};
    private static final String UPDATE = "Update.big";

    static File activeDirectory(Context context) {
        String active = context.getSharedPreferences("data", Context.MODE_PRIVATE)
                .getString("active", "data");
        return new File(context.getFilesDir(), active);
    }

    static boolean ready(Context context) {
        File directory = activeDirectory(context);
        for (String name : REQUIRED) {
            File file = new File(directory, name);
            if (!file.isFile() || file.length() == 0) return false;
        }
        return true;
    }

    static void importFiles(Context context, List<Uri> uris) throws IOException {
        var resolver = context.getContentResolver();
        Map<String, Uri> files = new HashMap<>();
        for (Uri uri : uris) {
            String name;
            try (var cursor = resolver.query(uri, new String[]{OpenableColumns.DISPLAY_NAME},
                    null, null, null)) {
                if (cursor == null || !cursor.moveToFirst()) continue;
                name = cursor.getString(0);
            }
            for (String expected : REQUIRED) {
                if (expected.equalsIgnoreCase(name)) addFile(files, expected, uri);
            }
            if (UPDATE.equalsIgnoreCase(name)) addFile(files, UPDATE, uri);
        }
        for (String name : REQUIRED) {
            if (!files.containsKey(name)) throw new IOException("Select " + name + " with the other game files.");
        }

        File previous = activeDirectory(context);
        File staging = Files.createTempDirectory(context.getFilesDir().toPath(), "data-").toFile();
        boolean activated = false;
        try {
            for (var entry : files.entrySet()) {
                try (var input = resolver.openInputStream(entry.getValue())) {
                    if (input == null || Files.copy(input,
                            new File(staging, entry.getKey()).toPath()) == 0) {
                        throw new IOException("Could not read " + entry.getKey());
                    }
                }
            }
            activated = context.getSharedPreferences("data", Context.MODE_PRIVATE).edit()
                    .putString("active", staging.getName()).commit();
            if (!activated) throw new IOException("Could not save the selected data location.");
        } finally {
            if (!activated) removeImport(staging);
        }
        if (previous.getName().startsWith("data-")) removeImport(previous);
    }

    // A tree picker gives scoped access to BOTH the required files and their
    // sibling Movies directory. ACTION_OPEN_DOCUMENT (individual file URIs)
    // cannot enumerate a document's parent and must not be used for this.
    static void importGameFolder(Context context, Uri folderTree) throws IOException {
        if (folderTree == null || !DocumentsContract.isTreeUri(folderTree))
            throw new IOException("Choose a Homeworld folder, not an individual file.");
        String parentId = DocumentsContract.getTreeDocumentId(folderTree);
        Map<String, Uri> files = new HashMap<>();
        String moviesId = null;
        for (DocumentEntry entry : listChildren(context, folderTree, parentId)) {
            if (DocumentsContract.Document.MIME_TYPE_DIR.equals(entry.mime)) {
                if (entry.name.equalsIgnoreCase("Movies")) moviesId = entry.id;
                continue;
            }
            for (String expected : REQUIRED) {
                if (expected.equalsIgnoreCase(entry.name))
                    addFile(files, expected, documentUri(folderTree, entry.id));
            }
            if (UPDATE.equalsIgnoreCase(entry.name))
                addFile(files, UPDATE, documentUri(folderTree, entry.id));
        }
        for (String required : REQUIRED) {
            if (!files.containsKey(required))
                throw new IOException("Selected folder is missing " + required + ".");
        }

        File previous = activeDirectory(context);
        File staging = Files.createTempDirectory(context.getFilesDir().toPath(), "data-").toFile();
        boolean activated = false;
        try {
            ContentResolver resolver = context.getContentResolver();
            for (Map.Entry<String, Uri> entry : files.entrySet()) {
                File copied = new File(staging, entry.getKey());
                copyDocument(resolver, entry.getValue(), copied);
                if (copied.length() == 0)
                    throw new IOException("Empty game file: " + entry.getKey());
            }
            if (moviesId != null) {
                File moviesFolder = new File(staging, "Movies");
                if (!moviesFolder.mkdirs() && !moviesFolder.isDirectory())
                    throw new IOException("Could not prepare Movies folder.");
                int[] copied = {0};
                copyMovieTree(context, folderTree, moviesId, moviesFolder, 0, copied);
            }
            activated = context.getSharedPreferences("data", Context.MODE_PRIVATE).edit()
                    .putString("active", staging.getName()).commit();
            if (!activated) throw new IOException("Could not activate imported game files.");
        } finally {
            if (!activated) removeImport(staging);
        }
        if (previous.getName().startsWith("data-")) removeImport(previous);
    }

    private static final class DocumentEntry {
        final String name;
        final String mime;
        final String id;
        DocumentEntry(String name, String mime, String id) {
            this.name = name;
            this.mime = mime;
            this.id = id;
        }
    }

    private static Uri documentUri(Uri tree, String id) {
        return DocumentsContract.buildDocumentUriUsingTree(tree, id);
    }

    private static List<DocumentEntry> listChildren(Context context, Uri tree, String folderId)
            throws IOException {
        List<DocumentEntry> children = new ArrayList<>();
        Uri uri = DocumentsContract.buildChildDocumentsUriUsingTree(tree, folderId);
        String[] columns = {DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE};
        try (Cursor cursor = context.getContentResolver().query(uri, columns,
                null, null, null)) {
            if (cursor == null) throw new IOException("Unable to read selected game folder.");
            while (cursor.moveToNext()) {
                String id = cursor.getString(0);
                String name = cursor.getString(1);
                String mime = cursor.getString(2);
                if (id == null || !validDocumentLeaf(name)) continue;
                children.add(new DocumentEntry(name, mime, id));
            }
        } catch (SecurityException denied) {
            throw new IOException("Permission denied reading the selected folder.", denied);
        }
        return children;
    }

    private static boolean validDocumentLeaf(String name) {
        return name != null && !name.isEmpty() && !name.equals(".")
                && !name.equals("..") && !name.contains("/")
                && !name.contains("\\") && name.indexOf('\0') < 0;
    }

    private static void copyDocument(ContentResolver resolver, Uri from, File target)
            throws IOException {
        try (java.io.InputStream input = resolver.openInputStream(from)) {
            if (input == null) throw new IOException("Could not open " + target.getName());
            Files.copy(input, target.toPath(), StandardCopyOption.REPLACE_EXISTING);
            // Empty optional movie metadata files are legal. Required game
            // archives are checked separately by ready()/the import caller.
        }
    }

    private static void copyMovieTree(Context context, Uri tree, String folderId,
                                      File destination, int depth, int[] copied)
            throws IOException {
        if (depth > 8) throw new IOException("Movies directory nesting is too deep.");
        for (DocumentEntry child : listChildren(context, tree, folderId)) {
            if (DocumentsContract.Document.MIME_TYPE_DIR.equals(child.mime)) {
                File subdir = new File(destination, child.name);
                if (!subdir.mkdirs() && !subdir.isDirectory())
                    throw new IOException("Could not create " + subdir.getName());
                copyMovieTree(context, tree, child.id, subdir, depth + 1, copied);
            } else {
                if (++copied[0] > 8192) throw new IOException("Too many movie files.");
                // Preserve ancillary files such as animatics.lst and *.script;
                // the engine reads these in addition to video files.
                copyDocument(context.getContentResolver(), documentUri(tree, child.id),
                        new File(destination, child.name));
            }
        }
    }

    static boolean hasMovies(Context context) {
        File directory = new File(activeDirectory(context), "Movies");
        File[] contents = directory.listFiles();
        return contents != null && contents.length > 0;
    }

    /** FMV import is separate from mandatory game data. Original Bink 1 can
     * be imported and inspected, but its compressed video/audio still needs a
     * codec; Android MediaPlayer has no Bink decoder. */
    static void importMovies(Context context, List<Uri> uris) throws IOException {
        File root = new File(activeDirectory(context), "Movies");
        if (!root.isDirectory() && !root.mkdirs())
            throw new IOException("Could not create the movie directory.");
        int imported = 0;
        for (Uri uri : uris) {
            String name;
            try (var cursor = context.getContentResolver().query(uri,
                    new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
                if (cursor == null || !cursor.moveToFirst()) continue;
                name = cursor.getString(0);
            }
            if (!validMovieName(name))
                throw new IOException("Expected a .bik, .mp4, .m4v, or .webm movie: " + name);
            File target = new File(root, name);
            File staging = File.createTempFile("movie-", ".tmp", root);
            try {
                try (var input = context.getContentResolver().openInputStream(uri)) {
                    if (input == null || Files.copy(input, staging.toPath(),
                            StandardCopyOption.REPLACE_EXISTING) == 0)
                        throw new IOException("Movie could not be read: " + name);
                }
                if (BinkContainer.hasBinkExtension(target)) {
                    try (BinkContainer ignored = new BinkContainer(staging)) {
                        // Reject corrupt files and Bink 2 before they enter the movie library.
                    }
                }
                Files.move(staging.toPath(), target.toPath(), StandardCopyOption.REPLACE_EXISTING);
                imported++;
            } finally {
                staging.delete();
            }
        }
        if (imported == 0) throw new IOException("No movies were selected.");
    }

    private static boolean validMovieName(String name) {
        if (name == null || name.isEmpty() || name.equals(".") || name.equals("..")
                || name.contains("/") || name.contains("\\")) return false;
        String lower = name.toLowerCase(java.util.Locale.ROOT);
        return lower.endsWith(".bik") || lower.endsWith(".mp4")
                || lower.endsWith(".m4v") || lower.endsWith(".webm");
    }

    static File findMovie(Context context, String requested) {
        if (requested == null || requested.isEmpty()) return null;
        // Movie name is from the game's fixed script, never an arbitrary path.
        String name = requested.replace('\\', '/');
        name = name.substring(name.lastIndexOf('/') + 1);
        int dot = name.lastIndexOf('.');
        if (dot <= 0) return null;
        String stem = name.substring(0, dot);
        if (!stem.matches("[A-Za-z0-9_-]+")) return null;
        File root = new File(activeDirectory(context), "Movies");
        String requestedExt = name.substring(dot).toLowerCase(java.util.Locale.ROOT);
        String[] order = requestedExt.equals(".bik")
                ? new String[]{".bik", ".mp4", ".m4v", ".webm"}
                : new String[]{requestedExt, ".bik", ".mp4", ".m4v", ".webm"};
        for (String ext : order) {
            File movie = new File(root, stem + ext);
            if (movie.isFile() && movie.length() > 0) return movie;
            // Android file pickers can retain uppercase file extensions.
            File[] candidates = root.listFiles();
            if (candidates != null) {
                for (File candidate : candidates) {
                    if (candidate.getName().equalsIgnoreCase(stem + ext)
                            && candidate.isFile() && candidate.length() > 0) return candidate;
                }
            }
        }
        return null;
    }

    private static void addFile(Map<String, Uri> files, String name, Uri uri) throws IOException {
        if (files.putIfAbsent(name, uri) != null) {
            throw new IOException("Select only one copy of " + name + ".");
        }
    }

    private static void removeImport(File folder) {
        for (String name : REQUIRED) new File(folder, name).delete();
        new File(folder, UPDATE).delete();
        File movieFolder = new File(folder, "Movies");
        deleteTree(movieFolder);
        folder.delete();
    }

    private static void deleteTree(File file) {
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children != null) for (File child : children) deleteTree(child);
        }
        file.delete();
    }

    private GameData() {}
}
