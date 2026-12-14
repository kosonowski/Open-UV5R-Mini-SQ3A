package pl.kosonowski.sq3a.radio;

import android.annotation.SuppressLint;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattDescriptor;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothStatusCodes;
import android.content.Context;
import android.os.Build;

import java.io.IOException;
import java.util.Arrays;
import java.util.UUID;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.function.Consumer;

@SuppressLint("MissingPermission") // MainActivity requests Nearby Devices before constructing this transport.
final class BleRadio extends BluetoothGattCallback implements RadioSession.Link {
    static final UUID SERVICE = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID IN = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID OUT = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID CCC = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");

    private final CompletableFuture<Void> ready = new CompletableFuture<>();
    private final Consumer<byte[]> input;
    private final Runnable disconnected;
    private volatile BluetoothGatt gatt;
    private volatile BluetoothGattCharacteristic writer;
    private volatile CompletableFuture<Integer> pendingWrite;

    BleRadio(Consumer<byte[]> input, Runnable disconnected) {
        this.input = input;
        this.disconnected = disconnected;
    }

    void open(Context context, BluetoothDevice device) throws IOException {
        gatt = device.connectGatt(context, false, this, BluetoothDevice.TRANSPORT_LE);
        if (gatt == null) throw new IOException("GATT unavailable");
        await(ready, 15);
    }

    @Override public void onConnectionStateChange(BluetoothGatt current, int status, int state) {
        if (status != BluetoothGatt.GATT_SUCCESS || state == BluetoothProfile.STATE_DISCONNECTED) {
            fail();
        } else if (state == BluetoothProfile.STATE_CONNECTED && !current.discoverServices()) {
            fail();
        }
    }

    @Override public void onServicesDiscovered(BluetoothGatt current, int status) {
        var service = current.getService(SERVICE);
        if (status != BluetoothGatt.GATT_SUCCESS || service == null) { fail(); return; }
        writer = service.getCharacteristic(IN);
        var notifier = service.getCharacteristic(OUT);
        var descriptor = notifier == null ? null : notifier.getDescriptor(CCC);
        if (writer == null || descriptor == null || !current.setCharacteristicNotification(notifier, true)) {
            fail();
            return;
        }
        byte[] value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE;
        final boolean started;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            started = current.writeDescriptor(descriptor, value) == BluetoothStatusCodes.SUCCESS;
        } else {
            descriptor.setValue(value);
            started = current.writeDescriptor(descriptor);
        }
        if (!started) fail();
    }

    @Override public void onDescriptorWrite(BluetoothGatt current, BluetoothGattDescriptor descriptor, int status) {
        if (!CCC.equals(descriptor.getUuid())) return;
        if (status == BluetoothGatt.GATT_SUCCESS) ready.complete(null);
        else fail();
    }

    @Override public void onCharacteristicChanged(BluetoothGatt current, BluetoothGattCharacteristic characteristic, byte[] value) {
        if (OUT.equals(characteristic.getUuid())) input.accept(value);
    }

    @Override public void onCharacteristicChanged(BluetoothGatt current, BluetoothGattCharacteristic characteristic) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU && OUT.equals(characteristic.getUuid())) {
            input.accept(characteristic.getValue());
        }
    }

    @Override public void onCharacteristicWrite(BluetoothGatt current, BluetoothGattCharacteristic characteristic, int status) {
        var pending = pendingWrite;
        if (pending != null && IN.equals(characteristic.getUuid())) pending.complete(status);
    }

    @Override public void write(byte[] bytes) throws IOException {
        var current = gatt;
        var characteristic = writer;
        if (current == null || characteristic == null) throw new IOException("GATT disconnected");
        for (int offset = 0; offset < bytes.length; offset += 20) {
            byte[] chunk = Arrays.copyOfRange(bytes, offset, Math.min(offset + 20, bytes.length));
            pendingWrite = new CompletableFuture<>();
            boolean started;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                started = current.writeCharacteristic(characteristic, chunk, BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT)
                        == BluetoothStatusCodes.SUCCESS;
            } else {
                characteristic.setWriteType(BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);
                characteristic.setValue(chunk);
                started = current.writeCharacteristic(characteristic);
            }
            try {
                if (!started || await(pendingWrite, 4) != BluetoothGatt.GATT_SUCCESS) throw new IOException("GATT write failed");
            } finally {
                pendingWrite = null;
            }
        }
    }

    private static <T> T await(CompletableFuture<T> task, int seconds) throws IOException {
        try { return task.get(seconds, TimeUnit.SECONDS); }
        catch (InterruptedException ex) { Thread.currentThread().interrupt(); throw new IOException(ex); }
        catch (ExecutionException | TimeoutException ex) { throw new IOException(ex); }
    }

    private void fail() {
        close();
        disconnected.run();
    }

    @Override public void close() {
        IOException error = new IOException("GATT disconnected");
        ready.completeExceptionally(error);
        var pending = pendingWrite;
        if (pending != null) pending.completeExceptionally(error);
        BluetoothGatt current;
        synchronized (this) { current = gatt; gatt = null; }
        if (current != null) {
            try { current.close(); } catch (SecurityException ignored) { /* revoked nearby devices permission */ }
        }
    }
}
