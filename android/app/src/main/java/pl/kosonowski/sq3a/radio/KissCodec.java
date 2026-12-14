package pl.kosonowski.sq3a.radio;

import java.io.ByteArrayOutputStream;
import java.util.Arrays;
import java.util.function.Consumer;

/** KISS framing from the KA9Q/K3MC specification. No radio or socket activity. */
final class KissCodec {
    static final int MAX_AX25 = 254; // 256 bytes in radio/ax25.h minus the over-the-air FCS.
    private static final int FEND = 0xc0, FESC = 0xdb, TFEND = 0xdc, TFESC = 0xdd;

    record Frame(int type, byte[] payload) {
        Frame {
            if (type < 0 || type > 255 || payload.length > MAX_AX25) throw new IllegalArgumentException("KISS frame size or type");
            payload = payload.clone();
        }
        int port() { return type >>> 4; }
        int command() { return type & 15; }
        @Override public byte[] payload() { return payload.clone(); }
    }

    private final Consumer<Frame> receiver;
    private final byte[] pending = new byte[MAX_AX25 + 1];
    private int size;
    private boolean started, escaped, invalid;

    KissCodec(Consumer<Frame> receiver) { this.receiver = receiver; }

    void receive(byte[] chunk) {
        for (byte raw : chunk) {
            int value = raw & 255;
            if (value == FEND) {
                Frame frame = started && size > 0 && !invalid && !escaped
                        ? new Frame(pending[0] & 255, Arrays.copyOfRange(pending, 1, size)) : null;
                started = true;
                escaped = invalid = false;
                size = 0;
                if (frame != null) receiver.accept(frame);
                continue;
            }
            if (!started || invalid) continue;
            if (escaped) {
                escaped = false;
                if (value == TFEND) value = FEND;
                else if (value == TFESC) value = FESC;
                else { invalid = true; continue; }
            } else if (value == FESC) {
                escaped = true;
                continue;
            }
            if (size == pending.length) invalid = true;
            else pending[size++] = (byte)value;
        }
    }

    static byte[] encode(Frame frame) {
        var wire = new ByteArrayOutputStream();
        wire.write(FEND);
        octet(wire, frame.type());
        for (byte value : frame.payload()) octet(wire, value & 255);
        wire.write(FEND);
        return wire.toByteArray();
    }

    private static void octet(ByteArrayOutputStream wire, int value) {
        if (value == FEND || value == FESC) {
            wire.write(FESC);
            wire.write(value == FEND ? TFEND : TFESC);
        } else wire.write(value);
    }
}
