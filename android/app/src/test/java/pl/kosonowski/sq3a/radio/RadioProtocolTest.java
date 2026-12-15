package pl.kosonowski.sq3a.radio;

import static org.junit.Assert.*;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;

import org.junit.Test;

public final class RadioProtocolTest {
    private static final class FakeLink implements RadioSession.Link {
        private final Map<String, String> replies;
        private final List<String> commands = new ArrayList<>();
        private final RadioSession session;

        FakeLink(Map<String, String> replies, List<String> pictures) {
            this.replies = replies;
            session = new RadioSession(this, pictures::add);
        }

        @Override public void write(byte[] command) {
            String text = new String(command, StandardCharsets.US_ASCII);
            commands.add(text);
            for (byte b : replies.get(text).getBytes(StandardCharsets.US_ASCII)) session.receive(new byte[] {b});
        }

        @Override public void close() {}
    }

    @Test public void fragmentedRepliesAndInterleavedPicture() throws Exception {
        List<String> pictures = new ArrayList<>();
        var link = new FakeLink(Map.of("!ping\r\n", "~0t 001\r\n#event\n@pong SQ3A\r\n@ok\r\n"), pictures);
        assertEquals(List.of("pong SQ3A"), link.session.command("ping"));
        assertEquals(List.of("0t 001"), pictures);
    }

    @Test public void programmerOwnsRawBytesUntilItReleasesTheLink() throws Exception {
        List<String> pictures = new ArrayList<>();
        var link = new FakeLink(Map.of("!ping\r\n", "@pong SQ3A\r\n@ok\r\n"), pictures);
        var raw = new ArrayList<Byte>();
        assertTrue(link.session.lend(bytes -> { for (byte b : bytes) raw.add(b); }));
        assertFalse(link.session.lend(bytes -> {}));
        link.session.receive(new byte[]{(byte)0xab, (byte)0xcd});
        assertEquals(List.of((byte)0xab, (byte)0xcd), raw);
        assertThrows(java.io.IOException.class, () -> link.session.command("ping"));
        link.session.release();
        assertEquals(List.of("pong SQ3A"), link.session.command("ping"));
        assertTrue(pictures.isEmpty());
    }

    @Test public void positionWritesOnceWithStableWireFormat() throws Exception {
        var link = new FakeLink(Map.of("!set\r\n", "@sec 4 1 APPS\n@ok\n",
                "!set sec 4 0\r\n", "@set 209 text 23 0 APRS POSITION|0.0,0.0\n@ok\n",
                "!set put 209 12.50000,-45.50000\r\n", "@set 209 text 23 0 APRS POSITION|12.5,-45.5\n@ok\n"), new ArrayList<>());
        Locale previous = Locale.getDefault();
        try {
            Locale.setDefault(Locale.forLanguageTag("pl-PL"));
            assertEquals("12.5,-45.5", RadioSettings.writePosition(link.session, 12.5, -45.5));
        } finally { Locale.setDefault(previous); }
        assertEquals(1, link.commands.stream().filter(command -> command.startsWith("!set put")).count());
    }

    @Test public void olderBuildNeverWritesJustOneCoordinate() {
        var link = new FakeLink(Map.of("!set\r\n", "@sec 4 1 APPS\n@ok\n",
                "!set sec 4 0\r\n", "@set 206 dec -90 90 APRS LATITUDE|0.0\n@ok\n"), new ArrayList<>());
        var error = assertThrows(RadioSession.Refusal.class, () -> RadioSettings.writePosition(link.session, 12.5, -45.5));
        assertEquals("gps-unsupported", error.getMessage());
        assertEquals(2, link.commands.size());
    }

    @Test public void pictureAndReceiverCounters() {
        var picture = new RadioPicture();
        assertTrue(picture.apply("p0000F800" + "0000".repeat(14)));
        assertTrue(picture.apply("t 001"));
        int[] pixels = new int[128 * 128];
        picture.draw(pixels);
        assertEquals(0xffff0000, pixels[0]);
        assertEquals(0xff000000, pixels[8]);
        var stats = FskStats.parse("fsk chip=4829 active=1 mode=0 syncs=4 words=8 frames=2 bad=1");
        assertTrue(stats.active());
        assertEquals(2, stats.frames());
        assertEquals("4829", stats.chip());
    }
}
