package pl.kosonowski.sq3a.radio;

import android.annotation.SuppressLint;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattDescriptor;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothStatusCodes;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Build;
import android.os.SystemClock;

import java.io.IOException;
import java.util.Arrays;
import java.util.UUID;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.function.Consumer;

@SuppressLint("MissingPermission") // MainActivity checks Nearby Devices permission before opening this transport.
final class BleRadio extends BluetoothGattCallback implements RadioSession.Link {
    static final UUID SERVICE = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID IN = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID OUT = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID CCC = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");
    static final int TIMEOUT = -1, NOT_STARTED = -2, SERVICE_MISSING = -3, CLOSED = -4;

    enum Stage { LINK, PAIRING, SERVICES, NOTIFICATIONS, WRITE }

    static final class Failure extends IOException {
        final Stage stage;
        final int code;

        Failure(Stage stage, int code) {
            super(stage.name() + " (" + code + ")");
            this.stage = stage;
            this.code = code;
        }

        static Failure find(Throwable problem) {
            for (Throwable cause = problem; cause != null; cause = cause.getCause()) {
                if (cause instanceof Failure failure) return failure;
            }
            return null;
        }
    }

    private final CompletableFuture<Void> connected = new CompletableFuture<>();
    private final CompletableFuture<Integer> discovered = new CompletableFuture<>();
    private final Consumer<byte[]> input;
    private final Consumer<Failure> disconnected;
    private volatile BluetoothGatt gatt;
    private volatile BluetoothGattCharacteristic writer;
    private volatile CompletableFuture<Integer> descriptorWrite, pendingWrite;
    private volatile Stage stage = Stage.LINK;
    private volatile Failure failure;
    private volatile boolean closed, ready;

    BleRadio(Consumer<byte[]> input, Consumer<Failure> disconnected) {
        this.input = input;
        this.disconnected = disconnected;
    }

    void open(Context context, BluetoothDevice device, boolean pair, Consumer<Stage> progress) throws IOException {
        var pairing = new BondEvents(device);
        var filter = new IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            // Bluetooth runs in a privileged app outside the system UID.
            context.registerReceiver(pairing, filter, Context.RECEIVER_EXPORTED);
        } else {
            context.registerReceiver(pairing, filter);
        }
        try {
            openGatt(context, device, pair, pairing, progress);
        } finally {
            context.unregisterReceiver(pairing);
        }
    }

    private void openGatt(Context context, BluetoothDevice device, boolean pair, BondEvents pairing,
                          Consumer<Stage> progress) throws IOException {
        BluetoothGatt current;
        synchronized (this) {
            ensureOpen();
            current = device.connectGatt(context, false, this, BluetoothDevice.TRANSPORT_LE);
            gatt = current;
        }
        if (current == null) throw new Failure(Stage.LINK, NOT_STARTED);
        await(connected, 18);

        if (pair && device.getBondState() == BluetoothDevice.BOND_NONE) {
            stage = Stage.PAIRING;
            progress.accept(stage);
            // Give the radio's authenticated Security Request the first chance to start pairing.
            long until = SystemClock.elapsedRealtime() + 2500;
            while (!pairing.observed && device.getBondState() == BluetoothDevice.BOND_NONE
                    && SystemClock.elapsedRealtime() < until) {
                ensureOpen();
                SystemClock.sleep(150);
            }
        }
        if (pairing.observed || device.getBondState() == BluetoothDevice.BOND_BONDING) {
            stage = Stage.PAIRING;
            progress.accept(stage);
            awaitBond(device, pairing);
        }

        stage = Stage.SERVICES;
        progress.accept(stage);
        ensureOpen();
        if (!current.discoverServices()) throw new Failure(stage, NOT_STARTED);
        requireSuccess(await(discovered, 12));
        var service = current.getService(SERVICE);
        var notifier = service == null ? null : service.getCharacteristic(OUT);
        writer = service == null ? null : service.getCharacteristic(IN);
        var descriptor = notifier == null ? null : notifier.getDescriptor(CCC);
        if (writer == null || descriptor == null || BleHandshake.writeType(writer.getProperties()) == 0) {
            throw new Failure(stage, SERVICE_MISSING);
        }

        stage = Stage.NOTIFICATIONS;
        progress.accept(stage);
        if (!current.setCharacteristicNotification(notifier, true)) throw new Failure(stage, NOT_STARTED);
        int result = subscribe(current, descriptor, pair ? 85 : 22);
        if (BleHandshake.securityStatus(result)) {
            // Some Android stacks finish enabling link encryption after reporting the bond.
            int bondState = device.getBondState();
            if (bondState == BluetoothDevice.BOND_BONDING ||
                    (pair && bondState == BluetoothDevice.BOND_NONE && !pairing.observed)) {
                stage = Stage.PAIRING;
                progress.accept(stage);
                // Older firmware may only ask for security when the protected descriptor is accessed.
                if (bondState == BluetoothDevice.BOND_NONE && !device.createBond()
                        && device.getBondState() == BluetoothDevice.BOND_NONE) {
                    throw new Failure(stage, NOT_STARTED);
                }
                awaitBond(device, pairing);
                stage = Stage.NOTIFICATIONS;
                progress.accept(stage);
            }
            if (device.getBondState() == BluetoothDevice.BOND_BONDED) {
                SystemClock.sleep(650);
                result = subscribe(current, descriptor, 22);
            }
        }
        requireSuccess(result);
        ensureOpen();
        ready = true;
    }

    private void awaitBond(BluetoothDevice device, BondEvents pairing) throws IOException {
        long start = SystemClock.elapsedRealtime();
        boolean observedPairing = false;
        while (true) {
            ensureOpen();
            int state = device.getBondState();
            observedPairing |= pairing.observed || state == BluetoothDevice.BOND_BONDING;
            long elapsed = SystemClock.elapsedRealtime() - start;
            switch (BleHandshake.bondResult(state, observedPairing, elapsed)) {
                case READY -> { return; }
                case REFUSED -> throw new Failure(Stage.PAIRING, NOT_STARTED);
                case TIMED_OUT -> throw new Failure(Stage.PAIRING, TIMEOUT);
                case WAIT -> SystemClock.sleep(200);
            }
        }
    }

    private static final class BondEvents extends BroadcastReceiver {
        private final BluetoothDevice device;
        private volatile boolean observed;

        BondEvents(BluetoothDevice device) { this.device = device; }

        @Override public void onReceive(Context context, Intent intent) {
            if (!BluetoothDevice.ACTION_BOND_STATE_CHANGED.equals(intent.getAction())) return;
            BluetoothDevice changed = Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
                    ? intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE, BluetoothDevice.class)
                    : intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
            if (!device.equals(changed)) return;
            observed |= intent.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, BluetoothDevice.ERROR) == BluetoothDevice.BOND_BONDING
                    || intent.getIntExtra(BluetoothDevice.EXTRA_PREVIOUS_BOND_STATE, BluetoothDevice.ERROR) == BluetoothDevice.BOND_BONDING;
        }
    }

    private int subscribe(BluetoothGatt current, BluetoothGattDescriptor descriptor, int seconds) throws IOException {
        ensureOpen();
        var response = new CompletableFuture<Integer>();
        descriptorWrite = response;
        try {
            byte[] value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                int started = current.writeDescriptor(descriptor, value);
                if (started != BluetoothStatusCodes.SUCCESS) throw new Failure(stage, started);
            } else {
                descriptor.setValue(value);
                if (!current.writeDescriptor(descriptor)) throw new Failure(stage, NOT_STARTED);
            }
            return await(response, seconds);
        } finally { descriptorWrite = null; }
    }

    @Override public synchronized void onConnectionStateChange(BluetoothGatt current, int status, int state) {
        if (current != gatt) return;
        if (status != BluetoothGatt.GATT_SUCCESS || state == BluetoothProfile.STATE_DISCONNECTED) {
            fail(new Failure(stage, status == BluetoothGatt.GATT_SUCCESS ? CLOSED : status));
        } else if (state == BluetoothProfile.STATE_CONNECTED) {
            connected.complete(null);
        }
    }

    @Override public void onServicesDiscovered(BluetoothGatt current, int status) {
        if (current == gatt) discovered.complete(status);
    }

    @Override public void onDescriptorWrite(BluetoothGatt current, BluetoothGattDescriptor descriptor, int status) {
        var response = descriptorWrite;
        if (current == gatt && response != null && CCC.equals(descriptor.getUuid())) response.complete(status);
    }

    @Override public void onCharacteristicChanged(BluetoothGatt current, BluetoothGattCharacteristic characteristic, byte[] value) {
        if (current == gatt && OUT.equals(characteristic.getUuid())) input.accept(value);
    }

    @Override public void onCharacteristicChanged(BluetoothGatt current, BluetoothGattCharacteristic characteristic) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU && current == gatt && OUT.equals(characteristic.getUuid())) {
            byte[] value = characteristic.getValue();
            if (value != null) input.accept(value);
        }
    }

    @Override public void onCharacteristicWrite(BluetoothGatt current, BluetoothGattCharacteristic characteristic, int status) {
        var pending = pendingWrite;
        if (current == gatt && pending != null && IN.equals(characteristic.getUuid())) pending.complete(status);
    }

    @Override public void write(byte[] bytes) throws IOException {
        stage = Stage.WRITE;
        var current = gatt;
        var characteristic = writer;
        if (current == null || characteristic == null || !ready) throw new Failure(stage, CLOSED);
        int writeType = BleHandshake.writeType(characteristic.getProperties());
        for (int offset = 0; offset < bytes.length; offset += 20) {
            ensureOpen();
            byte[] chunk = Arrays.copyOfRange(bytes, offset, Math.min(offset + 20, bytes.length));
            var response = new CompletableFuture<Integer>();
            pendingWrite = response;
            try {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                    int started = current.writeCharacteristic(characteristic, chunk, writeType);
                    if (started != BluetoothStatusCodes.SUCCESS) throw new Failure(stage, started);
                } else {
                    characteristic.setWriteType(writeType);
                    characteristic.setValue(chunk);
                    if (!current.writeCharacteristic(characteristic)) throw new Failure(stage, NOT_STARTED);
                }
                requireSuccess(await(response, 5));
            } finally { pendingWrite = null; }
        }
    }

    private void ensureOpen() throws Failure {
        if (closed) throw failure == null ? new Failure(stage, CLOSED) : failure;
    }

    private void requireSuccess(int code) throws Failure {
        if (code != BluetoothGatt.GATT_SUCCESS) throw new Failure(stage, code);
    }

    private <T> T await(CompletableFuture<T> task, int seconds) throws IOException {
        try { return task.get(seconds, TimeUnit.SECONDS); }
        catch (InterruptedException ex) { Thread.currentThread().interrupt(); throw new Failure(stage, CLOSED); }
        catch (TimeoutException ex) { throw new Failure(stage, TIMEOUT); }
        catch (ExecutionException ex) { throw new IOException(ex.getCause()); }
    }

    private void fail(Failure error) {
        boolean wasReady = ready;
        close(error);
        if (wasReady) disconnected.accept(error);
    }

    @Override public void close() { close(new Failure(stage, CLOSED)); }

    private void close(Failure error) {
        BluetoothGatt current;
        synchronized (this) {
            if (closed) return;
            failure = error;
            closed = true;
            current = gatt;
            gatt = null;
        }
        connected.completeExceptionally(error);
        discovered.completeExceptionally(error);
        var descriptor = descriptorWrite;
        if (descriptor != null) descriptor.completeExceptionally(error);
        var pending = pendingWrite;
        if (pending != null) pending.completeExceptionally(error);
        if (current != null) {
            try { current.disconnect(); } catch (SecurityException ignored) { /* revoked Nearby Devices permission */ }
            try { current.close(); } catch (SecurityException ignored) { /* system releases the connection */ }
        }
    }
}
