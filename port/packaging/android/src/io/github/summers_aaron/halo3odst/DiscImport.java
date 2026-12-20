package io.github.summers_aaron.halo3odst;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;

// Both SAF sources publish through the same staging directory. A completed staging
// tree can finish publishing after process death, including between two renames.
final class DiscImport {
    static final String PERFORMANCE = "odst_shaders_performance.pack";
    private static final String STAGE = ".odst-import", PUBLISH = ".publish";
    interface Progress { void show(String file, long done, long total) throws IOException; }
    interface Copy { void write(OutputStream out, byte[] buffer, Progress progress) throws IOException; }
    static final class Entry {
        final long size;
        final Copy copy;
        Entry(long size, Copy copy) { this.size = size; this.copy = copy; }
    }

    final Map<String, Entry> files = new LinkedHashMap<>();
    DiscImport() {}

    static String component(String name) throws IOException {
        if (name == null || name.isEmpty() || name.equals(".") || name.equals("..") ||
                name.length() > 255 || name.matches("(?s).*[\\\\/\\p{Cntrl}].*"))
            throw new IOException("The source contains an invalid file name.");
        return name.toLowerCase(Locale.ROOT);
    }

    boolean directory(String path) {
        String top = path.split("/", 2)[0];
        return top.equals("maps") || top.equals("bink") || top.equals("waves");
    }

    void add(String path, long size, Copy copy) throws IOException {
        if (!path.equals("default.xex") && !(path.contains("/") && directory(path))) return;
        if (files.size() >= 50000 || files.put(path, new Entry(size, copy)) != null)
            throw new IOException("Too many files or duplicate names in the disc.");
    }

    static void copy(InputStream in, OutputStream out, long size, byte[] buf, Progress progress) throws IOException {
        long n = 0;
        while (size < 0 || n < size) {
            int read = in.read(buf, 0, size < 0 ? buf.length : (int)Math.min(buf.length, size - n));
            if (read == -1 && size < 0) break;
            if (read <= 0) throw new EOFException("The source ended early. Check your disc image or folder.");
            out.write(buf, 0, read);
            n += read;
            progress.show("", n, size);
        }
    }

    private void require(String name) throws IOException {
        Entry entry = files.get(name);
        if (entry == null || entry.size == 0)
            throw new IOException("Missing " + name + ". Choose your retail Halo 3: ODST Campaign Disc 1 ISO or its extracted folder.");
    }

    void install(File root, Progress progress) throws IOException {
        if (files.containsKey("maps/005_intro.map"))
            throw new IOException("This is a Halo 3 disc. Choose Halo 3: ODST Campaign Disc 1 instead.");
        if (files.containsKey("maps/midship.map") || files.containsKey("maps/armory.map"))
            throw new IOException("This is Halo 3: ODST Disc 2 (Halo 3 Multiplayer). Choose Campaign Disc 1 instead.");
        require("default.xex");
        require("maps/mainmenu.map");
        require("maps/h100.map");
        long known = 0;
        boolean completeSizes = true;
        for (Entry e : files.values()) {
            if (e.size < 0) completeSizes = false;
            else known = Math.addExact(known, e.size);
        }
        if (known > root.getUsableSpace()) throw new IOException("Free at least " +
                ((known - root.getUsableSpace()) / 1048576 + 1) + " more MiB to import this disc.");
        final long total = completeSizes ? known : -1;
        File stage = new File(root, STAGE);
        Files.createDirectory(stage.toPath());
        boolean publish = false;
        try {
            long done = 0;
            byte[] buffer = new byte[256 * 1024];
            for (Map.Entry<String, Entry> item : files.entrySet()) {
                String name = item.getKey();
                File target = new File(stage, name);
                Files.createDirectories(target.getParentFile().toPath());
                long start = done;
                progress.show(name, start, total);
                try (OutputStream out = new FileOutputStream(target)) {
                    item.getValue().copy.write(out, buffer,
                            (ignored, n, size) -> progress.show(name, start + n, total));
                }
                if (name.endsWith(".map") && !map(target))
                    throw new IOException(name + " is not a retail Halo 3: ODST map.");
                if (name.equals("default.xex") && !startsWith(target, "XEX2"))
                    throw new IOException("default.xex is not an Xbox 360 executable.");
                done += target.length();
            }
            progress.show("Finishing import", done, total);
            Files.createFile(new File(stage, PUBLISH).toPath());
            publish = true;
            recover(root);
        } finally {
            if (!publish) drain(stage, null);
        }
    }

    static boolean validPack(File file) {
        // Performance (v2) shader pack header prefix, including full little-endian file length.
        try (DataInputStream in = new DataInputStream(new FileInputStream(file))) {
            if (in.readInt() != 0x48335350) return false;
            int version = Integer.reverseBytes(in.readInt());
            int header = Integer.reverseBytes(in.readInt());
            return version == 2 && header >= 16 && header <= file.length() &&
                    Integer.toUnsignedLong(Integer.reverseBytes(in.readInt())) == file.length();
        } catch (IOException e) { return false; }
    }

    static boolean startsWith(File file, String prefix) throws IOException {
        try (InputStream in = new FileInputStream(file)) {
            for (byte b : prefix.getBytes(StandardCharsets.ISO_8859_1)) if (in.read() != (b & 255)) return false;
            return true;
        }
    }

    static boolean map(File f) throws IOException {
        try (RandomAccessFile in = new RandomAccessFile(f, "r")) {
            if (in.length() < 0x13c || in.readInt() != 0x68656164 || in.readInt() != 11) return false;
            long declared = Integer.toUnsignedLong(in.readInt());
            if (declared < 0x13c || declared > in.length()) return false;
            in.seek(0x11c);
            byte[] build = new byte[32];
            in.readFully(build);
            return new String(build, StandardCharsets.ISO_8859_1).contains("atlas_relea");
        }
    }

    static final int DEFAULT_LANGUAGE_MASK = 0x5ff;

    static int scanMapLanguages(File mainmenu) {
        if (mainmenu == null || !mainmenu.isFile()) return DEFAULT_LANGUAGE_MASK;
        try (RandomAccessFile in = new RandomAccessFile(mainmenu, "r")) {
            if (in.length() < 0x500 || in.readInt() != 0x68656164 || in.readInt() != 11)
                return DEFAULT_LANGUAGE_MASK;
            in.seek(0x10);
            long ihVa = Integer.toUnsignedLong(in.readInt());
            if (ihVa == 0) return DEFAULT_LANGUAGE_MASK;
            in.seek(0x2e8);
            long vbase = Integer.toUnsignedLong(in.readInt());
            in.seek(0x474);
            long mask2 = Integer.toUnsignedLong(in.readInt());
            in.seek(0x47c + 16);
            long tagFile = (Integer.toUnsignedLong(in.readInt()) + mask2) & 0xffffffffL;

            long ihOff = tagFile + ((ihVa - vbase) & 0xffffffffL);
            if (ihOff + 0x28 > in.length()) return DEFAULT_LANGUAGE_MASK;
            in.seek(ihOff);
            int ngroups = in.readInt();
            long gVa = Integer.toUnsignedLong(in.readInt());
            int ntags = in.readInt();
            long tVa = Integer.toUnsignedLong(in.readInt());
            if (ngroups <= 0 || ngroups > 1024 || ntags <= 0 || ntags > 65536)
                return DEFAULT_LANGUAGE_MASK;

            int matgGroup = -1;
            long gOff = tagFile + ((gVa - vbase) & 0xffffffffL);
            in.seek(gOff);
            for (int i = 0; i < ngroups; i++) {
                int tag = in.readInt();
                in.skipBytes(12);
                if (tag == 0x6d617467) { matgGroup = i; break; }
            }
            if (matgGroup < 0) return DEFAULT_LANGUAGE_MASK;

            long matgVa = 0;
            long tOff = tagFile + ((tVa - vbase) & 0xffffffffL);
            in.seek(tOff);
            for (int i = 0; i < ntags; i++) {
                int gi = in.readShort();
                in.skipBytes(2);
                long addr = Integer.toUnsignedLong(in.readInt());
                if (gi == matgGroup) { matgVa = addr; break; }
            }
            if (matgVa == 0) return DEFAULT_LANGUAGE_MASK;

            long lpOff = tagFile + ((matgVa - vbase) & 0xffffffffL) + 0x1bc;
            if (lpOff + 12 * 0x44 > in.length()) return DEFAULT_LANGUAGE_MASK;
            int avail = 0;
            for (int i = 0; i < 12; i++) {
                in.seek(lpOff + (long)i * 0x44 + 8);
                int cnt = in.readInt();
                int dsz = in.readInt();
                if (cnt > 0 && dsz > 0) avail |= (1 << i);
            }
            return avail != 0 ? avail : DEFAULT_LANGUAGE_MASK;
        } catch (IOException e) {
            return DEFAULT_LANGUAGE_MASK;
        }
    }

    static boolean pending(File root) { return new File(root, STAGE).exists(); }

    static void recover(File root) throws IOException {
        File stage = new File(root, STAGE);
        if (!stage.exists()) return;
        File marker = new File(stage, PUBLISH);
        drain(stage, marker.isFile() ? root : null);
    }

    private static void drain(File dir, File destination) throws IOException {
        if (destination != null) Files.createDirectories(destination.toPath());
        File[] children = dir.listFiles();
        if (children == null) throw new IOException("Cannot access import staging storage.");
        for (File child : children) {
            if (child.getName().equals(PUBLISH)) continue;
            File target = destination == null ? null : new File(destination, child.getName());
            if (child.isDirectory()) drain(child, target);
            else if (target != null) Files.move(child.toPath(), target.toPath(), StandardCopyOption.ATOMIC_MOVE);
            else Files.delete(child.toPath());
        }
        Files.deleteIfExists(new File(dir, PUBLISH).toPath());
        Files.delete(dir.toPath());
    }
}
