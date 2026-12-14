package pl.kosonowski.sq3a.radio;

import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCharacteristic;

import java.util.Locale;

import org.junit.Test;

import static org.junit.Assert.*;

public final class BleHandshakeTest {
    @Test public void waitsForPairingAndDistinguishesRejectionFromTimeout() {
        assertEquals(BleHandshake.BondResult.WAIT, BleHandshake.bondResult(BluetoothDevice.BOND_BONDING, true, true, 30_000));
        assertEquals(BleHandshake.BondResult.READY, BleHandshake.bondResult(BluetoothDevice.BOND_BONDED, true, false, 90_000));
        assertEquals(BleHandshake.BondResult.REFUSED, BleHandshake.bondResult(BluetoothDevice.BOND_NONE, false, false, 8000));
        assertEquals(BleHandshake.BondResult.TIMED_OUT, BleHandshake.bondResult(BluetoothDevice.BOND_BONDING, true, false, 110_000));
    }

    @Test public void fallsBackOnceOnlyIfTheRadioDidNotStartPairing() {
        assertEquals(BleHandshake.BondResult.WAIT, BleHandshake.bondResult(BluetoothDevice.BOND_NONE, false, true, 2999));
        assertEquals(BleHandshake.BondResult.START, BleHandshake.bondResult(BluetoothDevice.BOND_NONE, false, true, 3000));
        assertEquals(BleHandshake.BondResult.WAIT, BleHandshake.bondResult(BluetoothDevice.BOND_NONE, false, false, 3000));
        // A system failure received between two polls must take precedence over a fresh request.
        assertEquals(BleHandshake.BondResult.REFUSED, BleHandshake.bondResult(BluetoothDevice.BOND_NONE, true, true, 3000));
    }

    @Test public void radioWritePathMatchesNordicUartProperties() {
        assertEquals(BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE, BleHandshake.writeType(0x0C));
        assertEquals(BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT, BleHandshake.writeType(0x08));
        assertEquals(0, BleHandshake.writeType(0x10));
        assertTrue(BleHandshake.securityStatus(BluetoothGatt.GATT_INSUFFICIENT_ENCRYPTION));
        assertTrue(BleHandshake.securityStatus(BluetoothGatt.GATT_INSUFFICIENT_AUTHENTICATION));
        assertFalse(BleHandshake.securityStatus(BluetoothGatt.GATT_WRITE_NOT_PERMITTED));
    }

    @Test public void localizesPresentationWithoutChangingRadioFrequency() {
        var state = RadioState.parse("screen MAIN mode APRS freq 144.800 RX rssi -83 quiet VFO 0 up_ms 13 tick 2");
        assertNotNull(state);
        assertEquals("144,800", state.frequency(Locale.forLanguageTag("pl-PL")));
        assertEquals("144.800", state.frequency(Locale.ENGLISH));
        assertEquals(-83, state.rssi());
        assertNull(RadioState.parse("older state response"));
    }
}
