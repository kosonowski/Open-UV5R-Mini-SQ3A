package pl.kosonowski.sq3a.radio;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.AlertDialog;
import android.app.PendingIntent;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanFilter;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Typeface;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbManager;
import android.location.Location;
import android.location.LocationManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.Handler;
import android.os.Looper;
import android.os.Messenger;
import android.os.ParcelUuid;
import android.view.WindowInsets;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import com.hoho.android.usbserial.driver.UsbSerialPort;
import com.hoho.android.usbserial.driver.UsbSerialProber;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Scanner;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

@SuppressLint("MissingPermission") // Runtime checks guard BLE scanning and precise location request.
public final class MainActivity extends Activity {
    private static final int REQUEST_BLE = 1, REQUEST_GPS = 2;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final java.util.concurrent.ExecutorService worker = Executors.newSingleThreadExecutor();
    private final List<Button> radioButtons = new ArrayList<>();
    private final Bitmap screen = Bitmap.createBitmap(128, 128, Bitmap.Config.ARGB_8888);
    private final int[] pixels = new int[128 * 128];
    private RadioPicture picture = new RadioPicture();
    private RadioSession session;
    private UsbSerialPort waitingPort;
    private ScanCallback scanning;
    private CancellationSignal gpsRequest;
    private Location fix;
    private String connectionStatus, radioStatus = "", gpsStatus = "";
    private boolean busy, destroyed, drawQueued, resync;
    private int generation, layout, servicePage, pictureSequence = -1;
    private TextView statusView, radioView, gpsView;
    private ImageView image;
    private Button copyPosition;
    private AlertDialog aprsDialog;
    private int aprsSequence;
    private final ArrayDeque<String> aprsPackets = new ArrayDeque<>();
    private final Runnable aprsTick = new Runnable() {
        @Override public void run() {
            var monitor = aprsDialog;
            if (monitor == null || !monitor.isShowing() || session == null) return;
            if (!busy) {
                int cursor = aprsSequence;
                request(link -> {
                    try { return RadioTnc.receive(link, cursor); }
                    catch (RadioSession.Refusal ex) { throw new RadioSession.Refusal("tnc-unsupported"); }
                }, packet -> {
                    if (packet == null || aprsDialog != monitor) return;
                    aprsSequence = packet.sequence();
                    try {
                        aprsPackets.addFirst(AprsUiFrame.decode(packet.frame().payload()).summary());
                        if (aprsPackets.size() > 20) aprsPackets.removeLast();
                    } catch (IllegalArgumentException ex) { return; } // Valid AX.25 can carry a protocol other than APRS.
                    monitor.setMessage(String.join("\n\n", aprsPackets));
                });
            }
            ui.postDelayed(this, 750);
        }
    };
    private final Runnable pictureTick = new Runnable() {
        @Override public void run() {
            if (session != null && !busy) {
                boolean refresh = resync;
                resync = false;
                request(link -> link.command(refresh ? "pic s 1" : "pic s"), reply -> {});
            }
            ui.postDelayed(this, 2200);
        }
    };

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        layout = getPreferences(MODE_PRIVATE).getInt("layout", 0);
        connectionStatus = getString(R.string.disconnected);
        screen.eraseColor(Color.BLACK);
        render();
    }

    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }

    private LinearLayout column() {
        var result = new LinearLayout(this);
        result.setOrientation(LinearLayout.VERTICAL);
        return result;
    }

    private TextView text(LinearLayout parent, String content, int size) {
        var child = new TextView(this);
        child.setText(content);
        child.setTextSize(size);
        child.setPadding(0, dp(5), 0, dp(5));
        parent.addView(child);
        return child;
    }

    private void heading(LinearLayout parent, int label, int size) {
        var title = text(parent, getString(label), size);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        title.setAccessibilityHeading(true);
    }

    private Button button(LinearLayout parent, int label, Runnable action) {
        return button(parent, getString(label), action);
    }

    private Button button(LinearLayout parent, String label, Runnable action) {
        var child = new Button(this);
        child.setText(label);
        child.setMinHeight(dp(48));
        child.setOnClickListener(v -> action.run());
        parent.addView(child, parent.getOrientation() == LinearLayout.HORIZONTAL
                ? new LinearLayout.LayoutParams(0, -2, 1) : new LinearLayout.LayoutParams(-1, -2));
        return child;
    }

    private LinearLayout row(LinearLayout parent) {
        var row = new LinearLayout(this);
        parent.addView(row);
        return row;
    }

    private void render() {
        var scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        var root = column();
        root.setPadding(dp(16), dp(10), dp(16), dp(14));
        scroll.addView(root);
        scroll.setOnApplyWindowInsetsListener((v, insets) -> {
            var bars = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
            return insets;
        });
        radioButtons.clear();
        gpsView = radioView = null;
        copyPosition = null;
        image = null;
        heading(root, R.string.app_name, layout == 1 ? 32 : 26);
        statusView = text(root, connectionStatus, 16);
        statusView.setAccessibilityLiveRegion(TextView.ACCESSIBILITY_LIVE_REGION_POLITE);
        var links = row(root);
        button(links, R.string.connect_ble, this::requestBle);
        button(links, R.string.connect_usb, this::selectUsb);
        button(root, R.string.disconnect, () -> disconnect(R.string.disconnected));
        button(root, R.string.layout, this::chooseLayout);
        if (layout == 2) {
            var tabs = row(root);
            int[] labels = { R.string.radio_screen, R.string.gps, R.string.settings };
            for (int i = 0; i < labels.length; i++) {
                final int page = i;
                button(tabs, labels[i], () -> { servicePage = page; render(); }).setEnabled(i != servicePage);
            }
            switch (servicePage) { case 0 -> radioPanel(root); case 1 -> gpsPanel(root); default -> settingsPanel(root); }
        } else if (layout == 1) {
            gpsPanel(root);
            radioPanel(root);
            settingsPanel(root);
        } else {
            radioPanel(root);
            settingsPanel(root);
            gpsPanel(root);
        }
        button(root, R.string.about, this::about);
        setContentView(scroll);
        scroll.requestApplyInsets();
        controls();
    }

    private void chooseLayout() {
        new AlertDialog.Builder(this).setTitle(R.string.layout)
                .setSingleChoiceItems(new String[] { getString(R.string.dashboard), getString(R.string.field), getString(R.string.service) },
                        layout, (dialog, choice) -> {
                            layout = choice;
                            getPreferences(MODE_PRIVATE).edit().putInt("layout", choice).apply();
                            dialog.dismiss();
                            render();
                        }).setNegativeButton(android.R.string.cancel, null).show();
    }

    private void radioPanel(LinearLayout root) {
        heading(root, R.string.radio_screen, 20);
        image = new ImageView(this);
        image.setImageBitmap(screen);
        image.setContentDescription(getString(R.string.radio_screen));
        image.setBackgroundColor(Color.BLACK);
        root.addView(image, new LinearLayout.LayoutParams(-1, dp(layout == 1 ? 160 : 246)));
        radioView = text(root, radioStatus, 15);
        radioButtons.add(button(root, R.string.radio_state, this::readState));
        heading(root, R.string.radio_keys, 18);
        String[][] keys = {{"MENU", "UP", "DOWN", "EXIT"}, {"AB", "VM", "EQ", "LAMP"}, {"1", "2", "3"},
                {"4", "5", "6"}, {"7", "8", "9"}, {"*", "0", "#"}};
        for (String[] group : keys) {
            var controls = row(root);
            for (String key : group) {
                String label = switch (key) {
                    case "UP" -> "↑"; case "DOWN" -> "↓"; case "AB" -> "A/B"; case "VM" -> "V/M";
                    case "EQ" -> "="; default -> key;
                };
                var button = button(controls, label, () -> sendKey(key, 120));
                if (key.equals("UP")) button.setContentDescription(getString(R.string.increase));
                if (key.equals("DOWN")) button.setContentDescription(getString(R.string.decrease));
                button.setOnLongClickListener(v -> { sendKey(key, 1000); return true; });
                radioButtons.add(button);
            }
        }
    }

    private void gpsPanel(LinearLayout root) {
        heading(root, R.string.gps, layout == 1 ? 25 : 20);
        gpsView = text(root, gpsStatus, layout == 1 ? 19 : 15);
        gpsView.setAccessibilityLiveRegion(TextView.ACCESSIBILITY_LIVE_REGION_POLITE);
        button(root, R.string.locate, this::requestLocation);
        copyPosition = button(root, R.string.copy_gps, this::confirmPosition);
        radioButtons.add(button(root, R.string.aprs_packets, this::showAprs));
    }

    private void settingsPanel(LinearLayout root) {
        heading(root, R.string.settings, 20);
        radioButtons.add(button(root, R.string.read_settings, this::readSettings));
        radioButtons.add(button(root, R.string.read_fsk, this::readFsk));
    }

    private void controls() {
        boolean available = session != null && !busy;
        for (Button button : radioButtons) button.setEnabled(available);
        if (copyPosition != null) copyPosition.setEnabled(available && fresh(fix));
    }

    private void status(String message) { connectionStatus = message; statusView.setText(message); }
    private void gpsStatus(String message) { gpsStatus = message; if (gpsView != null) gpsView.setText(message); controls(); }
    private void notice(int message) { Toast.makeText(this, message, Toast.LENGTH_LONG).show(); }

    private boolean permission(String permission) { return checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED; }

    private void requestBle() {
        if (permission(Manifest.permission.BLUETOOTH_SCAN) && permission(Manifest.permission.BLUETOOTH_CONNECT)) scanBle();
        else requestPermissions(new String[] { Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT }, REQUEST_BLE);
    }

    private void scanBle() {
        var bluetooth = getSystemService(BluetoothManager.class);
        var adapter = bluetooth == null ? null : bluetooth.getAdapter();
        if (adapter == null || !adapter.isEnabled() || adapter.getBluetoothLeScanner() == null) { notice(R.string.bt_off); return; }
        stopScan();
        var scanner = adapter.getBluetoothLeScanner();
        var found = new LinkedHashMap<String, BluetoothDevice>();
        var scanStatus = statusView;
        scanStatus.setText(R.string.searching);
        var callback = new ScanCallback() {
            @Override public void onScanResult(int type, ScanResult result) {
                ui.post(() -> { if (scanning == this) found.put(result.getDevice().getAddress(), result.getDevice()); });
            }
            @Override public void onScanFailed(int code) { ui.post(() -> { if (scanning == this) { stopScan(); notice(R.string.no_ble); } }); }
        };
        scanning = callback;
        var filter = new ScanFilter.Builder().setServiceUuid(new ParcelUuid(BleRadio.SERVICE)).build();
        scanner.startScan(List.of(filter), new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), callback);
        ui.postDelayed(() -> {
            if (scanning != callback) return;
            stopScan();
            if (found.isEmpty()) { notice(R.string.no_ble); return; }
            var devices = List.copyOf(found.values());
            String[] labels = devices.stream().map(device -> device.getName() == null ? device.getAddress() : device.getName()).toArray(String[]::new);
            new AlertDialog.Builder(this).setTitle(R.string.select_ble).setItems(labels, (dialog, i) -> openBle(devices.get(i)))
                    .setNegativeButton(android.R.string.cancel, null).show();
        }, 6500);
    }

    private void stopScan() {
        if (scanning == null) return;
        try {
            var bluetooth = getSystemService(BluetoothManager.class);
            var scanner = bluetooth.getAdapter().getBluetoothLeScanner();
            if (scanner != null) scanner.stopScan(scanning);
        } catch (SecurityException ignored) { /* permission may have been revoked */ }
        scanning = null;
        statusView.setText(connectionStatus);
    }

    private void selectUsb() {
        var manager = getSystemService(UsbManager.class);
        List<UsbSerialPort> ports = new ArrayList<>();
        if (manager != null) for (var driver : UsbSerialProber.getDefaultProber().findAllDrivers(manager)) ports.addAll(driver.getPorts());
        if (ports.isEmpty()) { notice(R.string.no_usb); return; }
        String[] devices = ports.stream().map(port -> {
            UsbDevice device = port.getDriver().getDevice();
            return (device.getProductName() == null ? "USB" : device.getProductName()) + " · " + (port.getPortNumber() + 1);
        }).toArray(String[]::new);
        new AlertDialog.Builder(this).setTitle(R.string.select_usb).setItems(devices, (dialog, choice) -> {
            var port = ports.get(choice);
            var device = port.getDriver().getDevice();
            if (manager.hasPermission(device)) openUsb(port);
            else {
                waitingPort = port;
                var result = new Messenger(new Handler(Looper.getMainLooper(), message -> {
                    if (destroyed || waitingPort != port) return true;
                    waitingPort = null;
                    if (manager.hasPermission(device)) openUsb(port);
                    else status(getString(R.string.permission_denied));
                    return true;
                }));
                var intent = new Intent(this, UsbPermissionReceiver.class).putExtra(UsbPermissionReceiver.RESULT, result);
                manager.requestPermission(device, PendingIntent.getBroadcast(this, 0, intent,
                        PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE));
            }
        }).setNegativeButton(android.R.string.cancel, null).show();
    }

    private void openBle(BluetoothDevice device) {
        int token = beginConnect();
        worker.execute(() -> {
            RadioSession[] sink = new RadioSession[1];
            var link = new BleRadio(bytes -> sink[0].receive(bytes), () -> lost(token));
            sink[0] = new RadioSession(link, line -> receivePicture(token, line));
            finishConnect(token, sink[0], () -> link.open(getApplicationContext(), device));
        });
    }

    private void openUsb(UsbSerialPort port) {
        int token = beginConnect();
        worker.execute(() -> {
            var link = new UsbRadio(port);
            var sink = new RadioSession(link, line -> receivePicture(token, line));
            finishConnect(token, sink, () -> link.open(getSystemService(UsbManager.class), sink::receive, () -> lost(token)));
        });
    }

    private int beginConnect() {
        disconnect(R.string.connecting);
        return generation;
    }

    private interface OpenLink { void open() throws IOException; }
    private interface Request<T> { T run(RadioSession session) throws IOException; }

    private void finishConnect(int token, RadioSession newSession, OpenLink open) {
        try {
            open.open();
            String version = newSession.command("ping").stream().filter(line -> line.startsWith("pong "))
                    .findFirst().orElseThrow(() -> new IOException("Radio identification missing")).substring(5);
            newSession.command("pic s 1");
            ui.post(() -> {
                if (token != generation || destroyed) { newSession.close(); return; }
                session = newSession;
                status(getString(R.string.connected, version));
                controls();
                readState();
            });
        } catch (IOException | SecurityException ex) {
            newSession.close();
            lost(token);
        }
    }

    private void receivePicture(int token, String line) {
        ui.post(() -> {
            if (token != generation || destroyed || line.length() < 2) return;
            int seq = Character.digit(line.charAt(0), 16);
            if (seq < 0) return;
            if (pictureSequence >= 0 && seq != ((pictureSequence + 1) & 15)) resync = true;
            pictureSequence = seq;
            if (!picture.apply(line.substring(1)) || drawQueued) return;
            drawQueued = true;
            ui.postDelayed(() -> {
                drawQueued = false;
                picture.draw(pixels);
                screen.setPixels(pixels, 0, 128, 0, 0, 128, 128);
                if (image != null) image.invalidate();
            }, 45);
        });
    }

    private void lost(int token) { ui.post(() -> { if (token == generation && !destroyed) disconnect(R.string.link_error); }); }

    private void disconnect(int message) {
        generation++;
        stopScan();
        if (aprsDialog != null) aprsDialog.dismiss();
        waitingPort = null;
        var old = session;
        session = null;
        if (old != null) worker.execute(old::close);
        busy = false;
        radioStatus = "";
        if (radioView != null) radioView.setText(radioStatus);
        picture = new RadioPicture();
        pictureSequence = -1;
        resync = false;
        screen.eraseColor(Color.BLACK);
        if (image != null) image.invalidate();
        status(getString(message));
        controls();
    }

    private <T> void request(Request<T> request, Consumer<T> success) {
        var link = session;
        if (link == null || busy) return;
        int token = generation;
        busy = true;
        controls();
        worker.execute(() -> {
            try {
                T result = request.run(link);
                ui.post(() -> { if (token == generation && !destroyed) { busy = false; controls(); success.accept(result); } });
            } catch (RadioSession.Refusal ex) {
                ui.post(() -> { if (token == generation && !destroyed) { busy = false; controls(); refusal(ex.getMessage()); } });
            } catch (IOException | SecurityException ex) { lost(token); }
        });
    }

    private void refusal(String reason) {
        if (reason.equals("tnc-unsupported") && aprsDialog != null) aprsDialog.dismiss();
        int known = switch (reason) {
            case "gps-unsupported" -> R.string.gps_unsupported;
            case "fsk-unsupported" -> R.string.fsk_unsupported;
            case "tnc-unsupported" -> R.string.tnc_unsupported;
            case "an app is open" -> R.string.aprs_app_open;
            case "set the call sign first" -> R.string.aprs_callsign;
            case "the radio is scanning" -> R.string.radio_scanning;
            case "the radio is transmitting" -> R.string.radio_tx;
            default -> 0;
        };
        if (known == 0) Toast.makeText(this, getString(R.string.radio_refused, reason), Toast.LENGTH_LONG).show();
        else notice(known);
    }

    private void readState() {
        request(link -> link.command("state"), reply -> {
            radioStatus = String.join("\n", reply);
            if (radioView != null) radioView.setText(radioStatus);
        });
    }

    private void readFsk() {
        request(link -> {
            try {
                for (String line : link.command("fsk")) {
                    FskStats stats = FskStats.parse(line);
                    if (stats != null) return stats;
                }
            } catch (RadioSession.Refusal ex) {
                throw new RadioSession.Refusal("fsk-unsupported");
            }
            throw new RadioSession.Refusal("fsk-unsupported");
        }, stats -> new AlertDialog.Builder(this).setTitle(R.string.read_fsk).setMessage(getString(R.string.fsk_values,
                        stats.chip(), getString(stats.active() ? R.string.fsk_active : R.string.fsk_inactive),
                        stats.mode() + 1, stats.syncs(), stats.words(), stats.frames(), stats.bad()))
                .setPositiveButton(android.R.string.ok, null).show());
    }

    private void showAprs() {
        aprsSequence = 0;
        aprsDialog = new AlertDialog.Builder(this).setTitle(R.string.aprs_packets).setMessage(R.string.aprs_waiting)
                .setPositiveButton(android.R.string.ok, null).create();
        aprsDialog.setOnDismissListener(dialog -> {
            ui.removeCallbacks(aprsTick);
            aprsDialog = null;
            aprsPackets.clear();
        });
        aprsDialog.show();
        ui.post(aprsTick);
    }

    private void sendKey(String key, int duration) { request(link -> link.command("key " + key + " " + duration), rows -> {}); }

    private void readSettings() {
        request(RadioSettings::read, rows -> {
            if (rows.isEmpty()) { notice(R.string.no_settings); return; }
            var labels = rows.stream().map(row -> row.name() + " · " + row.value()).toArray(String[]::new);
            new AlertDialog.Builder(this).setTitle(R.string.settings).setItems(labels, (dialog, i) -> edit(rows.get(i)))
                    .setNegativeButton(android.R.string.cancel, null).show();
        });
    }

    private void edit(RadioSettings.Row row) {
        var dialog = new AlertDialog.Builder(this).setTitle(row.name()).setNegativeButton(android.R.string.cancel, null);
        switch (row.kind()) {
            case "list" -> request(link -> RadioSettings.options(link, row), values -> dialog.setSingleChoiceItems(
                    values.toArray(new String[0]), row.max(), (d, choice) -> { d.dismiss(); write(row, Integer.toString(choice)); }).show());
            case "step" -> dialog.setItems(new String[] { getString(R.string.previous_value), getString(R.string.next_value) },
                    (d, choice) -> write(row, choice == 0 ? "-" : "+")).show();
            default -> {
                var input = new EditText(this);
                input.setSingleLine(true);
                input.setText(row.kind().equals("text") ? row.value() : row.value().split(" ", 2)[0]);
                input.setContentDescription(row.name());
                dialog.setView(input).setPositiveButton(R.string.save, (d, which) -> write(row, input.getText().toString())).show();
            }
        }
    }

    private void write(RadioSettings.Row row, String value) {
        if (value.length() > 100 || value.chars().anyMatch(c -> c < 32 || c > 126)) { notice(R.string.bad_setting); return; }
        request(link -> link.command("set put " + row.id() + " " + value), reply -> notice(R.string.saved));
    }

    private void requestLocation() {
        if (permission(Manifest.permission.ACCESS_FINE_LOCATION)) locate();
        else requestPermissions(new String[] { Manifest.permission.ACCESS_COARSE_LOCATION, Manifest.permission.ACCESS_FINE_LOCATION }, REQUEST_GPS);
    }

    private void locate() {
        var manager = getSystemService(LocationManager.class);
        if (manager == null || !manager.isProviderEnabled(LocationManager.GPS_PROVIDER)) { notice(R.string.disabled_gps); return; }
        if (gpsRequest != null) gpsRequest.cancel();
        var signal = new CancellationSignal();
        gpsRequest = signal;
        fix = null;
        gpsStatus(getString(R.string.finding_gps));
        manager.getCurrentLocation(LocationManager.GPS_PROVIDER, signal, getMainExecutor(), location -> {
            if (gpsRequest != signal || destroyed) return;
            gpsRequest = null;
            if (!fresh(location)) { gpsStatus(getString(R.string.no_fix)); return; }
            fix = location;
            gpsStatus(getString(R.string.fix_value, fix.getLatitude(), fix.getLongitude(), fix.getAccuracy()));
            ui.postDelayed(this::controls, 120_000L - ageMs(fix));
        });
        ui.postDelayed(() -> {
            if (gpsRequest != signal) return;
            gpsRequest = null;
            signal.cancel();
            gpsStatus(getString(R.string.no_fix));
        }, 25_000);
    }

    private static boolean fresh(Location position) {
        return position != null && position.hasAccuracy() && position.getAccuracy() <= 150
                && ageMs(position) >= 0 && ageMs(position) < 120_000L;
    }

    private static long ageMs(Location position) {
        return (android.os.SystemClock.elapsedRealtimeNanos() - position.getElapsedRealtimeNanos()) / 1_000_000L;
    }

    private void confirmPosition() {
        Location position = fix;
        if (!fresh(position)) { notice(R.string.gps_expired); return; }
        int token = generation;
        double latitude = position.getLatitude(), longitude = position.getLongitude();
        new AlertDialog.Builder(this).setTitle(R.string.gps).setMessage(getString(R.string.confirm_gps,
                        getString(R.string.fix_value, latitude, longitude, position.getAccuracy())))
                .setNegativeButton(android.R.string.cancel, null).setPositiveButton(R.string.save, (dialog, choice) -> {
                    if (token != generation || !fresh(position)) { notice(R.string.gps_expired); return; }
                    request(link -> RadioSettings.writePosition(link, latitude, longitude), value -> gpsStatus(getString(R.string.gps_saved, value)));
                }).show();
    }

    @Override public void onRequestPermissionsResult(int code, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(code, permissions, results);
        if (code == REQUEST_BLE) {
            if (permission(Manifest.permission.BLUETOOTH_SCAN) && permission(Manifest.permission.BLUETOOTH_CONNECT)) scanBle();
            else notice(R.string.permission_denied);
        } else if (code == REQUEST_GPS) {
            if (permission(Manifest.permission.ACCESS_FINE_LOCATION)) locate();
            else notice(R.string.precise_permission);
        }
    }

    private void about() {
        String licence;
        try (var text = new Scanner(getResources().openRawResource(R.raw.usb_serial_license), StandardCharsets.UTF_8.name())) {
            text.useDelimiter("\\A");
            licence = text.next();
        }
        new AlertDialog.Builder(this).setTitle(R.string.about).setMessage(getString(R.string.privacy) + "\n\n" + getString(R.string.credit)
                        + "\n\nUSB Serial for Android\n\n" + licence)
                .setNeutralButton(R.string.upstream, (d, c) -> openUrl("https://github.com/MegaTheLEGEND/Open-UV5R-Mini"))
                .setPositiveButton(R.string.support, (d, c) -> openUrl("https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/issues"))
                .setNegativeButton(android.R.string.ok, null).show();
    }

    private void openUrl(String address) { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(address))); }

    @Override public void onStart() {
        super.onStart();
        ui.post(pictureTick);
    }

    @Override public void onStop() {
        super.onStop();
        ui.removeCallbacks(pictureTick);
        if (aprsDialog != null) aprsDialog.dismiss();
        stopScan();
        if (gpsRequest != null) { gpsRequest.cancel(); gpsRequest = null; gpsStatus(""); }
    }

    @Override public void onDestroy() {
        destroyed = true;
        disconnect(R.string.disconnected);
        ui.removeCallbacksAndMessages(null);
        worker.shutdown();
        super.onDestroy();
    }
}
