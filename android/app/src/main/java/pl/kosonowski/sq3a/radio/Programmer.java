package pl.kosonowski.sq3a.radio;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.net.ConnectivityManager;
import android.os.Handler;
import android.os.Looper;
import android.print.PrintManager;
import android.view.ViewGroup;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebMessage;
import android.webkit.WebMessagePort;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayInputStream;
import java.io.FilterInputStream;
import java.io.IOException;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Base64;
import java.util.Map;
import java.util.concurrent.Executor;
import java.util.function.Consumer;
import java.util.function.BiConsumer;
import java.util.regex.Pattern;

/** Runs the packaged programmer on a private HTTPS origin. Only the local page receives the radio port. */
final class Programmer {
    private static final String HOST = "appassets.androidplatform.net";
    private static final Uri ORIGIN = Uri.parse("https://" + HOST);
    static final String SITE = "https://uv5r.sq3a.pl/";
    private static final Pattern PATH = Pattern.compile("^/[A-Za-z0-9_./-]+$");
    private static final Pattern DATA = Pattern.compile(
            "^/(?:versions/[A-Za-z0-9_.-]+\\.json|(?:market|apps)/(?:[A-Za-z0-9_.-]+/)*[A-Za-z0-9_.-]+\\.(?:json|bin)"
            + "|sdk/[A-Za-z0-9_.-]+\\.a|toolchain/(?:[A-Za-z0-9_.-]+/)?(?:llvm\\.wasm\\.gz|clang-include\\.json|libclang_rt\\.builtins\\.a))$");
    private static final String CSP = "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; "
            + "img-src 'self' data: blob:; connect-src 'self' https://api.github.com https://raw.githubusercontent.com; "
            + "worker-src 'self'; frame-src 'self'; object-src 'none'; base-uri 'none'; form-action 'none'";
    private static final int PICK_FILE = 31, SAVE_FILE = 32;
    private final Activity activity;
    private final BiConsumer<byte[], Consumer<Boolean>> transport;
    private final Executor worker;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Consumer<String> action;
    private final WebView view;
    private final String language;
    private String connection = "offline";
    private WebMessagePort endpoint;
    private ValueCallback<Uri[]> filePicker;
    private byte[] exportBytes;
    private int exportId;
    private boolean closed;

    @SuppressLint("SetJavaScriptEnabled")
    Programmer(Activity activity, Executor worker, String language, BiConsumer<byte[], Consumer<Boolean>> transport,
               Consumer<String> action) {
        this.activity = activity;
        this.transport = transport;
        this.worker = worker;
        this.language = language;
        this.action = action;
        view = new WebView(activity);
        var settings = view.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setMediaPlaybackRequiresUserGesture(true);
        view.setWebChromeClient(new WebChromeClient() {
            @Override public boolean onShowFileChooser(WebView web, ValueCallback<Uri[]> result, FileChooserParams params) {
                if (filePicker != null) return false;
                var pick = new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE);
                try {
                    filePicker = result;
                    activity.startActivityForResult(pick, PICK_FILE);
                    return true;
                } catch (android.content.ActivityNotFoundException ex) {
                    filePicker = null;
                    return false;
                }
            }
        });
        view.setWebViewClient(new WebViewClient() {
            @Override public WebResourceResponse shouldInterceptRequest(WebView web, WebResourceRequest request) {
                var url = request.getUrl();
                if ("https".equals(url.getScheme()) && HOST.equals(url.getHost())) return resource(url.getPath());
                if ("https".equals(url.getScheme()) && ("api.github.com".equals(url.getHost())
                        || "raw.githubusercontent.com".equals(url.getHost())) && !request.isForMainFrame()) return null;
                return missing();
            }

            @Override public boolean shouldOverrideUrlLoading(WebView web, WebResourceRequest request) {
                var url = request.getUrl();
                if (!request.isForMainFrame()) return !HOST.equals(url.getHost()) || !"/index.html".equals(url.getPath());
                if (localPage(url)) return false;
                if ("https".equals(url.getScheme())) {
                    if (HOST.equals(url.getHost())) url = url.buildUpon().authority("uv5r.sq3a.pl").build();
                    try { activity.startActivity(new Intent(Intent.ACTION_VIEW, url)); }
                    catch (android.content.ActivityNotFoundException ignored) { /* no external browser */ }
                }
                return true;
            }

            @Override public void onPageStarted(WebView web, String url, android.graphics.Bitmap favicon) {
                if (endpoint != null) endpoint.close();
                endpoint = null;
            }

            @Override public void onPageFinished(WebView web, String url) {
                if (closed || endpoint != null || !localPage(Uri.parse(url))) return;
                var selected = Uri.parse(url).getQueryParameter("lang");
                if (("pl".equals(selected) || "en".equals(selected)) && !selected.equals(language)) {
                    AppLanguage.select(activity, selected);
                    return;
                }
                var ports = view.createWebMessageChannel();
                endpoint = ports[0];
                endpoint.setWebMessageCallback(new WebMessagePort.WebMessageCallback() {
                    @Override public void onMessage(WebMessagePort port, WebMessage message) {
                        if (!closed && port == endpoint && view.getUrl() != null && localPage(Uri.parse(view.getUrl()))) {
                            receive(message.getData());
                        }
                    }
                });
                view.postWebMessage(new WebMessage("sq3a-host", new WebMessagePort[]{ports[1]}), ORIGIN);
            }
        });
    }

    WebView view() { return view; }

    void start(String route) { view.loadUrl(ORIGIN + "/remote.html?lang=" + language + "#" + route); }

    String route() {
        return view.getUrl() == null ? "remote" : Uri.parse(view.getUrl()).getFragment();
    }

    void connection(String state) {
        connection = state;
        send("connection", 0, connection);
    }

    void gps(String position) { send("gps", 0, position); }

    private static boolean localPage(Uri uri) {
        return "https".equals(uri.getScheme()) && HOST.equals(uri.getHost()) && "/remote.html".equals(uri.getPath())
                && uri.getPort() == -1;
    }

    private WebResourceResponse resource(String path) {
        if (path == null || !PATH.matcher(path).matches() || path.contains("..")) return missing();
        String mime = mime(path);
        Map<String, String> headers = Map.of("Content-Security-Policy", CSP, "X-Content-Type-Options", "nosniff");
        if (!DATA.matcher(path).matches()) return bundled(path, mime, headers);
        var network = activity.getSystemService(ConnectivityManager.class);
        if (network == null || network.getActiveNetwork() == null) return bundled(path, mime, headers);
        HttpURLConnection connection = null;
        try {
            connection = (HttpURLConnection) new URL(SITE + path.substring(1)).openConnection();
            connection.setInstanceFollowRedirects(false);
            connection.setConnectTimeout(8000);
            connection.setReadTimeout(15000);
            if (connection.getResponseCode() != 200) { connection.disconnect(); return bundled(path, mime, headers); }
            var source = connection;
            var stream = new FilterInputStream(source.getInputStream()) {
                @Override public void close() throws IOException {
                    try { super.close(); } finally { source.disconnect(); }
                }
            };
            long length = source.getContentLengthLong();
            if (length >= 0) headers = Map.of("X-Content-Type-Options", "nosniff", "Content-Length", Long.toString(length));
            return new WebResourceResponse(mime, encoding(mime), 200, "OK", headers, stream);
        } catch (IOException ex) {
            if (connection != null) connection.disconnect();
            return bundled(path, mime, headers);
        }
    }

    private WebResourceResponse bundled(String path, String mime, Map<String, String> headers) {
        String asset = path.equals("/toolchain/llvm.wasm.gz") ? path + ".asset" : path;
        try {
            return new WebResourceResponse(mime, encoding(mime), 200, "OK", headers,
                    activity.getAssets().open("programmer" + asset));
        } catch (IOException absent) {
            return missing();
        }
    }

    private static String mime(String path) {
        if (path.endsWith(".html")) return "text/html";
        if (path.endsWith(".js")) return "text/javascript";
        if (path.endsWith(".css")) return "text/css";
        if (path.endsWith(".json")) return "application/json";
        if (path.endsWith(".png")) return "image/png";
        if (path.endsWith(".jpg")) return "image/jpeg";
        if (path.endsWith(".svg")) return "image/svg+xml";
        return "application/octet-stream";
    }

    private static String encoding(String mime) { return mime.startsWith("text/") || "application/json".equals(mime) ? "UTF-8" : null; }

    private static WebResourceResponse missing() {
        return new WebResourceResponse("text/plain", "UTF-8", 404, "Not Found",
                Map.of("X-Content-Type-Options", "nosniff"), new ByteArrayInputStream(new byte[0]));
    }

    void bytes(byte[] bytes) {
        String data = Base64.getEncoder().encodeToString(bytes);
        ui.post(() -> send("data", 0, data));
    }

    private void receive(String data) {
        if (data == null || data.length() > 5_700_000) return;
        try {
            var message = new JSONObject(data);
            int id = message.optInt("id");
            switch (message.getString("type")) {
                case "write" -> {
                    String encoded = message.getString("data");
                    if (encoded.length() > 22_000) { send("error", id, "write"); return; }
                    byte[] bytes = Base64.getDecoder().decode(encoded);
                    transport.accept(bytes, success -> send(success ? "ok" : "error", id, success ? "" : "write"));
                }
                case "ready" -> send("connection", 0, connection);
                case "disconnect", "ble", "usb", "gps", "apk-update", "pairing-help", "screen-on", "screen-off" -> action.accept(message.getString("type"));
                case "save" -> save(id, message);
                case "print" -> {
                    var printing = activity.getSystemService(PrintManager.class);
                    if (printing == null) { send("error", id, "print"); return; }
                    String name = message.optString("name", "Radio");
                    printing.print(name, view.createPrintDocumentAdapter(name), null);
                    send("ok", id, "");
                }
                default -> send("error", id, "request");
            }
        } catch (JSONException | IllegalArgumentException | IllegalStateException ignored) { /* malformed page messages are not forwarded */ }
    }

    private void save(int id, JSONObject message) throws JSONException {
        if (exportBytes != null) { send("error", id, "save"); return; }
        String name = message.getString("name");
        String mime = message.getString("mime");
        if (name.isBlank() || name.length() > 160 || name.indexOf('/') >= 0 || name.indexOf('\\') >= 0
                || name.chars().anyMatch(Character::isISOControl) || !mime.matches("[a-z]+/[a-z0-9.+-]+")) {
            send("error", id, "save");
            return;
        }
        byte[] file = Base64.getDecoder().decode(message.getString("data"));
        exportBytes = file;
        exportId = id;
        try {
            var intent = new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE);
            activity.startActivityForResult(intent.setType(mime).putExtra(Intent.EXTRA_TITLE, name), SAVE_FILE);
        } catch (android.content.ActivityNotFoundException ex) {
            exportBytes = null;
            send("error", id, "save");
        }
    }

    void activityResult(int code, int result, Intent data) {
        if (code == PICK_FILE && filePicker != null) {
            var callback = filePicker;
            filePicker = null;
            callback.onReceiveValue(WebChromeClient.FileChooserParams.parseResult(result, data));
        }
        if (code != SAVE_FILE || exportBytes == null) return;
        var file = exportBytes;
        int id = exportId;
        exportBytes = null;
        if (result != Activity.RESULT_OK || data == null || data.getData() == null) { send("ok", id, ""); return; }
        Uri destination = data.getData();
        worker.execute(() -> {
            try (var stream = activity.getContentResolver().openOutputStream(destination)) {
                if (stream == null) throw new IOException("No output stream");
                stream.write(file);
                ui.post(() -> send("ok", id, ""));
            } catch (IOException | SecurityException ex) {
                ui.post(() -> send("error", id, "save"));
            }
        });
    }

    private void send(String type, int id, String data) {
        if (closed || endpoint == null) return;
        try {
            endpoint.postMessage(new WebMessage(new JSONObject().put("type", type).put("id", id).put("data", data).toString()));
        } catch (JSONException | IllegalStateException ignored) { /* the page closed */ }
    }

    void close() {
        if (closed) return;
        closed = true;
        if (endpoint != null) endpoint.close();
        if (filePicker != null) filePicker.onReceiveValue(null);
        if (view.getParent() instanceof ViewGroup parent) parent.removeView(view);
        view.destroy();
    }
}
