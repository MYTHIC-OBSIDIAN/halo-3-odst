package io.github.summers_aaron.halo3odst;

import org.json.*;
import java.io.*;
import java.math.BigInteger;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.regex.*;

final class Release {
    private static final Pattern GIT_DESCRIBE = Pattern.compile("-(\\d+)-g[0-9a-fA-F]+$");
    private static final Pattern CORE_VERSION = Pattern.compile("^v?(\\d+)\\.(\\d+)\\.(\\d+)(?:\\.(\\d+))?(?:-([0-9A-Za-z][0-9A-Za-z.-]*))?$");
    private static final Pattern ALPHA_NUM = Pattern.compile("^([A-Za-z-]+)(\\d+)$");
    static final Pattern SEED = Pattern.compile("pipeline_keys\\.v2\\.[0-9a-fA-F]{8}\\.bin");
    static final String CHECKSUMS = "SHA256SUMS.txt";
    static final String ARM64_APK = "Halo3ODST-Android-arm64.apk";
    final String tag;
    final boolean prerelease;
    final List<Asset> data = new ArrayList<>();
    Asset apk, sums, apkSum;

    private static final class ParsedVersion {
        final BigInteger[] nums;
        final boolean prerelease;
        final List<Object> tokens;
        final BigInteger dist;

        ParsedVersion(BigInteger[] nums, boolean prerelease, List<Object> tokens, BigInteger dist) {
            this.nums = nums;
            this.prerelease = prerelease;
            this.tokens = tokens;
            this.dist = dist;
        }

        int compareTo(ParsedVersion other) {
            for (int i = 0; i < 4; i++) {
                int cmp = nums[i].compareTo(other.nums[i]);
                if (cmp != 0) return cmp;
            }
            if (prerelease != other.prerelease) return prerelease ? -1 : 1;
            int n = Math.min(tokens.size(), other.tokens.size());
            for (int i = 0; i < n; i++) {
                Object a = tokens.get(i), b = other.tokens.get(i);
                boolean aNum = a instanceof BigInteger, bNum = b instanceof BigInteger;
                if (aNum && bNum) {
                    int cmp = ((BigInteger)a).compareTo((BigInteger)b);
                    if (cmp != 0) return cmp;
                } else if (aNum != bNum) {
                    return aNum ? -1 : 1;
                } else {
                    int cmp = ((String)a).compareTo((String)b);
                    if (cmp != 0) return cmp;
                }
            }
            int sizeCmp = Integer.compare(tokens.size(), other.tokens.size());
            if (sizeCmp != 0) return sizeCmp;
            return dist.compareTo(other.dist);
        }
    }

    private static ParsedVersion parseVersion(String raw) {
        if (raw == null) return null;
        String s = raw.trim();
        if (s.endsWith("-dirty")) s = s.substring(0, s.length() - 6);
        BigInteger dist = BigInteger.ZERO;
        Matcher git = GIT_DESCRIBE.matcher(s);
        if (git.find()) {
            dist = new BigInteger(git.group(1));
            s = s.substring(0, git.start());
        }
        Matcher m = CORE_VERSION.matcher(s);
        if (!m.matches()) return null;
        BigInteger[] nums = new BigInteger[4];
        for (int i = 0; i < 4; i++) {
            nums[i] = new BigInteger(m.group(i + 1) == null ? "0" : m.group(i + 1));
        }
        String pre = m.group(5);
        List<Object> tokens = new ArrayList<>();
        if (pre != null && !pre.isEmpty()) {
            for (String part : pre.split("\\.")) {
                if (part.isEmpty()) return null;
                if (part.matches("\\d+")) {
                    tokens.add(new BigInteger(part));
                } else {
                    Matcher an = ALPHA_NUM.matcher(part);
                    if (an.matches()) {
                        tokens.add(an.group(1).toLowerCase(Locale.ROOT));
                        tokens.add(new BigInteger(an.group(2)));
                    } else {
                        tokens.add(part.toLowerCase(Locale.ROOT));
                    }
                }
            }
        }
        return new ParsedVersion(nums, !tokens.isEmpty(), tokens, dist);
    }

    static boolean newer(String candidate, String current) {
        return newer(candidate, current, false);
    }

    static boolean newer(String candidate, String current, boolean includePrereleases) {
        ParsedVersion a = parseVersion(candidate);
        ParsedVersion b = parseVersion(current);
        if (a == null || b == null) return false;
        if (a.prerelease && !includePrereleases) return false;
        return a.compareTo(b) > 0;
    }

    static boolean sameVersion(String a, String b) {
        ParsedVersion pa = parseVersion(a);
        ParsedVersion pb = parseVersion(b);
        return pa != null && pb != null && pa.compareTo(pb) == 0;
    }

    static URL url(String address) throws IOException {
        URL url = new URL(address);
        if (url.getHost().isEmpty() || url.getUserInfo() != null) throw new IOException("Invalid release URL.");
        if (!url.getProtocol().equals("https") && !(url.getProtocol().equals("http") &&
                Arrays.asList("localhost", "127.0.0.1", "10.0.2.2").contains(url.getHost())))
            throw new IOException("Use an HTTPS release URL or a local test server.");
        return url;
    }

    static final class Asset {
        final String name, digest;
        final URL url;
        final long size;
        Asset(JSONObject object) throws JSONException, IOException {
            name = object.getString("name");
            url = url(object.getString("browser_download_url"));
            String raw = object.optString("digest");
            digest = raw.startsWith("sha256:") ? hash(raw.substring(7)) : null;
            size = object.optLong("size", -1);
        }
        String checksum(String manifest) throws IOException {
            if (manifest == null && digest != null) return digest;
            String match = null;
            if (manifest != null) {
                for (String line : manifest.split("\\r?\\n")) {
                    Matcher m = Pattern.compile("^([0-9a-fA-F]{64})\\s+\\*?(?:\\./)?(.+)$").matcher(line);
                    if (m.matches() && m.group(2).equals(name)) {
                        if (match != null) throw new IOException("Duplicate SHA-256 for " + name);
                        match = hash(m.group(1));
                    }
                }
            }
            if (match == null) throw new IOException("The release has no SHA-256 for " + name);
            if (digest != null && !digest.equals(match)) throw new IOException("Conflicting release checksums for " + name);
            return match;
        }
    }

    private static JSONObject pickRelease(String json, boolean includePrereleases) throws IOException, JSONException {
        String trimmed = json.trim();
        if (!trimmed.startsWith("[")) return new JSONObject(trimmed);
        JSONArray list = new JSONArray(trimmed);
        JSONObject fallback = null;
        for (int i = 0; i < list.length(); i++) {
            JSONObject cand = list.getJSONObject(i);
            if (cand.optBoolean("draft") || (!includePrereleases && cand.optBoolean("prerelease"))) continue;
            if (fallback == null) fallback = cand;
            JSONArray assets = cand.optJSONArray("assets");
            if (assets == null) continue;
            for (int j = 0; j < assets.length(); j++) {
                String lower = assets.getJSONObject(j).optString("name", "").toLowerCase(Locale.ROOT);
                if (lower.matches("halo3odst-[a-z0-9._-]+\\.apk") && !lower.contains("x86") &&
                        !lower.contains("armeabi") && !lower.contains("armv7"))
                    return cand;
            }
        }
        if (fallback != null) return fallback;
        throw new IOException("No published release found.");
    }

    Release(String json) throws IOException, JSONException {
        this(json, false);
    }

    Release(String json, boolean includePrereleases) throws IOException, JSONException {
        JSONObject release = pickRelease(json, includePrereleases);
        tag = release.getString("tag_name");
        prerelease = release.optBoolean("prerelease", false);
        JSONArray assets = release.getJSONArray("assets");
        Set<String> names = new HashSet<>();
        int best = 0;
        for (int i = 0; i < assets.length(); i++) {
            JSONObject info = assets.getJSONObject(i);
            String name = info.getString("name");
            if (!names.add(name)) throw new IOException("Duplicate release asset: " + name);
            if (name.equals(CHECKSUMS)) sums = new Asset(info);
            else if (name.equals(ARM64_APK + ".sha256")) apkSum = new Asset(info);
            else if (name.equals(DiscImport.PERFORMANCE) || SEED.matcher(name).matches()) data.add(new Asset(info));
            else {
                String lower = name.toLowerCase(Locale.ROOT);
                if (!lower.matches("halo3odst-[a-z0-9._-]+\\.apk") || lower.contains("x86") ||
                        lower.contains("armeabi") || lower.contains("armv7")) continue;
                int rank = ARM64_APK.equalsIgnoreCase(name) ? 3 : lower.contains("arm64") ? 2 : 1;
                if (rank > best) { apk = new Asset(info); best = rank; }
            }
        }
    }

    private static String hash(String input) throws IOException {
        if (!input.matches("[a-fA-F0-9]{64}")) throw new IOException("Invalid release SHA-256.");
        return input.toLowerCase(Locale.ROOT);
    }

    static HttpURLConnection connect(URL start) throws IOException {
        URL url = start;
        for (int i = 0; i < 6; i++) {
            HttpURLConnection c = (HttpURLConnection)url.openConnection();
            c.setConnectTimeout(5000);
            c.setReadTimeout(20000);
            c.setRequestProperty("User-Agent", "Halo3ODST-Android");
            c.setInstanceFollowRedirects(false);
            try {
                int code = c.getResponseCode();
                if (code == 200) return c;
                String location = c.getHeaderField("Location");
                if (code < 300 || code >= 400 || location == null) throw new IOException("Release server returned HTTP " + code);
                URL next = url(new URL(url, location).toString());
                if (url.getProtocol().equals("https") && !next.getProtocol().equals("https"))
                    throw new IOException("Insecure release redirect.");
                url = next;
            } catch (IOException e) {
                c.disconnect();
                throw e;
            }
            c.disconnect();
        }
        throw new IOException("Too many release redirects.");
    }

    static String text(URL url) throws IOException {
        HttpURLConnection c = connect(url);
        try (InputStream in = c.getInputStream(); ByteArrayOutputStream out = new ByteArrayOutputStream()) {
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) != -1) {
                if (out.size() + n > 1024 * 1024) throw new IOException("Release metadata is too large.");
                out.write(buf, 0, n);
            }
            return out.toString(StandardCharsets.UTF_8.name());
        } finally { c.disconnect(); }
    }

    // The old inode remains readable by the running game until it closes it.
    static void verifiedCopy(InputStream input, File dest, long size, String expected,
                             DiscImport.Progress progress) throws IOException {
        MessageDigest md;
        try { md = MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException impossible) { throw new AssertionError(impossible); }
        File tmp = new File(dest.getParentFile(), "." + dest.getName() + ".tmp");
        try {
            try (FileOutputStream output = new FileOutputStream(tmp)) {
                DiscImport.copy(new DigestInputStream(input, md), output, -1, new byte[262144], (name, done, unused) -> {
                    if (size >= 0 && done > size) throw new IOException("Release file exceeds expected size.");
                    progress.show(dest.getName(), done, size);
                });
                output.getFD().sync();
            }
            String actual = String.format(Locale.ROOT, "%064x", new BigInteger(1, md.digest()));
            if ((size >= 0 && tmp.length() != size) || !actual.equals(hash(expected)))
                throw new IOException("SHA-256 or size verification failed for " + dest.getName());
            if (dest.getName().equals(DiscImport.PERFORMANCE) && !DiscImport.validPack(tmp))
                throw new IOException("The downloaded shader pack has an invalid header.");
            Files.move(tmp.toPath(), dest.toPath(), StandardCopyOption.ATOMIC_MOVE);
        } finally { Files.deleteIfExists(tmp.toPath()); }
    }

    static void download(Asset asset, File dest, String expected, DiscImport.Progress progress) throws IOException {
        HttpURLConnection c = connect(asset.url);
        try (InputStream in = c.getInputStream()) {
            verifiedCopy(in, dest, asset.size, expected, progress);
        } finally { c.disconnect(); }
    }
}
