package pl.kosonowski.sq3a.radio;

import java.io.IOException;
import java.util.List;
import java.util.Locale;
import java.util.regex.Pattern;

/** USB/BLE monitor adapter. An upstream KISS consumer receives port-zero AX.25 data without FCS. */
final class RadioTnc {
    record Packet(int sequence, KissCodec.Frame frame) {}
    private static final Pattern HEADER = Pattern.compile("tnc rx ([0-9A-F]{4}) ([0-9A-F]{2})");
    private static final Pattern CHUNK = Pattern.compile("d ([0-9A-F]{2}) ([0-9A-F]{2,96})");

    static Packet receive(RadioSession session, int sequence) throws IOException {
        return parse(session.command(String.format(Locale.ROOT, "tnc rx %04X", sequence)));
    }

    static Packet parse(List<String> reply) throws IOException {
        if (reply.equals(List.of("tnc none"))) return null;
        if (reply.isEmpty()) throw new IOException("Empty TNC response");
        var header = HEADER.matcher(reply.get(0));
        if (!header.matches()) throw new IOException("Invalid TNC header");
        int sequence = Integer.parseInt(header.group(1), 16);
        int length = Integer.parseInt(header.group(2), 16);
        if (sequence == 0 || length == 0 || length > KissCodec.MAX_AX25) throw new IOException("Invalid TNC frame length");
        byte[] frame = new byte[length];
        int used = 0;
        for (String line : reply.subList(1, reply.size())) {
            var data = CHUNK.matcher(line);
            if (!data.matches() || Integer.parseInt(data.group(1), 16) != used) throw new IOException("Missing or out-of-order TNC fragment");
            String hex = data.group(2);
            if (hex.length() % 2 != 0 || used + hex.length() / 2 > length) throw new IOException("Invalid TNC fragment length");
            for (int i = 0; i < hex.length(); i += 2) frame[used++] = (byte)Integer.parseInt(hex.substring(i, i + 2), 16);
        }
        if (used != length) throw new IOException("Incomplete TNC frame");
        return new Packet(sequence, new KissCodec.Frame(0, frame));
    }
}
