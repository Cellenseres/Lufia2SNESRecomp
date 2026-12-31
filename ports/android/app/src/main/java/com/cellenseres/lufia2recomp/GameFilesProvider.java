package com.cellenseres.lufia2recomp;

import android.database.Cursor;
import android.database.MatrixCursor;
import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract.Document;
import android.provider.DocumentsContract.Root;
import android.provider.DocumentsProvider;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;

/** Shows saves, settings and MSU-1 packs in the system's file manager. */
public final class GameFilesProvider extends DocumentsProvider {
    private static final String ROOT = "root";
    private static final String BINARY = "application/octet-stream";
    private static final String[] ROOT_COLUMNS = {
        Root.COLUMN_ROOT_ID, Root.COLUMN_DOCUMENT_ID, Root.COLUMN_TITLE,
        Root.COLUMN_ICON, Root.COLUMN_FLAGS,
    };
    private static final String[] DOCUMENT_COLUMNS = {
        Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE,
        Document.COLUMN_FLAGS, Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED,
    };

    @Override
    public boolean onCreate() {
        return true;
    }

    private File base() {
        return getContext().getFilesDir();
    }

    private File file(String id) throws FileNotFoundException {
        try {
            File base = base().getCanonicalFile();
            File file = id.equals(ROOT) ? base
                : new File(base, id.substring(ROOT.length() + 1)).getCanonicalFile();
            if (file.equals(base) || file.getPath().startsWith(base.getPath() + "/"))
                return file;
        } catch (IOException | IndexOutOfBoundsException e) {
            // Falls through to the error below.
        }
        throw new FileNotFoundException(id);
    }

    @Override
    public Cursor queryRoots(String[] projection) {
        new File(base(), "saves").mkdirs();
        new File(base(), "msu").mkdirs();
        MatrixCursor cursor = new MatrixCursor(projection != null ? projection : ROOT_COLUMNS);
        cursor.newRow()
            .add(Root.COLUMN_ROOT_ID, ROOT)
            .add(Root.COLUMN_DOCUMENT_ID, ROOT)
            .add(Root.COLUMN_TITLE, getContext().getString(R.string.app_name))
            .add(Root.COLUMN_ICON, android.R.mipmap.sym_def_app_icon)
            .add(Root.COLUMN_FLAGS, Root.FLAG_LOCAL_ONLY | Root.FLAG_SUPPORTS_CREATE
                | Root.FLAG_SUPPORTS_IS_CHILD);
        return cursor;
    }

    private void addRow(MatrixCursor cursor, String id, File file) {
        boolean directory = file.isDirectory();
        int flags = directory ? Document.FLAG_DIR_SUPPORTS_CREATE : Document.FLAG_SUPPORTS_WRITE;
        if (!id.equals(ROOT))
            flags |= Document.FLAG_SUPPORTS_DELETE;
        cursor.newRow()
            .add(Document.COLUMN_DOCUMENT_ID, id)
            .add(Document.COLUMN_DISPLAY_NAME, id.equals(ROOT)
                ? getContext().getString(R.string.app_name) : file.getName())
            .add(Document.COLUMN_MIME_TYPE, directory ? Document.MIME_TYPE_DIR : BINARY)
            .add(Document.COLUMN_FLAGS, flags)
            .add(Document.COLUMN_SIZE, directory ? null : file.length())
            .add(Document.COLUMN_LAST_MODIFIED, file.lastModified());
    }

    @Override
    public Cursor queryDocument(String id, String[] projection) throws FileNotFoundException {
        File file = file(id);
        if (!file.exists())
            throw new FileNotFoundException(id);
        MatrixCursor cursor = new MatrixCursor(projection != null ? projection : DOCUMENT_COLUMNS);
        addRow(cursor, id, file);
        return cursor;
    }

    @Override
    public Cursor queryChildDocuments(String id, String[] projection, String order)
            throws FileNotFoundException {
        MatrixCursor cursor = new MatrixCursor(projection != null ? projection : DOCUMENT_COLUMNS);
        File[] children = file(id).listFiles();
        if (children != null)
            for (File child : children)
                if (!id.equals(ROOT) || !child.getName().equals("assets"))
                    addRow(cursor, id + "/" + child.getName(), child);
        return cursor;
    }

    @Override
    public boolean isChildDocument(String parent, String id) {
        return id.startsWith(parent + "/");
    }

    @Override
    public ParcelFileDescriptor openDocument(String id, String mode, CancellationSignal signal)
            throws FileNotFoundException {
        return ParcelFileDescriptor.open(file(id), ParcelFileDescriptor.parseMode(mode));
    }

    @Override
    public String createDocument(String parent, String mimeType, String name)
            throws FileNotFoundException {
        String id = parent + "/" + name.replace('/', '_');
        File file = file(id);
        try {
            boolean created = Document.MIME_TYPE_DIR.equals(mimeType)
                ? file.mkdir() : file.createNewFile();
            if (created || file.exists())
                return id;
        } catch (IOException e) {
            // Falls through to the error below.
        }
        throw new FileNotFoundException(id);
    }

    @Override
    public void deleteDocument(String id) throws FileNotFoundException {
        File file = file(id);
        if (id.equals(ROOT) || !delete(file))
            throw new FileNotFoundException(id);
    }

    private static boolean delete(File file) {
        File[] children = file.listFiles();
        if (children != null)
            for (File child : children)
                delete(child);
        return file.delete();
    }
}
