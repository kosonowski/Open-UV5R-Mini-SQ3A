package pl.kosonowski.sq3a.radio;

import static org.junit.Assert.*;

import java.nio.charset.StandardCharsets;
import java.util.List;

import org.junit.Test;

public final class AprsIgatePolicyTest {
    private static final AprsUiFrame.Address GATE = new AprsUiFrame.Address("N0GATE", 1, false);
    private static final AprsUiFrame.Address WIDE = new AprsUiFrame.Address("WIDE1", 1, false);
    private static final AprsIgatePolicy.StationEvidence LOCAL = new AprsIgatePolicy.StationEvidence(true, false, false);

    private static byte[] bytes(String line) { return line.getBytes(StandardCharsets.ISO_8859_1); }

    private static AprsUiFrame rfFrame(List<AprsUiFrame.Address> path, String info) {
        return new AprsUiFrame(new AprsUiFrame.Address("APRS", 0, false), new AprsUiFrame.Address("N0CALL", 0, false), path, bytes(info));
    }

    @Test public void gatesVerifiedRfAndPreservesInformationBytes() {
        var frame = rfFrame(List.of(new AprsUiFrame.Address("WIDE1", 1, true)), "!position\u00db");
        assertArrayEquals(bytes("N0CALL>APRS,WIDE1-1*,qAO,N0GATE-1:!position\u00db\r\n"),
                AprsIgatePolicy.fromRf(frame, GATE, true, false).orElseThrow());
        assertArrayEquals(bytes("N0CALL>APRS,WIDE1-1*,qAR,N0GATE-1:!position\u00db\r\n"),
                AprsIgatePolicy.fromRf(frame, GATE, true, true).orElseThrow());
        assertTrue(AprsIgatePolicy.fromRf(frame, GATE, false, true).isEmpty());
        for (String marker : List.of("TCPIP", "TCPXX", "NOGATE", "RFONLY", "QAR")) {
            assertTrue(AprsIgatePolicy.fromRf(rfFrame(List.of(new AprsUiFrame.Address(marker, 0, false)), "!x"), GATE, true, false).isEmpty());
        }
        for (String prefix : List.of("?", "}", "\n")) assertTrue(AprsIgatePolicy.fromRf(rfFrame(List.of(), prefix + "x"), GATE, true, false).isEmpty());
    }

    @Test public void rfCandidateRequiresLocalRecipientAndStripsInternetPath() {
        var message = AprsIgatePolicy.parseIsMessage(bytes("N0CALL>APRS,TCPIP*,qAC,T2TEST::N1DEST   :hello{01")).orElseThrow();
        assertEquals("N1DEST", message.addressee());
        assertEquals("N0GATE-1>APRS,WIDE1-1:}N0CALL>APRS,TCPIP,N0GATE-1*::N1DEST   :hello{01",
                AprsIgatePolicy.toRf(message, GATE, List.of(WIDE), true, LOCAL).orElseThrow().summary());
        assertTrue(AprsIgatePolicy.toRf(message, GATE, List.of(WIDE), false, LOCAL).isEmpty());
        assertTrue(AprsIgatePolicy.toRf(message, GATE, List.of(WIDE), true, new AprsIgatePolicy.StationEvidence(false, false, false)).isEmpty());
        assertTrue(AprsIgatePolicy.toRf(message, GATE, List.of(WIDE), true, new AprsIgatePolicy.StationEvidence(true, true, false)).isEmpty());
        assertTrue(AprsIgatePolicy.toRf(message, GATE, List.of(WIDE), true, new AprsIgatePolicy.StationEvidence(true, false, true)).isEmpty());
        assertTrue(AprsIgatePolicy.parseIsMessage(bytes("N0CALL>APRS,NOGATE::N1DEST   :hello")).isEmpty());
        assertTrue(AprsIgatePolicy.parseIsMessage(bytes("N0CALL>APRS:!location")).isEmpty());
        assertTrue(AprsIgatePolicy.parseIsMessage(bytes("N0CALL>APRS::N1DEST   :hello\r\n")).isEmpty());
    }
}
