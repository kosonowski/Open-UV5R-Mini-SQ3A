package pl.kosonowski.sq3a.radio;

import android.annotation.SuppressLint;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.bluetooth.BluetoothDevice;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.hardware.usb.UsbManager;
import android.os.Binder;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;

import com.hoho.android.usbserial.driver.UsbSerialPort;

import java.io.IOException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

/** Keeps a single radio connection alive across screen changes and activity recreation. */
@SuppressLint("MissingPermission") // The activity requests Bluetooth and USB permissions before connecting.
public final class RadioConnectionService extends Service {
    private static final String CHANNEL = "radio-connection", STOP = "stop-radio";
    private static final int NOTICE = 31;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final IBinder binder = new LocalBinder();
    private RadioSession opening, session;
    private BluetoothDevice device;
    private UsbSerialPort usbPort;
    private Listener listener;
    private int generation, retries;
    private boolean reconnecting, foreground, resumeBonded;
    private final Runnable retry = () -> {
        if (device != null) {
            try {
                if (device.getBondState() == BluetoothDevice.BOND_BONDED) { open(false); return; }
            } catch (SecurityException ignored) { /* revoked permission */ }
            disconnect();
        } else if (usbPort != null) open(false);
    };

    interface Listener {
        void state(String state);
        void bytes(byte[] bytes);
        void error(Throwable failure, boolean ble);
    }

    final class LocalBinder extends Binder {
        RadioConnectionService service() { return RadioConnectionService.this; }
    }

    @Override public IBinder onBind(Intent intent) { return binder; }

    @Override public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent != null && STOP.equals(intent.getAction())) disconnect();
        else if (device != null || usbPort != null) notification();
        return START_NOT_STICKY;
    }

    void listen(Listener next) {
        listener = next;
        if (next != null) report();
    }

    private void report() {
        if (listener == null) return;
        listener.state(session != null ? (device != null ? "ble" : "usb")
                : reconnecting ? "reconnecting" : opening != null ? "connecting" : "offline");
    }

    void connect(BluetoothDevice next, boolean pair, boolean resume) {
        reset();
        device = next;
        resumeBonded = resume;
        open(pair);
    }

    void connect(UsbSerialPort next) {
        reset();
        usbPort = next;
        open(false);
    }

    private interface OpenLink { void open() throws IOException; }

    private void open(boolean pair) {
        int token = ++generation;
        boolean ble = device != null;
        RadioSession[] sink = new RadioSession[1];
        OpenLink connect;
        Consumer<byte[]> input = bytes -> sink[0].receive(bytes);
        if (ble) {
            var target = device;
            var transport = new BleRadio(input, failure -> ui.post(() -> lost(token, failure)));
            sink[0] = new RadioSession(transport, line -> {});
            connect = () -> transport.open(this, target, pair, phase -> {});
        } else {
            var transport = new UsbRadio(usbPort);
            sink[0] = new RadioSession(transport, line -> {});
            connect = () -> transport.open(getSystemService(UsbManager.class), input,
                    () -> ui.post(() -> lost(token, new IOException("USB detached"))));
        }
        var link = sink[0];
        opening = link;
        report();
        notification();
        worker.execute(() -> {
            try {
                connect.open();
                if (link.command("ping").stream().noneMatch(line -> line.startsWith("pong "))) {
                    throw new IOException("Radio identification missing");
                }
                if (!link.lend(bytes -> ui.post(() -> {
                    if (token == generation && session == link && listener != null) listener.bytes(bytes);
                }))) throw new IOException("Radio session unavailable");
                ui.post(() -> {
                    if (token != generation) { link.close(); return; }
                    opening = null;
                    session = link;
                    retries = 0;
                    reconnecting = false;
                    if (device != null) getSharedPreferences("radio-devices", MODE_PRIVATE).edit()
                            .putString("last_ble", device.getAddress()).apply();
                    report();
                    notification();
                });
            } catch (IOException | RuntimeException error) {
                link.close();
                ui.post(() -> lost(token, error));
            }
        });
    }

    private void lost(int token, Throwable failure) {
        if (token != generation) return;
        boolean ble = device != null;
        boolean wasConnected = session != null || reconnecting || resumeBonded;
        closeLink();
        if (!wasConnected || failure instanceof SecurityException || (!ble && retries >= 3)) {
            disconnect();
            if (listener != null) listener.error(failure, ble);
            return;
        }
        reconnecting = true;
        report();
        notification();
        ui.postDelayed(retry, Math.min(20_000L, 750L << Math.min(retries++, 5)));
    }

    void write(byte[] bytes, Consumer<Boolean> result) {
        var link = session;
        if (link == null) { result.accept(false); return; }
        int token = generation;
        worker.execute(() -> {
            boolean success = false;
            try { link.writeRaw(bytes); success = true; }
            catch (IOException | SecurityException error) { ui.post(() -> lost(token, error)); }
            boolean sent = success;
            ui.post(() -> result.accept(sent && token == generation));
        });
    }

    private void closeLink() {
        generation++;
        var active = session;
        var inProgress = opening;
        session = opening = null;
        if (inProgress != null) inProgress.close();
        if (active != null) worker.execute(active::close);
    }

    private void reset() {
        ui.removeCallbacks(retry);
        closeLink();
        device = null;
        usbPort = null;
        reconnecting = resumeBonded = false;
        retries = 0;
    }

    void disconnect() {
        reset();
        report();
        if (foreground) stopForeground(STOP_FOREGROUND_REMOVE);
        foreground = false;
        stopSelf();
    }

    private void notification() {
        var manager = getSystemService(NotificationManager.class);
        manager.createNotificationChannel(new NotificationChannel(CHANNEL, getString(R.string.radio_connection_channel),
                NotificationManager.IMPORTANCE_LOW));
        int flags = PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT;
        var open = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class)
                .addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP), flags);
        var stop = PendingIntent.getService(this, 1, new Intent(this, RadioConnectionService.class).setAction(STOP), flags);
        var notice = new Notification.Builder(this, CHANNEL).setSmallIcon(android.R.drawable.stat_notify_sync)
                .setContentTitle(getString(R.string.app_name)).setContentText(getString(session == null
                        ? R.string.connecting : R.string.radio_session_active))
                .setOngoing(true).setOnlyAlertOnce(true).setContentIntent(open)
                .addAction(new Notification.Action.Builder(null, getString(R.string.disconnect), stop).build()).build();
        if (!foreground) {
            startForeground(NOTICE, notice, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
            foreground = true;
        } else manager.notify(NOTICE, notice);
    }

    @Override public void onDestroy() {
        listener = null;
        reset();
        worker.shutdown();
        super.onDestroy();
    }
}
