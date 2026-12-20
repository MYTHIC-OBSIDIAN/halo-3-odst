package io.github.summers_aaron.halo3odst;

import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.os.*;
import android.provider.OpenableColumns;
import java.io.*;
import java.nio.file.*;
import java.util.concurrent.*;

// Owned by the launcher process. A picker, rotation or new shortcut activity
// can reconnect to an import without duplicating its file or network workers.
final class LauncherModel {
    static final int ISO = 1, TREE = 2, PACK = 3;
    private static LauncherModel instance;
    static LauncherModel get(Context context) {
        if (instance == null) instance = new LauncherModel(context);
        return instance;
    }
    interface Listener { void changed(boolean progressOnly); }
    Listener listener;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final ExecutorService local = Executors.newSingleThreadExecutor(), network = Executors.newSingleThreadExecutor();
    final Updates updates;
    final Context app;
    File root;
    boolean busy, cancellable, prepared, checking, installing;
    boolean optimizing;
    File launchPack, launchData;
    volatile boolean canceled;
    String message = "", progressFile = "", updateStatus = "Check for a new version";
    long bytes, total = -1;
    Release available;
    String manifest;
    private long lastTick;
    private volatile int feedRevision;
    private boolean bundled;
    private Uri pendingDocument;
    private int pendingKind;
    private LauncherModel(Context context) {
        app = context.getApplicationContext();
        updates = new Updates(app);
    }
    void changed(boolean progressOnly) { if (listener != null) listener.changed(progressOnly); }

    private void progress(String name, long done, long size) throws IOException {
        if (canceled) throw new InterruptedIOException("Import canceled.");
        long now = SystemClock.elapsedRealtime();
        if (now - lastTick < 100 && done != size) return;
        lastTick = now;
        main.post(() -> { progressFile = name; bytes = done; total = size; changed(true); });
    }
    private interface Job { void run() throws Exception; }
    private void job(String title, boolean cancel, Job job, Runnable success) {
        if (busy) return;
        busy = true;
        canceled = false;
        cancellable = cancel;
        bytes = 0;
        total = -1;
        progressFile = title;
        message = "";
        changed(false);
        local.execute(() -> {
            String error = null;
            try { job.run(); } catch (Exception e) { error = error(e); }
            final String result = error;
            main.post(() -> {
                busy = false;
                cancellable = false;
                if (result == null) success.run();
                else {
                    message = result;
                    if (DiscImport.pending(root)) prepared = false;
                }
                changed(false);
            });
        });
    }
    File incompatiblePack;

    private static final int PREWARM_CHUNK_SIZE = 384;
    private static final int MIN_PREWARM_CHUNK_SIZE = 16;

    private static final class ChunkResult {
        int status, nextBegin, total, built, failures;
        boolean canceled, died;
        String error;
    }

    private ChunkResult runPrewarmChunk(String pack, String data, String content, long stamp,
            int chunkBegin, int chunkSize, int priorBuilt, int priorFailures) throws IOException {
        HandlerThread replyThread = new HandlerThread("odst-prewarm-reply");
        replyThread.start();
        CountDownLatch doneLatch = new CountDownLatch(1);
        CountDownLatch deathLatch = new CountDownLatch(1);
        java.util.concurrent.atomic.AtomicReference<ChunkResult> resultRef = new java.util.concurrent.atomic.AtomicReference<>();
        java.util.concurrent.atomic.AtomicReference<Messenger> remoteRef = new java.util.concurrent.atomic.AtomicReference<>();
        java.util.concurrent.atomic.AtomicReference<IBinder> binderRef = new java.util.concurrent.atomic.AtomicReference<>();

        Messenger replyMessenger = new Messenger(new Handler(replyThread.getLooper(), msg -> {
            if (msg.what == PrewarmService.MSG_PROGRESS) {
                int done = msg.arg1, count = msg.arg2;
                main.post(() -> { bytes = done; total = count; changed(true); });
                return true;
            }
            if (msg.what == PrewarmService.MSG_DONE) {
                Bundle b = msg.getData();
                ChunkResult r = new ChunkResult();
                r.status = b.getInt(PrewarmService.KEY_STATUS, 0);
                r.nextBegin = b.getInt(PrewarmService.KEY_NEXT_BEGIN, chunkBegin);
                r.total = b.getInt(PrewarmService.KEY_TOTAL, 0);
                r.built = b.getInt(PrewarmService.KEY_BUILT, 0);
                r.failures = b.getInt(PrewarmService.KEY_FAILURES, 0);
                r.canceled = b.getBoolean(PrewarmService.KEY_CANCELED, false);
                r.error = b.getString(PrewarmService.KEY_ERROR);
                resultRef.compareAndSet(null, r);
                doneLatch.countDown();
                return true;
            }
            return false;
        }));

        IBinder.DeathRecipient deathRecipient = () -> {
            deathLatch.countDown();
            if (resultRef.get() == null) {
                ChunkResult r = new ChunkResult();
                r.status = 0;
                r.died = true;
                r.error = "Graphics compiler stopped unexpectedly (low memory).";
                resultRef.compareAndSet(null, r);
                doneLatch.countDown();
            }
        };

        ServiceConnection conn = new ServiceConnection() {
            @Override
            public void onServiceConnected(ComponentName name, IBinder service) {
                binderRef.set(service);
                try {
                    service.linkToDeath(deathRecipient, 0);
                } catch (RemoteException e) {
                    deathRecipient.binderDied();
                    return;
                }
                Messenger remote = new Messenger(service);
                remoteRef.set(remote);
                Message run = Message.obtain(null, PrewarmService.MSG_RUN_CHUNK);
                run.replyTo = replyMessenger;
                Bundle args = new Bundle();
                args.putString(PrewarmService.KEY_PACK, pack);
                args.putString(PrewarmService.KEY_DATA, data);
                args.putString(PrewarmService.KEY_CONTENT, content);
                args.putLong(PrewarmService.KEY_STAMP, stamp);
                args.putInt(PrewarmService.KEY_CHUNK_BEGIN, chunkBegin);
                args.putInt(PrewarmService.KEY_CHUNK_SIZE, chunkSize);
                args.putInt(PrewarmService.KEY_PRIOR_BUILT, priorBuilt);
                args.putInt(PrewarmService.KEY_PRIOR_FAILURES, priorFailures);
                run.setData(args);
                try {
                    remote.send(run);
                } catch (RemoteException e) {
                    deathRecipient.binderDied();
                }
            }

            @Override
            public void onServiceDisconnected(ComponentName name) {
                deathLatch.countDown();
                if (resultRef.get() == null) {
                    ChunkResult r = new ChunkResult();
                    r.status = 0;
                    r.died = true;
                    r.error = "Graphics compiler disconnected unexpectedly.";
                    resultRef.compareAndSet(null, r);
                    doneLatch.countDown();
                }
            }
        };

        Intent intent = new Intent(app, PrewarmService.class);
        boolean bound = app.bindService(intent, conn, Context.BIND_AUTO_CREATE);
        if (!bound) {
            replyThread.quitSafely();
            throw new IOException("Could not start the graphics compiler service.");
        }
        boolean sentCancel = false;
        try {
            while (!doneLatch.await(100, TimeUnit.MILLISECONDS)) {
                if (canceled && !sentCancel) {
                    Messenger remote = remoteRef.get();
                    if (remote != null) {
                        try { remote.send(Message.obtain(null, PrewarmService.MSG_CANCEL)); }
                        catch (RemoteException ignored) {}
                        sentCancel = true;
                    }
                }
            }
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            throw new InterruptedIOException("Shader optimization interrupted.");
        } finally {
            Messenger remote = remoteRef.get();
            if (remote != null) {
                try { remote.send(Message.obtain(null, PrewarmService.MSG_EXIT)); }
                catch (RemoteException ignored) {}
            }
            try { app.unbindService(conn); } catch (IllegalArgumentException ignored) {}
            try { deathLatch.await(2, TimeUnit.SECONDS); }
            catch (InterruptedException e) { Thread.currentThread().interrupt(); }
            IBinder binder = binderRef.get();
            if (binder != null) {
                try { binder.unlinkToDeath(deathRecipient, 0); } catch (RuntimeException ignored) {}
            }
            replyThread.quitSafely();
        }
        ChunkResult res = resultRef.get();
        if (res == null) throw new IOException("Could not prepare graphics for this device.");
        return res;
    }

    void optimize(File pack, File data) {
        if (busy) return;
        busy = true;
        canceled = false;
        incompatiblePack = null;
        message = "";
        long start = SystemClock.elapsedRealtimeNanos();
        local.execute(() -> {
            String error = null;
            boolean incompatible = false;
            try {
                updates.bundleHdMapIcons(data, Updates.SILENT);
                String file = pack.getAbsolutePath(), dir = data.getAbsolutePath();
                String content = root.getAbsolutePath(), apk = app.getApplicationInfo().sourceDir;
                long stamp = PipelinePrewarm.probe(file, dir, content, apk);
                if (stamp != 0) {
                    main.post(() -> {
                        optimizing = cancellable = true;
                        bytes = 0;
                        total = -1;
                        changed(false);
                    });
                    while (stamp != 0) {
                        int chunkBegin = 0, priorBuilt = 0, priorFailures = 0;
                        int chunkSize = PREWARM_CHUNK_SIZE;
                        int result = 0;
                        while (true) {
                            ChunkResult chunk = runPrewarmChunk(file, dir, content, stamp,
                                    chunkBegin, chunkSize, priorBuilt, priorFailures);
                            if (canceled || chunk.canceled)
                                throw new InterruptedIOException("Shader optimization canceled.");
                            if (chunk.died && chunkSize > MIN_PREWARM_CHUNK_SIZE) {
                                chunkSize = Math.max(MIN_PREWARM_CHUNK_SIZE, chunkSize / 2);
                                android.util.Log.w("Halo3ODST", "Prewarm worker exited under memory pressure; retrying from "
                                        + chunkBegin + " with chunk size " + chunkSize);
                                continue;
                            }
                            result = chunk.status;
                            if (result == 0)
                                throw new IOException(chunk.error != null ? chunk.error
                                        : "Could not prepare graphics for this device.");
                            priorBuilt += chunk.built;
                            priorFailures += chunk.failures;
                            if (result != 3) break;
                            chunkBegin = chunk.nextBegin;
                        }
                        if (result == 2) break; // Custom pack with no applicable pipelines.
                        // A release download can atomically replace a pack or seed while we compile.
                        long current = PipelinePrewarm.probe(file, dir, content, apk);
                        if (current == stamp) throw new IOException("Could not verify the saved shader cache.");
                        stamp = current;
                    }
                    android.util.Log.i("Halo3ODST", "Launcher shader optimization completed in " +
                            (SystemClock.elapsedRealtimeNanos() - start) / 1e6 + " ms");
                } else android.util.Log.i("Halo3ODST", "Launcher shader cache hit in " +
                        (SystemClock.elapsedRealtimeNanos() - start) / 1e6 + " ms");
            } catch (PipelinePrewarm.IncompatibleGpu e) { incompatible = true; error = error(e); }
            catch (Exception e) { error = error(e); }
            catch (UnsatisfiedLinkError e) { error = "Could not load the graphics compiler."; }
            final String result = error;
            final boolean blocked = incompatible;
            main.post(() -> {
                incompatiblePack = blocked ? pack : null;
                busy = cancellable = optimizing = false;
                if (result == null && !canceled) {
                    launchPack = pack;
                    launchData = data;
                } else message = result != null ? result : "Shader optimization canceled.";
                changed(false);
            });
        });
    }

    static String displayName(String text) {
        return text.replace(DiscImport.PERFORMANCE, "Performance shaders");
    }
    static String error(Exception e) {
        String detail = e.getLocalizedMessage();
        return detail == null || detail.isEmpty() ? "Could not read or write the selected file." : displayName(detail);
    }
    void prepare() {
        if (busy) return;
        root = app.getExternalFilesDir(null);
        if (root == null) {
            prepared = false;
            message = "Game storage is unavailable. Reconnect the device storage and retry.";
            changed(false);
            return;
        }
        if (prepared && !DiscImport.pending(root) &&
                (checking || !bundled || DiscImport.validPack(new File(root, DiscImport.PERFORMANCE)))) {
            check(false);
            return;
        }
        prepared = false;
        job("Preparing game files", false, () -> {
            DiscImport.recover(root);
            updates.bundle(root, this::progress);
            updates.bundleHdMapIcons(app.getFilesDir(), this::progress);
            bundled = updates.prefs.contains("bundle");
            updates.defaultPack(root);
        }, () -> {
            prepared = true;
            if (pendingDocument != null) {
                Uri document = pendingDocument;
                pendingDocument = null;
                importDocument(pendingKind, document);
            }
            check(false);
        });
    }

    void importDocument(int kind, Uri uri) {
        // Android can recreate the process while its document picker is open.
        if (!prepared) {
            pendingDocument = uri;
            pendingKind = kind;
            if (!busy) prepare();
            return;
        }
        job("Reading selected document", true, () -> {
            DiscImport.recover(root);
            if (kind == PACK) importPack(uri);
            else {
                DiscImport disc = new DiscImport();
                if (kind == TREE) {
                    new DocumentImport(app.getContentResolver(), uri).scan(disc, this::progress);
                    disc.install(root, this::progress);
                } else DocumentImport.iso(app.getContentResolver(), uri, disc, root, this::progress);
            }
            updates.defaultPack(root);
        }, () -> message = "Import complete.");
    }

    private void importPack(Uri uri) throws IOException {
        ContentResolver resolver = app.getContentResolver();
        String name;
        long size;
        try (Cursor cursor = resolver.query(uri, new String[]{OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE}, null, null, null)) {
            if (cursor == null || !cursor.moveToFirst()) throw new IOException("Cannot read shader pack details.");
            name = cursor.getString(0);
            size = cursor.isNull(1) ? -1 : cursor.getLong(1);
        }
        if (!DiscImport.PERFORMANCE.equals(name))
            throw new IOException("Choose a Performance shader pack (odst_shaders_performance.pack).");
        File tmp = new File(root, ".shader-import.tmp");
        try {
            try (InputStream in = resolver.openInputStream(uri); OutputStream out = new FileOutputStream(tmp)) {
                if (in == null) throw new IOException("Cannot open the shader pack.");
                DiscImport.copy(in, out, size, new byte[262144], (file, n, length) -> progress(name, n, length));
            }
            if (!DiscImport.validPack(tmp)) throw new IOException("This shader pack has an invalid header or is incomplete.");
            Files.move(tmp.toPath(), new File(root, name).toPath(), StandardCopyOption.ATOMIC_MOVE);
        } finally { Files.deleteIfExists(tmp.toPath()); }
    }

    void feedChanged() {
        feedRevision++;
        available = null;
        checking = false;
        check(true);
    }

    void check(boolean manual) {
        if (checking || installing || !prepared) return;
        checking = true;
        if (manual) updateStatus = "Checking GitHub Releases…";
        changed(false);
        int revision = feedRevision;
        network.execute(() -> {
            try {
                boolean includePre = updates.includePrereleases();
                Release release = new Release(Release.text(Release.url(updates.endpoint())), includePre);
                String sums = release.sums == null ? null : Release.text(release.sums.url);
                boolean newer = release.apk != null && Release.newer(release.tag, updates.version, includePre);
                String apkStatus = "No newer Android release";
                String apkManifest = sums;
                if (newer) {
                    try {
                        if (apkManifest == null && release.apkSum != null && release.apk.name.equals(Release.ARM64_APK))
                            apkManifest = Release.text(release.apkSum.url);
                        release.apk.checksum(apkManifest);
                        apkStatus = (release.prerelease ? "Pre-release " : "Version ") + release.tag + " is available";
                    } catch (IOException e) {
                        newer = false;
                        apkStatus = error(e);
                    }
                }
                final boolean offer = newer;
                final String status = apkStatus;
                final String verifiedManifest = apkManifest;
                main.post(() -> {
                    if (revision != feedRevision) return;
                    available = offer ? release : null;
                    manifest = verifiedManifest;
                    updateStatus = status;
                    changed(false);
                });
                boolean data = updates.hot(release, sums, root, (name, n, size) -> {
                    if (revision != feedRevision) throw new InterruptedIOException("Release feed changed.");
                });
                main.post(() -> {
                    if (revision != feedRevision) return;
                    checking = false;
                    if (data) {
                        try { updates.defaultPack(root); }
                        catch (IOException e) { message = error(e); }
                        if (release.apk == null || !Release.newer(release.tag, updates.version, includePre)) updateStatus = "Game data updated";
                    }
                    changed(false);
                });
            } catch (Exception e) {
                main.post(() -> {
                    if (revision != feedRevision) return;
                    checking = false;
                    if (manual) updateStatus = "Update check failed. " + error(e);
                    changed(false);
                });
            }
        });
    }

    void install() {
        if (available == null || installing || busy) return;
        Release release = available;
        String sums = manifest;
        installing = true;
        job("Downloading " + release.tag, false, () -> {
            try { updates.install(release, sums, this::progress); }
            finally { main.post(() -> installing = false); }
        }, () -> message = "Continue in the Android installer.");
    }
}
