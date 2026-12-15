package pl.kosonowski.sq3a.radio;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.AlertDialog;
import android.app.Dialog;
import android.app.PendingIntent;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanFilter;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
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
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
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
    private RadioSession session, opening;
    private RadioLabels radioLabels;
    private UsbSerialPort waitingPort;
    private ScanCallback scanning;
    private CancellationSignal gpsRequest;
    private Location fix;
    private String connectionStatus, radioStatus = "", gpsStatus = "";
    private boolean busy, destroyed, drawQueued, resync, mirrorAvailable, picturePending;
    private boolean pictureReady, picturePolling, pictureText;
    private int pictureAttempts;
    private Dialog programmerDialog;
    private Programmer programmer;
    private boolean sessionBle;
    private AndroidUpdates updates;
    private boolean connectionError;
    private int generation, layout, servicePage, pictureSequence = -1;
    private TextView statusView, radioView, gpsView, screenHint;
    private ImageView image;
    private Button copyPosition, bleButton, usbButton, disconnectButton, bleHelpButton;
    private ProgressBar connectingProgress;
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
            refreshPicture();
            ui.postDelayed(this, picturePolling && !pictureReady ? 450 : 1800);
        }
    };

    private void refreshPicture() {
        var link = session;
        if (link == null || busy || picturePending || !mirrorAvailable || image == null || programmer != null) return;
        int token = generation;
        boolean refresh = resync;
        boolean wasPolling = picturePolling;
        boolean poll = wasPolling || (!pictureReady && pictureAttempts >= 2);
        boolean textOnly = pictureText;
        resync = false;
        picturePending = true;
        worker.execute(() -> {
            try {
                List<String> rows;
                boolean pull = poll, text = textOnly;
                if (text) rows = link.command("screen");
                else {
                    rows = List.of();
                    if (!pull) {
                        try { rows = link.command(refresh ? "pic s 1" : "pic s"); }
                        catch (RadioSession.Refusal ignored) { /* try polling on older firmware */ }
                        pull = rows.stream().noneMatch(row -> row.equals("stream") || row.equals("stream 1"));
                    }
                    if (pull) {
                        try { rows = link.command(!wasPolling || refresh ? "pic 1" : "pic"); }
                        catch (RadioSession.Refusal ex) { text = true; rows = link.command("screen"); }
                    }
                }
                boolean usePolling = pull;
                boolean useText = text;
                var tiles = rows;
                ui.post(() -> {
                    if (token != generation || destroyed) return;
                    picturePending = false;
                    picturePolling = usePolling;
                    pictureText = useText;
                    pictureAttempts++;
                    if (useText) drawTextScreen(tiles);
                    else if (usePolling) for (String line : tiles) applyPicture(token, line);
                });
            } catch (RadioSession.Refusal ex) {
                ui.post(() -> {
                    if (token != generation || destroyed) return;
                    picturePending = false;
                    mirrorAvailable = false;
                    controls();
                });
            } catch (IOException | SecurityException ex) {
                lost(token);
            }
        });
    }

    private void drawTextScreen(List<String> rows) {
        var canvas = new Canvas(screen);
        var paint = new Paint();
        paint.setColor(Color.WHITE);
        paint.setTextSize(9);
        paint.setTypeface(Typeface.MONOSPACE);
        screen.eraseColor(Color.BLACK);
        for (String row : rows) {
            if (row.length() < 4 || row.charAt(2) != '|' || !row.endsWith("|")) continue;
            try { canvas.drawText(row.substring(3, row.length() - 1), 0, Integer.parseInt(row.substring(0, 2), 16) + 8, paint); }
            catch (NumberFormatException ignored) { /* response metadata */ }
        }
        pictureReady = !rows.isEmpty();
        controls();
        if (image != null) image.invalidate();
    }

    @Override protected void attachBaseContext(Context base) { super.attachBaseContext(AppLanguage.attach(base)); }

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        AppLanguage.initialize(this);
        updates = new AndroidUpdates(this);
        layout = getPreferences(MODE_PRIVATE).getInt("layout", 0);
        connectionStatus = getString(R.string.disconnected);
        screen.eraseColor(Color.BLACK);
        render();
        updates.check(false);
    }

    private RadioLabels radioLabels() {
        if (radioLabels == null) radioLabels = new RadioLabels(this);
        return radioLabels;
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
        child.setTextColor(getColor(R.color.text_main));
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

    private LinearLayout panel(LinearLayout parent) {
        var card = column();
        var shape = new GradientDrawable();
        shape.setColor(getColor(R.color.panel_bg));
        shape.setCornerRadius(dp(18));
        shape.setStroke(dp(1), getColor(R.color.panel_border));
        card.setBackground(shape);
        card.setPadding(dp(14), dp(12), dp(14), dp(12));
        var placement = new LinearLayout.LayoutParams(-1, -2);
        placement.topMargin = dp(12);
        parent.addView(card, placement);
        return card;
    }

    private void primary(Button button) {
        var shape = new GradientDrawable();
        shape.setColor(new ColorStateList(new int[][] {{-android.R.attr.state_enabled}, {}},
                new int[] {getColor(R.color.panel_border), getColor(R.color.action_bg)}));
        shape.setCornerRadius(dp(12));
        button.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33000000), shape, null));
        button.setTextColor(new ColorStateList(new int[][] {{-android.R.attr.state_enabled}, {}},
                new int[] {getColor(R.color.text_muted), getColor(R.color.action_fg)}));
        button.setAllCaps(false);
    }

    private LinearLayout row(LinearLayout parent) {
        var row = new LinearLayout(this);
        parent.addView(row);
        return row;
    }

    private void render() {
        var scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(getColor(R.color.page_bg));
        var root = column();
        root.setPadding(dp(16), dp(10), dp(16), dp(14));
        scroll.addView(root);
        scroll.setOnApplyWindowInsetsListener((v, insets) -> {
            var bars = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
            return insets;
        });
        radioButtons.clear();
        gpsView = radioView = screenHint = null;
        copyPosition = null;
        image = null;
        heading(root, R.string.app_name, 30);
        var preferences = row(root);
        button(preferences, R.string.language, this::chooseLanguage);
        button(preferences, R.string.layout, this::chooseLayout);
        var connection = panel(root);
        heading(connection, R.string.radio_connection, 19);
        var progressRow = row(connection);
        progressRow.setGravity(Gravity.CENTER_VERTICAL);
        connectingProgress = new ProgressBar(this);
        var progressSize = new LinearLayout.LayoutParams(dp(22), dp(22));
        progressSize.setMarginEnd(dp(10));
        progressRow.addView(connectingProgress, progressSize);
        statusView = text(progressRow, connectionStatus, 16);
        statusView.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1));
        statusView.setAccessibilityLiveRegion(TextView.ACCESSIBILITY_LIVE_REGION_POLITE);
        bleButton = button(connection, R.string.connect_ble, this::requestBle);
        primary(bleButton);
        usbButton = button(connection, R.string.connect_usb, this::selectUsb);
        disconnectButton = button(connection, R.string.disconnect, () -> disconnect(R.string.disconnected));
        bleHelpButton = button(connection, R.string.ble_help, this::showBleHelp);
        radioButtons.add(button(connection, R.string.open_programmer, this::openProgrammer));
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
        button(root, R.string.apk_check, () -> updates.check(true));
        setContentView(scroll);
        scroll.requestApplyInsets();
        controls();
    }

    private void chooseLanguage() {
        String[] codes = {AppLanguage.POLISH, AppLanguage.ENGLISH, AppLanguage.SYSTEM};
        String[] titles = {"Polski", "English", getString(R.string.language_system)};
        int selected = List.of(codes).indexOf(AppLanguage.selected(this));
        new AlertDialog.Builder(this).setTitle(R.string.language).setSingleChoiceItems(titles, selected, (dialog, choice) -> {
            dialog.dismiss();
            AppLanguage.select(this, codes[choice]);
        }).setNegativeButton(android.R.string.cancel, null).show();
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
        root = panel(root);
        heading(root, R.string.radio_screen, 20);
        screenHint = text(root, getString(R.string.radio_screen_waiting), 15);
        screenHint.setTextColor(getColor(R.color.text_muted));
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
                    case "EQ" -> "="; case "EXIT" -> getString(R.string.radio_exit);
                    case "LAMP" -> getString(R.string.radio_lamp); case "#" -> "# / F"; default -> key;
                };
                var button = button(controls, label, () -> sendKey(key, 120));
                if (key.equals("UP")) button.setContentDescription(getString(R.string.increase));
                if (key.equals("DOWN")) button.setContentDescription(getString(R.string.decrease));
                if (key.equals("#")) button.setContentDescription(getString(R.string.scan_key_description));
                button.setOnLongClickListener(v -> { sendKey(key, 1000); return true; });
                radioButtons.add(button);
            }
        }
        text(root, getString(R.string.scan_key_help), 14).setTextColor(getColor(R.color.text_muted));
    }

    private void gpsPanel(LinearLayout root) {
        root = panel(root);
        heading(root, R.string.gps, layout == 1 ? 25 : 20);
        gpsView = text(root, gpsStatus, layout == 1 ? 19 : 15);
        gpsView.setAccessibilityLiveRegion(TextView.ACCESSIBILITY_LIVE_REGION_POLITE);
        button(root, R.string.locate, this::requestLocation);
        copyPosition = button(root, R.string.copy_gps, this::confirmPosition);
        radioButtons.add(button(root, R.string.aprs_packets, this::showAprs));
    }

    private void settingsPanel(LinearLayout root) {
        root = panel(root);
        heading(root, R.string.settings, 20);
        radioButtons.add(button(root, R.string.read_settings, this::readSettings));
        radioButtons.add(button(root, R.string.read_fsk, this::readFsk));
    }

    private void controls() {
        boolean available = session != null && !busy;
        for (Button button : radioButtons) button.setEnabled(available);
        if (copyPosition != null) copyPosition.setEnabled(available && fresh(fix));
        boolean connecting = opening != null || scanning != null;
        connectingProgress.setVisibility(connecting ? View.VISIBLE : View.GONE);
        bleButton.setVisibility(session == null ? View.VISIBLE : View.GONE);
        usbButton.setVisibility(session == null ? View.VISIBLE : View.GONE);
        bleButton.setEnabled(!connecting);
        usbButton.setEnabled(!connecting);
        disconnectButton.setVisibility(session != null || connecting ? View.VISIBLE : View.GONE);
        disconnectButton.setText(connecting ? R.string.cancel_connection : R.string.disconnect);
        bleHelpButton.setVisibility(session == null && !connecting ? View.VISIBLE : View.GONE);
        if (image != null) image.setVisibility(session != null && pictureReady ? View.VISIBLE : View.GONE);
        if (screenHint != null) {
            screenHint.setVisibility(session == null || !pictureReady ? View.VISIBLE : View.GONE);
            screenHint.setText(session == null ? R.string.radio_screen_waiting
                    : mirrorAvailable ? R.string.radio_screen_loading : R.string.radio_screen_unavailable);
        }
        statusView.setTextColor(getColor(connectionError ? R.color.error_text : R.color.text_main));
    }

    private void status(String message) {
        connectionError = false;
        connectionStatus = message;
        statusView.setText(message);
        controls();
    }

    private void errorStatus(String message) {
        status(message);
        connectionError = true;
        controls();
    }
    private void gpsStatus(String message) { gpsStatus = message; if (gpsView != null) gpsView.setText(message); controls(); }
    private void notice(int message) { Toast.makeText(this, message, Toast.LENGTH_LONG).show(); }

    private boolean permission(String permission) { return checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED; }

    private void requestBle() {
        if (permission(Manifest.permission.BLUETOOTH_SCAN) && permission(Manifest.permission.BLUETOOTH_CONNECT)) scanBle();
        else requestPermissions(new String[] { Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT }, REQUEST_BLE);
    }

    private record BleCandidate(BluetoothDevice device, String advertisedName) {}

    private void scanBle() {
        var bluetooth = getSystemService(BluetoothManager.class);
        var adapter = bluetooth == null ? null : bluetooth.getAdapter();
        if (adapter == null || !adapter.isEnabled() || adapter.getBluetoothLeScanner() == null) {
            errorStatus(getString(R.string.bt_off));
            return;
        }
        stopScan();
        var scanner = adapter.getBluetoothLeScanner();
        var found = new LinkedHashMap<String, BleCandidate>();
        String remembered = getPreferences(MODE_PRIVATE).getString("last_ble", "");
        for (BluetoothDevice device : adapter.getBondedDevices()) {
            if (remembered.equals(device.getAddress())) found.put(remembered, new BleCandidate(device, null));
        }
        var callback = new ScanCallback() {
            @Override public void onScanResult(int type, ScanResult result) {
                if (!result.isConnectable()) return;
                ui.post(() -> {
                    if (scanning != this) return;
                    var device = result.getDevice();
                    var advertised = result.getScanRecord() == null ? null : result.getScanRecord().getDeviceName();
                    found.compute(device.getAddress(), (address, previous) -> {
                        String name = previous == null ? null : previous.advertisedName();
                        if (advertised != null && (name == null || advertised.length() >= name.length())) name = advertised;
                        return new BleCandidate(device, name);
                    });
                });
            }
            @Override public void onScanFailed(int code) {
                ui.post(() -> {
                    if (scanning != this) return;
                    stopScan();
                    if (found.isEmpty()) errorStatus(getString(R.string.ble_scan_failed, code));
                    else showBleDevices(found);
                });
            }
        };
        scanning = callback;
        status(getString(R.string.searching));
        var filter = new ScanFilter.Builder().setServiceUuid(new ParcelUuid(BleRadio.SERVICE)).build();
        try {
            scanner.startScan(List.of(filter), new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), callback);
        } catch (IllegalStateException | SecurityException ex) {
            stopScan();
            errorStatus(getString(R.string.bt_off));
            return;
        }
        ui.postDelayed(() -> {
            if (scanning != callback) return;
            stopScan();
            showBleDevices(found);
        }, 6500);
    }

    private void showBleDevices(LinkedHashMap<String, BleCandidate> found) {
        var devices = new ArrayList<>(found.values());
        if (devices.isEmpty()) { errorStatus(getString(R.string.no_ble)); return; }
        status(getString(R.string.select_ble));
        String[] labels = devices.stream().map(candidate -> {
            var device = candidate.device();
            String name = candidate.advertisedName() == null ? device.getName() : candidate.advertisedName();
            return (name == null || name.isEmpty() ? getString(R.string.unnamed_radio) : name) + " · "
                    + getString(device.getBondState() == BluetoothDevice.BOND_BONDED ? R.string.ble_paired : R.string.ble_pair_needed);
        }).toArray(String[]::new);
        var chooser = new AlertDialog.Builder(this).setTitle(R.string.select_ble)
                .setNegativeButton(android.R.string.cancel, (dialog, i) -> status(getString(R.string.disconnected)))
                .setOnCancelListener(dialog -> status(getString(R.string.disconnected)));
        if (devices.size() == 1) {
            var device = devices.get(0).device();
            boolean pair = device.getBondState() == BluetoothDevice.BOND_NONE;
            chooser.setMessage(pair ? labels[0] + "\n\n" + getString(R.string.ble_pair_prompt) : labels[0])
                    .setPositiveButton(pair ? R.string.ble_pair_action : R.string.connect_action, (dialog, i) -> openBle(device, pair)).show();
            return;
        }
        int[] selected = {0};
        var dialog = chooser.setSingleChoiceItems(labels, 0, (d, i) -> {
            selected[0] = i;
            ((AlertDialog)d).getButton(AlertDialog.BUTTON_POSITIVE).setText(pairAction(devices.get(i).device()));
        }).setPositiveButton(pairAction(devices.get(0).device()), (d, i) -> {
            var device = devices.get(selected[0]).device();
            openBle(device, device.getBondState() == BluetoothDevice.BOND_NONE);
        }).create();
        dialog.show();
    }

    private int pairAction(BluetoothDevice device) {
        return device.getBondState() == BluetoothDevice.BOND_NONE ? R.string.ble_pair_action : R.string.connect_action;
    }

    private void showBleHelp() {
        new AlertDialog.Builder(this).setTitle(R.string.ble_help).setMessage(R.string.ble_help_text)
                .setNeutralButton(R.string.ble_phone_settings, (dialog, i) -> startActivity(new Intent(Settings.ACTION_BLUETOOTH_SETTINGS)))
                .setPositiveButton(android.R.string.ok, null).show();
    }

    private void stopScan() {
        if (scanning == null) return;
        try {
            var bluetooth = getSystemService(BluetoothManager.class);
            var scanner = bluetooth.getAdapter().getBluetoothLeScanner();
            if (scanner != null) scanner.stopScan(scanning);
        } catch (SecurityException ignored) { /* permission may have been revoked */ }
        scanning = null;
        status(getString(R.string.disconnected));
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

    private void openBle(BluetoothDevice device, boolean pair) {
        int token = beginConnect();
        RadioSession[] sink = new RadioSession[1];
        var link = new BleRadio(bytes -> sink[0].receive(bytes), error -> ui.post(() -> {
            if (token == generation && !destroyed && session == sink[0]) connectionFailed(token, true, error);
        }));
        sink[0] = new RadioSession(link, line -> receivePicture(token, line));
        opening = sink[0];
        controls();
        worker.execute(() -> finishConnect(token, sink[0], () -> link.open(getApplicationContext(), device, pair, stage -> {
            ui.post(() -> {
                if (token != generation || destroyed) return;
                status(getString(switch (stage) {
                    case PAIRING -> R.string.ble_wait_pin;
                    case SERVICES -> R.string.ble_services;
                    case NOTIFICATIONS -> R.string.ble_channel;
                    default -> R.string.connecting;
                }));
            });
        }), device));
    }

    private void openUsb(UsbSerialPort port) {
        int token = beginConnect();
        var link = new UsbRadio(port);
        var sink = new RadioSession(link, line -> receivePicture(token, line));
        opening = sink;
        controls();
        worker.execute(() -> finishConnect(token, sink, () -> link.open(getSystemService(UsbManager.class), sink::receive, () -> lost(token)), null));
    }

    private int beginConnect() {
        disconnect(R.string.connecting);
        return generation;
    }

    private interface OpenLink { void open() throws IOException; }
    private interface Request<T> { T run(RadioSession session) throws IOException; }

    private void finishConnect(int token, RadioSession newSession, OpenLink open, BluetoothDevice device) {
        try {
            open.open();
            String version = newSession.command("ping").stream().filter(line -> line.startsWith("pong "))
                    .findFirst().orElseThrow(() -> new IOException("Radio identification missing")).substring(5);
            ui.post(() -> {
                if (token != generation || destroyed) { newSession.close(); return; }
                session = newSession;
                opening = null;
                sessionBle = device != null;
                mirrorAvailable = true;
                resync = true;
                if (device != null) getPreferences(MODE_PRIVATE).edit().putString("last_ble", device.getAddress()).apply();
                status(getString(R.string.connected, version));
                refreshPicture();
                updates.checkFirmware(version, update -> {
                    if (token != generation || programmer != null || destroyed || !hasWindowFocus()) return;
                    new AlertDialog.Builder(this).setTitle(R.string.radio_update_title)
                            .setMessage(getString(R.string.radio_update_versions, update.current(), update.newer()))
                            .setNegativeButton(android.R.string.cancel, null)
                            .setPositiveButton(R.string.radio_review_update, (d, i) -> openProgrammer(true)).show();
                });
            });
        } catch (IOException | SecurityException ex) {
            newSession.close();
            ui.post(() -> connectionFailed(token, device != null, ex));
        }
    }

    private void connectionFailed(int token, boolean bluetooth, Throwable error) {
        if (token != generation || destroyed) return;
        disconnect(R.string.disconnected);
        if (!bluetooth) { errorStatus(getString(R.string.link_error)); return; }
        if (error instanceof SecurityException) { errorStatus(getString(R.string.permission_denied)); return; }
        BleRadio.Failure failure = BleRadio.Failure.find(error);
        if (failure == null) { errorStatus(getString(R.string.ble_no_radio_reply)); return; }
        int detail = switch (failure.stage) {
            case PAIRING -> failure.code == BleRadio.TIMEOUT ? R.string.ble_pair_timeout : R.string.ble_pair_refused;
            case SERVICES -> failure.code == BleRadio.SERVICE_MISSING ? R.string.ble_service_missing : R.string.ble_services_failed;
            case NOTIFICATIONS, WRITE -> BleHandshake.securityStatus(failure.code) ? R.string.ble_security_failed : R.string.ble_channel_failed;
            case LINK -> R.string.ble_link_failed;
        };
        errorStatus(failure.code < 0 ? getString(detail) : getString(R.string.ble_error_code, getString(detail), failure.code));
    }

    private void receivePicture(int token, String line) {
        ui.post(() -> {
            if (token != generation || destroyed || line.length() < 2) return;
            int seq = Character.digit(line.charAt(0), 16);
            if (seq < 0) return;
            if (pictureSequence >= 0 && seq != ((pictureSequence + 1) & 15)) resync = true;
            pictureSequence = seq;
            applyPicture(token, line.substring(1));
        });
    }

    private void applyPicture(int token, String line) {
        if (programmer != null || !picture.apply(line)) return;
        if (drawQueued) return;
        drawQueued = true;
        ui.postDelayed(() -> {
            if (token != generation || destroyed) return;
            drawQueued = false;
            picture.draw(pixels);
            screen.setPixels(pixels, 0, 128, 0, 0, 128, 128);
            if (!pictureReady && java.util.Arrays.stream(pixels).anyMatch(pixel -> pixel != Color.BLACK)) {
                pictureReady = true;
                controls();
            }
            if (image != null) image.invalidate();
        }, 45);
    }

    private void lost(int token) { ui.post(() -> { if (token == generation && !destroyed) disconnect(R.string.link_error); }); }

    private void disconnect(int message) {
        generation++;
        if (programmerDialog != null) {
            programmerDialog.setOnDismissListener(null);
            programmerDialog.dismiss();
            programmerDialog = null;
        }
        if (programmer != null) {
            programmer.close();
            programmer = null;
        }
        stopScan();
        if (aprsDialog != null) aprsDialog.dismiss();
        waitingPort = null;
        var old = session;
        var pending = opening;
        session = null;
        opening = null;
        if (pending != null) pending.close();
        if (old != null) worker.execute(old::close);
        busy = false;
        radioStatus = "";
        if (radioView != null) radioView.setText(radioStatus);
        picture = new RadioPicture();
        pictureSequence = -1;
        resync = false;
        mirrorAvailable = false;
        picturePending = drawQueued = pictureReady = picturePolling = pictureText = false;
        pictureAttempts = 0;
        screen.eraseColor(Color.BLACK);
        if (image != null) image.invalidate();
        status(getString(message));
        controls();
    }

    private void openProgrammer() { openProgrammer(false); }

    private void openProgrammer(boolean review) {
        request(link -> {
            try { link.command("pic 0"); } catch (RadioSession.Refusal ignored) { /* older radio */ }
            return link;
        }, link -> {
            String locale = getResources().getConfiguration().getLocales().get(0).getLanguage();
            var workspace = new Programmer(this, link, worker, sessionBle, "pl".equals(locale) ? "pl" : "en",
                    () -> disconnect(R.string.disconnected));
            if (!link.lend(workspace::bytes)) {
                workspace.close();
                notice(R.string.link_error);
                return;
            }
            programmer = workspace;
            int mode = getResources().getConfiguration().uiMode & android.content.res.Configuration.UI_MODE_NIGHT_MASK;
            var dialog = new Dialog(this, mode == android.content.res.Configuration.UI_MODE_NIGHT_YES
                    ? android.R.style.Theme_Material_NoActionBar : android.R.style.Theme_Material_Light_NoActionBar);
            programmerDialog = dialog;
            var root = column();
            root.setBackgroundColor(getColor(R.color.page_bg));
            button(root, R.string.close_programmer, dialog::dismiss);
            root.addView(workspace.view(), new LinearLayout.LayoutParams(-1, 0, 1));
            dialog.setContentView(root);
            dialog.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            dialog.setOnDismissListener(ignored -> {
                if (programmer != workspace) return;
                programmerDialog = null;
                workspace.close();
                worker.execute(() -> {
                    link.release();
                    ui.post(() -> {
                        if (programmer == workspace) programmer = null;
                        if (session != link || destroyed) return;
                        resync = true;
                        pictureAttempts = 0;
                        picturePolling = pictureText = false;
                        refreshPicture();
                    });
                });
            });
            dialog.show();
            dialog.getWindow().setLayout(-1, -1);
            workspace.start(review);
        });
    }

    @Override protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (programmer != null) programmer.activityResult(requestCode, resultCode, data);
    }

    private <T> void request(Request<T> request, Consumer<T> success) {
        var link = session;
        if (link == null || busy || programmer != null) return;
        int token = generation;
        busy = true;
        controls();
        worker.execute(() -> {
            try {
                T result = request.run(link);
                ui.post(() -> { if (token == generation && !destroyed) { busy = false; controls(); success.accept(result); } });
            } catch (RadioSession.Refusal ex) {
                ui.post(() -> { if (token == generation && !destroyed) { busy = false; controls(); refusal(ex.getMessage()); } });
            } catch (IOException | SecurityException ex) {
                if (BleRadio.Failure.find(ex) != null) ui.post(() -> connectionFailed(token, true, ex));
                else lost(token);
            }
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
        if (known == 0) Toast.makeText(this, radioLabels().refusal(reason, this), Toast.LENGTH_LONG).show();
        else notice(known);
    }

    private void readState() {
        request(link -> link.command("state"), reply -> {
            RadioState state = reply.isEmpty() ? null : RadioState.parse(reply.get(0));
            if (state == null) radioStatus = String.join("\n", reply);
            else {
                String frequency = state.frequency(getResources().getConfiguration().getLocales().get(0));
                radioStatus = getString(R.string.radio_state_value, frequency,
                        getString(state.transmitting() ? R.string.radio_tx_mode : R.string.radio_rx_mode), state.rssi());
            }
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
            var labels = rows.stream().map(radioLabels()::display).toArray(String[]::new);
            new AlertDialog.Builder(this).setTitle(R.string.settings).setItems(labels, (dialog, i) -> edit(rows.get(i)))
                    .setNegativeButton(android.R.string.cancel, null).show();
        });
    }

    private void edit(RadioSettings.Row row) {
        var radioLabels = radioLabels();
        var dialog = new AlertDialog.Builder(this).setTitle(radioLabels.get(row.name())).setNegativeButton(android.R.string.cancel, null);
        switch (row.kind()) {
            case "list" -> request(link -> RadioSettings.options(link, row), values -> dialog.setSingleChoiceItems(
                    values.stream().map(radioLabels::value).toArray(String[]::new), row.max(),
                    (d, choice) -> { d.dismiss(); write(row, Integer.toString(choice)); }).show());
            case "step" -> dialog.setItems(new String[] { getString(R.string.previous_value), getString(R.string.next_value) },
                    (d, choice) -> write(row, choice == 0 ? "-" : "+")).show();
            default -> {
                var input = new EditText(this);
                input.setSingleLine(true);
                boolean decimal = row.kind().equals("dec");
                String initial = row.kind().equals("text") ? row.value() : row.value().split(" ", 2)[0];
                input.setText(decimal ? radioLabels.value(initial) : initial);
                input.setContentDescription(radioLabels.get(row.name()));
                dialog.setView(input).setPositiveButton(R.string.save, (d, which) -> {
                    String value = input.getText().toString();
                    write(row, decimal ? value.replace(',', '.') : value);
                }).show();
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
        updates.close();
        super.onDestroy();
    }
}
