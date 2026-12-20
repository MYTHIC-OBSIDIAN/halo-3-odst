package io.github.summers_aaron.halo3odst;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.os.Build;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.zip.ZipFile;

final class Updates {
    final Context app;
    final SharedPreferences prefs;
    final String version;
    static final DiscImport.Progress SILENT = (name, done, total) -> {};
    Updates(Context context) {
        app = context.getApplicationContext();
        prefs = app.getSharedPreferences("launcher", Context.MODE_PRIVATE);
        try { version = app.getPackageManager().getPackageInfo(app.getPackageName(), 0).versionName; }
        catch (PackageManager.NameNotFoundException e) { throw new AssertionError(e); }
    }
    String assetLine(String file) throws IOException {
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(app.getAssets().open(file), "UTF-8"))) {
            return reader.readLine();
        }
    }
    String endpoint() throws IOException { return prefs.getString("endpoint", assetLine("update-url.txt")); }
    boolean includePrereleases() { return prefs.getBoolean("prereleases", false); }

    void bundle(File root, DiscImport.Progress progress) throws IOException {
        bundlePack(root, DiscImport.PERFORMANCE, "performance.sha256", "bundle", progress);
    }

    void bundleHdMapIcons(File userData, DiscImport.Progress progress) throws IOException {
        if (userData == null) return;
        String sha;
        try {
            String line = assetLine("hd_map_icons.sha256");
            if (line == null) return;
            sha = line.trim();
            if (sha.isEmpty()) return;
        } catch (FileNotFoundException absent) {
            return;
        }
        File destDir = new File(userData, "hd_map_icons");
        File stampFile = new File(destDir, ".bundle.sha256");
        if (stampFile.isFile()) {
            try {
                String existing = new String(Files.readAllBytes(stampFile.toPath()), StandardCharsets.UTF_8).trim();
                String[] existingJpgs = destDir.list((d, name) -> name.endsWith(".jpg"));
                if (sha.equals(existing) && existingJpgs != null && existingJpgs.length > 0) return;
            } catch (IOException ignored) {}
        }
        String[] entries = app.getAssets().list("hd_map_icons_webp");
        if (entries == null || entries.length == 0) return;
        if (!destDir.isDirectory() && !destDir.mkdirs()) return;
        int total = 0;
        for (String name : entries) {
            if (name.endsWith(".webp") && name.length() > 5) total++;
        }
        int done = 0;
        boolean allOk = total > 0;
        for (String name : entries) {
            if (!name.endsWith(".webp") || name.length() <= 5) continue;
            String stem = name.substring(0, name.length() - 5);
            if (stem.contains("/") || stem.contains("\\") || stem.contains("..")) continue;
            progress.show("Preparing HD map banners", done, total);
            Bitmap bmp = null;
            try (InputStream in = app.getAssets().open("hd_map_icons_webp/" + name)) {
                bmp = BitmapFactory.decodeStream(in);
            }
            if (bmp == null) {
                allOk = false;
                continue;
            }
            File outFile = new File(destDir, stem + ".jpg");
            File tmpFile = new File(destDir, stem + ".jpg.tmp");
            try (OutputStream out = new FileOutputStream(tmpFile)) {
                if (!bmp.compress(Bitmap.CompressFormat.JPEG, 92, out)) {
                    allOk = false;
                    Files.deleteIfExists(tmpFile.toPath());
                    continue;
                }
            } finally {
                bmp.recycle();
            }
            Files.move(tmpFile.toPath(), outFile.toPath(), StandardCopyOption.REPLACE_EXISTING);
            done++;
        }
        if (allOk && done == total) {
            File tmpStamp = new File(destDir, ".bundle.sha256.tmp");
            Files.write(tmpStamp.toPath(), (sha + "\n").getBytes(StandardCharsets.UTF_8));
            Files.move(tmpStamp.toPath(), stampFile.toPath(), StandardCopyOption.REPLACE_EXISTING);
        }
        progress.show("Preparing HD map banners", total, total);
    }

    private void bundlePack(File root, String name, String manifest, String bundleKey,
                            DiscImport.Progress progress) throws IOException {
        String sha;
        try { sha = assetLine(manifest).split(" ")[0]; }
        catch (FileNotFoundException absent) { return; }
        File pack = new File(root, name);
        if (DiscImport.validPack(pack)) {
            if (sha.equals(prefs.getString(bundleKey, "")) ||
                    Release.newer(prefs.getString("hot-tag." + name, ""), version, true)) return;
        }
        try (android.content.res.AssetFileDescriptor fd = app.getAssets().openFd(name);
             InputStream in = fd.createInputStream()) {
            Release.verifiedCopy(in, pack, fd.getLength(), sha, progress);
        }
        prefs.edit().putString(bundleKey, sha).putString("sha." + name, sha)
                .putString("hot-tag." + name, version)
                .putLong("size." + name, pack.length())
                .putLong("time." + name, pack.lastModified()).apply();
    }

    void defaultPack(File root) throws IOException {
        File pack = new File(root, DiscImport.PERFORMANCE);
        if (!DiscImport.validPack(pack)) return;
        GameIni ini = ini();
        String configured = ini.get("paths", "shaders_pack", "");
        File existing = configured.isEmpty() ? null : new File(configured);
        if (existing == null || !existing.isAbsolute() || !DiscImport.validPack(existing)) {
            ini.set("paths", "shaders_pack", pack.getAbsolutePath());
            ini.save();
        }
    }
    GameIni ini() throws IOException { return new GameIni(new File(app.getFilesDir(), "halo3_odst.ini")); }

    boolean hot(Release release, String sums, File root, DiscImport.Progress keepChecking) throws IOException {
        boolean changed = false;
        for (Release.Asset asset : release.data) {
            keepChecking.show(asset.name, 0, asset.size);
            File file = new File(root, asset.name);
            String expected = asset.checksum(sums);
            String previous = prefs.getString("hot-tag." + asset.name, "");
            if (file.isFile() && Release.newer(previous, release.tag, true)) continue;
            if (file.isFile() && expected.equals(prefs.getString("sha." + asset.name, "")) &&
                    file.length() == prefs.getLong("size." + asset.name, -1) &&
                    file.lastModified() == prefs.getLong("time." + asset.name, -1)) continue;
            Release.download(asset, file, expected, keepChecking);
            prefs.edit().putString("sha." + asset.name, expected).putString("hot-tag." + asset.name, release.tag)
                    .putLong("size." + asset.name, file.length()).putLong("time." + asset.name, file.lastModified()).apply();
            changed = true;
        }
        return changed;
    }

    // API 35 requires the creator to opt in for the system installer to open
    // its confirmation activity. This API 35 mode is also supported on API 36.
    @SuppressWarnings("deprecation")
    private static ActivityOptions installOptions() {
        ActivityOptions options = ActivityOptions.makeBasic();
        if (Build.VERSION.SDK_INT >= 35) options.setPendingIntentCreatorBackgroundActivityStartMode(
                ActivityOptions.MODE_BACKGROUND_ACTIVITY_START_ALLOWED);
        return options;
    }

    void install(Release release, String sums, DiscImport.Progress progress) throws IOException {
        File apk = new File(app.getCacheDir(), "odst-update.apk");
        try {
            Release.download(release.apk, apk, release.apk.checksum(sums), progress);
            PackageInfo archive = app.getPackageManager().getPackageArchiveInfo(apk.toString(), 0);
            boolean includePre = includePrereleases();
            if (archive == null || !app.getPackageName().equals(archive.packageName) || archive.versionName == null ||
                    !Release.newer(archive.versionName, version, includePre) || !Release.sameVersion(release.tag, archive.versionName))
                throw new IOException("The APK package or version does not match this Halo 3: ODST release.");
            try {
                PackageInfo installed = app.getPackageManager().getPackageInfo(app.getPackageName(), 0);
                if (archive.getLongVersionCode() < installed.getLongVersionCode())
                    throw new IOException("The release APK has a lower Android version code than the installed build.");
            } catch (PackageManager.NameNotFoundException e) { throw new IOException(e); }
            try (ZipFile zip = new ZipFile(apk)) {
                if (zip.getEntry("lib/arm64-v8a/libodst.so") == null) throw new IOException("The APK lacks the ARM64 game library.");
            }
            PackageInstaller installer = app.getPackageManager().getPackageInstaller();
            PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            params.setAppPackageName(app.getPackageName());
            params.setSize(apk.length());
            if (Build.VERSION.SDK_INT >= 31) params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_REQUIRED);
            int id = installer.createSession(params);
            boolean committed = false;
            try (PackageInstaller.Session session = installer.openSession(id)) {
                try (InputStream in = new FileInputStream(apk); OutputStream out = session.openWrite("base.apk", 0, apk.length())) {
                    DiscImport.copy(in, out, apk.length(), new byte[262144], SILENT);
                    session.fsync(out);
                }
                Intent callback = new Intent(app, InstallResultActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                int flags = PendingIntent.FLAG_UPDATE_CURRENT;
                if (Build.VERSION.SDK_INT >= 31) flags |= PendingIntent.FLAG_MUTABLE;
                PendingIntent result = PendingIntent.getActivity(app, id, callback, flags, installOptions().toBundle());
                session.commit(result.getIntentSender());
                committed = true;
            } finally {
                if (!committed) installer.abandonSession(id);
            }
        } finally { Files.deleteIfExists(apk.toPath()); }
    }
}
