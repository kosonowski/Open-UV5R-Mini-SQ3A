package pl.kosonowski.sq3a.radio;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.provider.Settings;
import android.widget.Toast;

import org.json.JSONObject;

import java.io.File;
import java.io.IOException;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.concurrent.Executors;
import java.util.function.Consumer;
import java.util.function.BooleanSupplier;

/** GitHub Pages release discovery and a signature-preserving, user-confirmed Android update. */
final class AndroidUpdates implements AutoCloseable {
    private static final String DOWNLOADS = Programmer.SITE + "downloads/";
    private static final long MAX_APK = 50L * 1024 * 1024;
    private final Activity activity;
    private final java.util.concurrent.ExecutorService worker = Executors.newSingleThreadExecutor();
    private final long installedCode;
    private final BooleanSupplier blocked;
    private long offered;
    private boolean running;
    private volatile boolean closed;

    record Release(long code, String version, String file, String sha256, long size) {
        static Release parse(JSONObject value) throws Exception {
            long code = value.getLong("versionCode"), size = value.getLong("bytes");
            String version = value.getString("versionName"), file = value.getString("file"), sha = value.getString("sha256");
            if (code <= 0 || size <= 0 || size > MAX_APK || !version.matches("[0-9]+\\.[0-9]+\\.[0-9]+")
                    || !file.equals("Baofeng-UV5R-" + version + "-debug.apk") || !sha.matches("[a-f0-9]{64}")) {
                throw new IOException("Malformed release");
            }
            return new Release(code, version, file, sha, size);
        }
    }

    record Firmware(String current, String newer) {}

    AndroidUpdates(Activity activity, BooleanSupplier blocked) {
        this.activity = activity;
        this.blocked = blocked;
        try {
            installedCode = activity.getPackageManager().getPackageInfo(activity.getPackageName(), 0).getLongVersionCode();
        } catch (PackageManager.NameNotFoundException ex) { throw new IllegalStateException(ex); }
    }

    void check(boolean manual) {
        if (closed || running) return;
        running = true;
        worker.execute(() -> {
            try {
                var connection = get("android-update.json");
                Release release;
                try (var stream = connection.getInputStream()) {
                    byte[] bytes = new byte[4097];
                    int count = 0;
                    while (count < bytes.length) {
                        int n = stream.read(bytes, count, bytes.length - count);
                        if (n < 0) break;
                        count += n;
                    }
                    if (count > 4096) throw new IOException("Release metadata too large");
                    release = Release.parse(new JSONObject(new String(bytes, 0, count, StandardCharsets.UTF_8)));
                } finally { connection.disconnect(); }
                activity.runOnUiThread(() -> {
                    running = false;
                    if (closed || activity.isFinishing()) return;
                    if (release.code() > installedCode) {
                        if ((!manual && release.code() == offered) || blocked.getAsBoolean()) return;
                        offered = release.code();
                        offer(release);
                    } else if (manual) message(R.string.apk_current);
                });
            } catch (Exception ex) {
                activity.runOnUiThread(() -> { running = false; if (manual && !closed) message(R.string.apk_check_failed); });
            }
        });
    }

    private void offer(Release release) {
        new AlertDialog.Builder(activity).setTitle(R.string.apk_update_title)
                .setMessage(activity.getString(R.string.apk_update_version, release.version()))
                .setNegativeButton(android.R.string.cancel, null)
                .setPositiveButton(R.string.apk_download, (dialog, which) -> download(release)).show();
    }

    private static HttpURLConnection get(String file) throws IOException {
        return connect(DOWNLOADS + file);
    }

    private static HttpURLConnection connect(String address) throws IOException {
        var connection = (HttpURLConnection) new URL(address).openConnection();
        connection.setInstanceFollowRedirects(false);
        connection.setConnectTimeout(8000);
        connection.setReadTimeout(15000);
        return connection;
    }

    void checkFirmware(String build, Consumer<Firmware> offer) {
        if (closed || !build.matches("v[0-9]+\\.[0-9]+\\.[0-9]+(?:-web(?:-[a-f0-9]+)*)?")) return;
        worker.execute(() -> {
            try {
                var connection = connect(Programmer.SITE + "versions/index.json");
                JSONObject index;
                try (var stream = connection.getInputStream()) {
                    var data = new java.io.ByteArrayOutputStream();
                    var buffer = new byte[8192];
                    for (int n; (n = stream.read(buffer)) != -1;) {
                        if (data.size() + n > 1024 * 1024) throw new IOException("Firmware index too large");
                        data.write(buffer, 0, n);
                    }
                    index = new JSONObject(data.toString(StandardCharsets.UTF_8.name()));
                } finally { connection.disconnect(); }
                Firmware update = firmware(index, build.split("-web", 2)[0]);
                if (update != null) activity.runOnUiThread(() -> { if (!closed && !activity.isFinishing()) offer.accept(update); });
            } catch (Exception ignored) { /* a firmware check is also available in the programmer */ }
        });
    }

    private static Firmware firmware(JSONObject index, String tag) throws Exception {
        var releases = index.getJSONArray("releases");
        JSONObject newest = null, current = null;
        for (int i = 0; i < releases.length(); i++) {
            JSONObject item = releases.getJSONObject(i);
            if (!"SQ3A".equals(item.optString("edition")) || !item.optString("tag").matches("v[0-9]+\\.[0-9]+\\.[0-9]+")) continue;
            if (newest == null) newest = item;
            if (tag.equals(item.getString("tag"))) current = item;
        }
        if (current == null || newest == current) return null;
        var commits = index.getJSONArray("commits");
        String oldBuild = "", newBuild = "";
        for (int i = 0; i < commits.length(); i++) {
            JSONObject commit = commits.getJSONObject(i);
            String sha = commit.optString("sha");
            if (sha.equals(current.getString("sha"))) oldBuild = commit.optString("fw");
            if (sha.equals(newest.getString("sha"))) newBuild = commit.optString("fw");
        }
        if (newBuild.isEmpty() || oldBuild.isEmpty() || newBuild.equals(oldBuild)) return null;
        String[] installed = tag.substring(1).split("\\.");
        String[] target = newest.getString("tag").substring(1).split("\\.");
        for (int i = 0; i < installed.length; i++) {
            int order = Integer.compare(Integer.parseInt(target[i]), Integer.parseInt(installed[i]));
            if (order < 0) return null;
            if (order > 0) return new Firmware(firmwareLabel(current, installed), firmwareLabel(newest, target));
        }
        return null;
    }

    private static String firmwareLabel(JSONObject release, String[] parts) {
        String label = release.optString("label");
        if (label.matches("v2\\.[0-9]+\\.[0-9]+")) return label;
        if ("2".equals(parts[0])) return release.optString("tag");
        return "S." + parts[0] + ("0".equals(parts[1]) ? "" : "." + parts[1]) + "." + parts[2];
    }

    private void download(Release release) {
        if (closed || running) return;
        running = true;
        message(R.string.apk_downloading);
        worker.execute(() -> {
            File apk = null;
            try {
                apk = File.createTempFile("update-", ".apk", activity.getCacheDir());
                var connection = get(release.file());
                var digest = MessageDigest.getInstance("SHA-256");
                try (var stream = connection.getInputStream(); var destination = Files.newOutputStream(apk.toPath())) {
                    byte[] buffer = new byte[32768];
                    long total = 0;
                    for (int n; !closed && (n = stream.read(buffer)) != -1;) {
                        total += n;
                        if (total > release.size()) throw new IOException("Wrong APK size");
                        digest.update(buffer, 0, n);
                        destination.write(buffer, 0, n);
                    }
                    if (total != release.size() || !Arrays.equals(digest.digest(), parseHash(release.sha256()))) {
                        throw new IOException("Wrong APK checksum");
                    }
                } finally { connection.disconnect(); }
                verifyPackage(apk, release);
                var verified = apk;
                activity.runOnUiThread(() -> {
                    running = false;
                    if (closed || activity.isFinishing()) { verified.delete(); return; }
                    promptInstall(verified);
                });
            } catch (Exception ex) {
                if (apk != null) apk.delete();
                activity.runOnUiThread(() -> { running = false; if (!closed) message(R.string.apk_verification_failed); });
            }
        });
    }

    private static byte[] parseHash(String sha) {
        byte[] value = new byte[32];
        for (int i = 0; i < value.length; i++) value[i] = (byte)Integer.parseInt(sha.substring(2 * i, 2 * i + 2), 16);
        return value;
    }

    private void verifyPackage(File apk, Release release) throws Exception {
        var pm = activity.getPackageManager();
        var previous = pm.getPackageInfo(activity.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES);
        var future = pm.getPackageArchiveInfo(apk.getAbsolutePath(), PackageManager.GET_SIGNING_CERTIFICATES);
        if (future == null || future.signingInfo == null || previous.signingInfo == null
                || !activity.getPackageName().equals(future.packageName) || release.code() != future.getLongVersionCode()
                || !release.version().equals(future.versionName)
                || !Arrays.equals(future.signingInfo.getApkContentsSigners(), previous.signingInfo.getApkContentsSigners())) {
            throw new IOException("Incompatible APK signature or version");
        }
    }

    private void promptInstall(File apk) {
        if (!activity.getPackageManager().canRequestPackageInstalls()) {
            apk.delete();
            new AlertDialog.Builder(activity).setTitle(R.string.apk_update_title).setMessage(R.string.apk_install_permission)
                    .setNegativeButton(android.R.string.cancel, null)
                    .setPositiveButton(R.string.apk_open_settings, (d, i) -> activity.startActivity(
                            new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + activity.getPackageName()))))
                    .show();
            return;
        }
        new AlertDialog.Builder(activity).setTitle(R.string.apk_update_title).setMessage(R.string.apk_verified)
                .setOnCancelListener(d -> apk.delete())
                .setNegativeButton(android.R.string.cancel, (d, i) -> apk.delete())
                .setPositiveButton(R.string.apk_install, (d, i) -> worker.execute(() -> stage(apk))).show();
    }

    private void stage(File apk) {
        var installer = activity.getPackageManager().getPackageInstaller();
        int id = -1;
        try {
            var params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            params.setAppPackageName(activity.getPackageName());
            params.setSize(apk.length());
            params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_REQUIRED);
            id = installer.createSession(params);
            try (var session = installer.openSession(id)) {
                try (var output = session.openWrite("base.apk", 0, apk.length())) {
                    Files.copy(apk.toPath(), output);
                    session.fsync(output);
                }
                var result = PendingIntent.getBroadcast(activity, id, new Intent(activity, InstallResult.class),
                        PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
                session.commit(result.getIntentSender());
            }
        } catch (Exception ex) {
            if (id >= 0) try { installer.abandonSession(id); } catch (SecurityException ignored) { /* already closed */ }
            activity.runOnUiThread(() -> { if (!closed) message(R.string.apk_verification_failed); });
        } finally { apk.delete(); }
    }

    public static final class InstallResult extends BroadcastReceiver {
        @Override public void onReceive(Context context, Intent intent) {
            int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                @SuppressWarnings("deprecation") Intent request = intent.getParcelableExtra(Intent.EXTRA_INTENT);
                if (request != null) context.startActivity(request.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            } else if (status != PackageInstaller.STATUS_SUCCESS && status != PackageInstaller.STATUS_FAILURE_ABORTED) {
                Toast.makeText(context, R.string.apk_verification_failed, Toast.LENGTH_LONG).show();
            }
        }
    }

    private void message(int id) { Toast.makeText(activity, id, Toast.LENGTH_LONG).show(); }

    @Override public void close() {
        closed = true;
        worker.shutdownNow();
    }
}
