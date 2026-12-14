package pl.kosonowski.sq3a.radio;

import static org.junit.Assert.*;

import java.io.IOException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import org.junit.Test;

public final class KissCodecTest {
    private static AprsUiFrame packet(String source, String destination, byte[] info) {
        return new AprsUiFrame(new AprsUiFrame.Address(destination, 0, false),
                new AprsUiFrame.Address(source, 1, false), List.of(new AprsUiFrame.Address("WIDE1", 1, true)), info);
    }

    @Test public void transportsBothDirectionsAcrossFragmentedWrites() {
        byte[] fromRadio = packet("N0CALL", "APRS", new byte[] {'!', (byte)0xc0, (byte)0xdb, 0}).encode();
        byte[] fromPhone = packet("N1TEST", "APRS", new byte[] {':', 'T', 'X'}).encode();
        List<KissCodec.Frame> phone = new ArrayList<>(), simulatedTnc = new ArrayList<>();
        var radioWire = new KissCodec(phone::add);
        var phoneWire = new KissCodec(simulatedTnc::add);
        byte[] bytes = KissCodec.encode(new KissCodec.Frame(0, fromRadio));
        assertTrue(indexOf(bytes, (byte)0xdb, (byte)0xdc));
        assertTrue(indexOf(bytes, (byte)0xdb, (byte)0xdd));
        for (byte value : bytes) radioWire.receive(new byte[] {value});
        bytes = KissCodec.encode(new KissCodec.Frame(0, fromPhone));
        for (int i = 0; i < bytes.length; i += 20) phoneWire.receive(Arrays.copyOfRange(bytes, i, Math.min(i + 20, bytes.length)));
        assertEquals(1, phone.size());
        assertEquals(1, simulatedTnc.size());
        assertArrayEquals(fromRadio, phone.get(0).payload());
        assertArrayEquals(fromPhone, simulatedTnc.get(0).payload());
        assertEquals(0, phone.get(0).port());
        assertEquals(0, simulatedTnc.get(0).command());
        assertEquals("N1TEST-1>APRS,WIDE1-1*::TX", AprsUiFrame.decode(simulatedTnc.get(0).payload()).summary());
    }

    @Test public void malformedAndOversizedFramesResynchronize() {
        List<KissCodec.Frame> output = new ArrayList<>();
        var kiss = new KissCodec(output::add);
        kiss.receive(new byte[] {1, 2, (byte)0xc0, 0, (byte)0xdb, 45, 99, (byte)0xc0});
        byte[] overrun = new byte[KissCodec.MAX_AX25 + 2];
        kiss.receive(overrun);
        kiss.receive(new byte[] {(byte)0xc0, 0, (byte)0xdb, (byte)0xc0});
        kiss.receive(KissCodec.encode(new KissCodec.Frame(0x10, new byte[] {42})));
        assertEquals(1, output.size());
        assertEquals(1, output.get(0).port());
        assertArrayEquals(new byte[] {42}, output.get(0).payload());
    }

    @Test public void snapshotValidatesLengthAndOffsets() throws Exception {
        assertNull(RadioTnc.parse(List.of("tnc none")));
        var packet = RadioTnc.parse(List.of("tnc rx 01AA 03", "d 00 01C0", "d 02 DB"));
        assertEquals(0x1aa, packet.sequence());
        assertArrayEquals(new byte[] {1, (byte)0xc0, (byte)0xdb}, packet.frame().payload());
        assertThrows(IOException.class, () -> RadioTnc.parse(List.of("tnc rx 01AA 03", "d 01 01C0DB")));
        assertThrows(IOException.class, () -> RadioTnc.parse(List.of("tnc rx 01AA 03", "d 00 0102")));
        assertThrows(IllegalArgumentException.class, () -> AprsUiFrame.decode(new byte[24]));
    }

    private static boolean indexOf(byte[] bytes, byte first, byte next) {
        for (int i = 0; i + 1 < bytes.length; i++) if (bytes[i] == first && bytes[i + 1] == next) return true;
        return false;
    }
}
