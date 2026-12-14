package pl.kosonowski.sq3a.radio;

import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCharacteristic;

final class BleHandshake {
    private static final int ATT_INSUFFICIENT_AUTHORIZATION = 0x08;
    enum BondResult { WAIT, START, READY, REFUSED, TIMED_OUT }

    static BondResult bondResult(int state, boolean observedPairing, boolean mayStart, long elapsedMs) {
        if (state == BluetoothDevice.BOND_BONDED) return BondResult.READY;
        if (state == BluetoothDevice.BOND_NONE && (observedPairing || elapsedMs >= 8000)) return BondResult.REFUSED;
        if (state == BluetoothDevice.BOND_NONE && mayStart && elapsedMs >= 3000) return BondResult.START;
        return elapsedMs >= 110_000 ? BondResult.TIMED_OUT : BondResult.WAIT;
    }

    static boolean securityStatus(int code) {
        return code == BluetoothGatt.GATT_INSUFFICIENT_AUTHENTICATION || code == ATT_INSUFFICIENT_AUTHORIZATION
                || code == BluetoothGatt.GATT_INSUFFICIENT_ENCRYPTION;
    }

    static int writeType(int properties) {
        if ((properties & BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0) {
            return BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE;
        }
        if ((properties & BluetoothGattCharacteristic.PROPERTY_WRITE) != 0) return BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT;
        return 0;
    }
}
