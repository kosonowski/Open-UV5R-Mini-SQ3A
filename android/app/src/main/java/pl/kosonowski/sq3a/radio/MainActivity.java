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
import android.content.ComponentName;
import android.content.Context;
import android.content.ServiceConnection;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbManager;
import android.location.Location;
import android.location.LocationManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Messenger;
import android.os.ParcelUuid;
import android.provider.Settings;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.Toast;

import com.hoho.android.usbserial.driver.UsbSerialPort;
import com.hoho.android.usbserial.driver.UsbSerialProber;

import java.io.IOException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

@SuppressLint("MissingPermission") // Runtime checks guard BLE scanning and precise location request.
public final class MainActivity extends Activity {
    private static final int REQUEST_BLE = 1, REQUEST_GPS = 2, REQUEST_NOTIFICATIONS = 3;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final java.util.concurrent.ExecutorService worker = Executors.newSingleThreadExecutor();
    private Programmer programmer;
    private AndroidUpdates updates;
    private RadioConnectionService radio;
    private UsbSerialPort waitingPort;
    private ScanCallback scanning;
    private CancellationSignal gpsRequest;
    private boolean destroyed, bound, firmwareScreen;
    private String connectionState = "offline";
    private final RadioConnectionService.Listener listener = new RadioConnectionService.Listener() {
        @Override public void state(String value) {
            connectionState = value;
            programmer.connection(value);
            if (("ble".equals(value) || "usb".equals(value)) && hasWindowFocus()) offerNotifications();
        }
        @Override public void bytes(byte[] bytes) { programmer.bytes(bytes); }
        @Override public void error(Throwable failure, boolean ble) { connectionFailed(failure, ble); }
    };
    private final ServiceConnection binding = new ServiceConnection() {
        @Override public void onServiceConnected(ComponentName name, IBinder binder) {
            if (destroyed) return;
            radio = ((RadioConnectionService.LocalBinder) binder).service();
            radio.listen(listener);
            if ("offline".equals(connectionState)) reconnectRemembered();
        }
        @Override public void onServiceDisconnected(ComponentName name) {
            radio = null;
            listener.state("offline");
        }
    };

    @Override protected void attachBaseContext(Context base) { super.attachBaseContext(AppLanguage.attach(base)); }

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        AppLanguage.initialize(this);
        updates = new AndroidUpdates(this, () -> firmwareScreen || !hasWindowFocus());
        String locale = getResources().getConfiguration().getLocales().get(0).getLanguage();
        programmer = new Programmer(this, worker, locale.equals("pl") ? "pl" : "en", (bytes, result) -> {
            if (radio == null) result.accept(false);
            else radio.write(bytes, result);
        }, this::action);
        var root = new android.widget.FrameLayout(this);
        root.setOnApplyWindowInsetsListener((view, insets) -> {
            var area = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            view.setPadding(area.left, area.top, area.right, Math.max(area.bottom,
                    insets.getInsets(WindowInsets.Type.ime()).bottom));
            return WindowInsets.CONSUMED;
        });
        root.addView(programmer.view());
        setContentView(root);
        if (android.os.Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, () -> {
                        if (firmwareScreen) return;
                        if (programmer.view().canGoBack()) programmer.view().goBack();
                        else finishAfterTransition();
                    });
        }
        String route = saved == null ? "remote" : saved.getString("view", "remote");
        programmer.start(route);
        bound = bindService(new Intent(this, RadioConnectionService.class), binding, BIND_AUTO_CREATE);
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putString("view", programmer.route());
    }

    @Override protected void onResume() {
        super.onResume();
        updates.check(false);
    }

    private void action(String name) {
        switch (name) {
            case "ble" -> requestBle();
            case "usb" -> selectUsb();
            case "disconnect" -> {
                getSharedPreferences("radio-devices", MODE_PRIVATE).edit().putBoolean("auto_connect", false).apply();
                stopScan();
                waitingPort = null;
                if (radio != null) radio.disconnect();
            }
            case "gps" -> requestLocation();
            case "apk-update" -> updates.check(true);
            case "pairing-help" -> showBleHelp();
            case "screen-on" -> {
                firmwareScreen = true;
                getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            }
            case "screen-off" -> {
                firmwareScreen = false;
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            }
        }
    }

    private String rememberedRadio() {
        return getSharedPreferences("radio-devices", MODE_PRIVATE).getString("last_ble",
                getPreferences(MODE_PRIVATE).getString("last_ble", ""));
    }

    private void reconnectRemembered() {
        if (!permission(Manifest.permission.BLUETOOTH_CONNECT) || !getSharedPreferences("radio-devices", MODE_PRIVATE)
                .getBoolean("auto_connect", true)) return;
        var manager = getSystemService(BluetoothManager.class);
        var adapter = manager == null ? null : manager.getAdapter();
        if (adapter == null || !adapter.isEnabled()) return;
        String remembered = rememberedRadio();
        for (BluetoothDevice device : adapter.getBondedDevices()) {
            if (remembered.equals(device.getAddress())) { withRadio(service -> service.connect(device, false, true)); return; }
        }
    }

    private void openBle(BluetoothDevice device, boolean pair) {
        withRadio(service -> {
            getSharedPreferences("radio-devices", MODE_PRIVATE).edit().putBoolean("auto_connect", true).apply();
            service.connect(device, pair, false);
        });
    }

    private void openUsb(UsbSerialPort port) { withRadio(service -> service.connect(port)); }

    private void withRadio(Consumer<RadioConnectionService> action) {
        if (radio == null) { notice(R.string.link_error); return; }
        try {
            startService(new Intent(this, RadioConnectionService.class));
            action.accept(radio);
        } catch (IllegalStateException | SecurityException error) { radio.disconnect(); connectionFailed(error, false); }
    }

    private void offerNotifications() {
        if (android.os.Build.VERSION.SDK_INT >= 33 && !permission(Manifest.permission.POST_NOTIFICATIONS)
                && !getPreferences(MODE_PRIVATE).getBoolean("asked_radio_notifications", false)) {
            getPreferences(MODE_PRIVATE).edit().putBoolean("asked_radio_notifications", true).apply();
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, REQUEST_NOTIFICATIONS);
        }
    }

    // Android 12 dispatches back through this method; 13+ uses the dispatcher above.
    @SuppressLint("GestureBackNavigation")
    @Override public void onBackPressed() {
        if (android.os.Build.VERSION.SDK_INT >= 33 || firmwareScreen) return;
        if (programmer.view().canGoBack()) programmer.view().goBack();
        else super.onBackPressed();
    }

    private void errorStatus(String message) {
        programmer.connection("offline");
        Toast.makeText(this, message, Toast.LENGTH_LONG).show();
    }

    private void notice(int message) { Toast.makeText(this, message, Toast.LENGTH_LONG).show(); }

    private void connectionFailed(Throwable error, boolean bluetooth) {
        if (error instanceof SecurityException) { notice(R.string.permission_denied); return; }
        if (!bluetooth) { notice(R.string.link_error); return; }
        var failure = BleRadio.Failure.find(error);
        if (failure == null) { notice(R.string.ble_no_radio_reply); return; }
        int detail = switch (failure.stage) {
            case PAIRING -> failure.code == BleRadio.TIMEOUT ? R.string.ble_pair_timeout : R.string.ble_pair_refused;
            case SERVICES -> failure.code == BleRadio.SERVICE_MISSING ? R.string.ble_service_missing : R.string.ble_services_failed;
            case NOTIFICATIONS, WRITE -> BleHandshake.securityStatus(failure.code) ? R.string.ble_security_failed : R.string.ble_channel_failed;
            case LINK -> R.string.ble_link_failed;
        };
        errorStatus(failure.code < 0 ? getString(detail) : getString(R.string.ble_error_code, getString(detail), failure.code));
    }

    @Override protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        programmer.activityResult(requestCode, resultCode, data);
    }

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
        String remembered = rememberedRadio();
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
        programmer.connection("connecting");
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
        programmer.connection("offline");
        String[] labels = devices.stream().map(candidate -> {
            var device = candidate.device();
            String name = candidate.advertisedName() == null ? device.getName() : candidate.advertisedName();
            return (name == null || name.isEmpty() ? getString(R.string.unnamed_radio) : name) + " · "
                    + getString(device.getBondState() == BluetoothDevice.BOND_BONDED ? R.string.ble_paired : R.string.ble_pair_needed);
        }).toArray(String[]::new);
        var chooser = new AlertDialog.Builder(this).setTitle(R.string.select_ble)
                .setNegativeButton(android.R.string.cancel, (dialog, i) -> programmer.connection("offline"))
                .setOnCancelListener(dialog -> programmer.connection("offline"));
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
            var adapter = bluetooth == null ? null : bluetooth.getAdapter();
            var scanner = adapter == null ? null : adapter.getBluetoothLeScanner();
            if (scanner != null) scanner.stopScan(scanning);
        } catch (SecurityException ignored) { /* permission may have been revoked */ }
        scanning = null;
        programmer.connection("offline");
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
                    else notice(R.string.permission_denied);
                    return true;
                }));
                var intent = new Intent(this, UsbPermissionReceiver.class).putExtra(UsbPermissionReceiver.RESULT, result);
                manager.requestPermission(device, PendingIntent.getBroadcast(this, 0, intent,
                        PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE));
            }
        }).setNegativeButton(android.R.string.cancel, null).show();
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
        notice(R.string.finding_gps);
        manager.getCurrentLocation(LocationManager.GPS_PROVIDER, signal, getMainExecutor(), location -> {
            if (gpsRequest != signal || destroyed) return;
            gpsRequest = null;
            if (!fresh(location)) { notice(R.string.no_fix); return; }
            confirmPosition(location);
        });
        ui.postDelayed(() -> {
            if (gpsRequest != signal) return;
            gpsRequest = null;
            signal.cancel();
            notice(R.string.no_fix);
        }, 25_000);
    }

    private static boolean fresh(Location position) {
        return position != null && position.hasAccuracy() && position.getAccuracy() <= 150
                && ageMs(position) >= 0 && ageMs(position) < 120_000L;
    }

    private static long ageMs(Location position) {
        return (android.os.SystemClock.elapsedRealtimeNanos() - position.getElapsedRealtimeNanos()) / 1_000_000L;
    }

    private void confirmPosition(Location location) {
        new AlertDialog.Builder(this).setTitle(R.string.gps).setMessage(getString(R.string.confirm_gps,
                        getString(R.string.fix_value, location.getLatitude(), location.getLongitude(), location.getAccuracy())))
                .setNegativeButton(android.R.string.cancel, null).setPositiveButton(R.string.save, (dialog, choice) -> {
                    if (!fresh(location)) { notice(R.string.gps_expired); return; }
                    programmer.gps(RadioSettings.position(location.getLatitude(), location.getLongitude()));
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

    @Override protected void onDestroy() {
        destroyed = true;
        stopScan();
        if (gpsRequest != null) gpsRequest.cancel();
        ui.removeCallbacksAndMessages(null);
        if (radio != null) radio.listen(null);
        if (bound) unbindService(binding);
        programmer.close();
        worker.shutdown();
        updates.close();
        super.onDestroy();
    }
}
