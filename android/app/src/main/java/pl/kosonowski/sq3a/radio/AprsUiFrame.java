package pl.kosonowski.sq3a.radio;

import java.io.ByteArrayOutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** APRS uses AX.25 UI control 03 and PID F0. The information stays binary until presentation. */
record AprsUiFrame(Address destination, Address source, List<Address> path, byte[] info) {
    private static final int ADDRESS_BYTES = 7, MAX_ADDRESSES = 10;

    record Address(String call, int ssid, boolean repeated) {
        Address {
            if (!call.matches("[A-Z0-9]{1,6}") || ssid < 0 || ssid > 15) throw new IllegalArgumentException("Invalid AX.25 address");
        }
        String text() { return ssid == 0 ? call : call + "-" + ssid; }
    }

    AprsUiFrame {
        path = List.copyOf(path);
        info = info.clone();
        if (path.size() > MAX_ADDRESSES - 2 || info.length == 0 || wireLength(path.size(), info.length) > KissCodec.MAX_AX25) {
            throw new IllegalArgumentException("Invalid APRS frame size");
        }
    }

    @Override public byte[] info() { return info.clone(); }

    private static int wireLength(int pathSize, int infoLength) { return (2 + pathSize) * ADDRESS_BYTES + 2 + infoLength; }

    static AprsUiFrame decode(byte[] payload) {
        if (payload.length < wireLength(0, 1) || payload.length > KissCodec.MAX_AX25) throw new IllegalArgumentException("Invalid APRS frame size");
        var addresses = new ArrayList<Address>();
        int offset = 0;
        boolean end = false;
        while (!end && addresses.size() < MAX_ADDRESSES && offset + ADDRESS_BYTES + 2 < payload.length) {
            var call = new StringBuilder(6);
            for (int i = 0; i < 6; i++) {
                int octet = payload[offset + i] & 255;
                if ((octet & 1) != 0) throw new IllegalArgumentException("Invalid AX.25 address encoding");
                call.append((char)(octet >>> 1));
            }
            int ssid = payload[offset + 6] & 255;
            int endOfCall = call.length();
            while (endOfCall > 0 && call.charAt(endOfCall - 1) == ' ') endOfCall--;
            addresses.add(new Address(call.substring(0, endOfCall), (ssid >>> 1) & 15, addresses.size() >= 2 && (ssid & 128) != 0));
            offset += ADDRESS_BYTES;
            end = (ssid & 1) != 0;
        }
        if (!end || addresses.size() < 2 || (payload[offset] & 255) != 3 || (payload[offset + 1] & 255) != 0xf0) {
            throw new IllegalArgumentException("Not an APRS UI frame");
        }
        return new AprsUiFrame(addresses.get(0), addresses.get(1), addresses.subList(2, addresses.size()),
                Arrays.copyOfRange(payload, offset + 2, payload.length));
    }

    byte[] encode() {
        var out = new ByteArrayOutputStream(wireLength(path.size(), info.length));
        putAddress(out, destination, 128, false);
        putAddress(out, source, 0, path.isEmpty());
        for (int i = 0; i < path.size(); i++) {
            Address hop = path.get(i);
            putAddress(out, hop, hop.repeated() ? 128 : 0, i == path.size() - 1);
        }
        out.write(3);
        out.write(0xf0);
        out.write(info, 0, info.length);
        return out.toByteArray();
    }

    private static void putAddress(ByteArrayOutputStream out, Address address, int flags, boolean end) {
        for (int i = 0; i < 6; i++) out.write((i < address.call().length() ? address.call().charAt(i) : ' ') << 1);
        out.write(flags | 0x60 | address.ssid() << 1 | (end ? 1 : 0));
    }

    /** Display only. The original info bytes are required when routing, especially for binary APRS types. */
    String summary() {
        var text = new StringBuilder(source.text()).append('>').append(destination.text());
        for (Address hop : path) text.append(',').append(hop.text()).append(hop.repeated() ? "*" : "");
        text.append(':');
        for (byte octet : info) text.append(octet >= 32 && octet <= 126 ? (char)octet : '·');
        return text.toString();
    }
}
