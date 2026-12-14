package pl.kosonowski.sq3a.radio;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Optional;

/** Offline routing and formatting. The caller must enforce session ownership, deduplication and radio TX admission. */
final class AprsIgatePolicy {
    private static final int APRS_IS_LIMIT = 512;
    private static final AprsUiFrame.Address OUTER_DESTINATION = new AprsUiFrame.Address("APRS", 0, false);

    record StationEvidence(boolean recipientRecentlyHeardWithinRfCoverage, boolean originRecentlyHeardOnRf,
                           boolean recipientRecentlyHeardOnInternet) {}

    static Optional<byte[]> fromRf(AprsUiFrame frame, AprsUiFrame.Address gate, boolean verified, boolean canTransmitOnRf) {
        if (!verified || frame.source().text().equals(gate.text())) return Optional.empty();
        String info = new String(frame.info(), StandardCharsets.ISO_8859_1);
        // Initial policy intentionally excludes all third-party packets until inner-path parsing is enabled.
        if (!singleLine(info) || info.startsWith("?") || info.startsWith("}")) return Optional.empty();
        if (rfPathMarker(frame.source().text()) || rfPathMarker(frame.destination().text())) return Optional.empty();
        StringBuilder line = new StringBuilder(frame.source().text()).append('>').append(frame.destination().text());
        for (var hop : frame.path()) {
            if (rfPathMarker(hop.text())) return Optional.empty();
            line.append(',').append(hop.text()).append(hop.repeated() ? "*" : "");
        }
        line.append(canTransmitOnRf ? ",qAR," : ",qAO,").append(gate.text()).append(':').append(info).append("\r\n");
        if (line.length() > APRS_IS_LIMIT) return Optional.empty();
        return Optional.of(line.toString().getBytes(StandardCharsets.ISO_8859_1));
    }

    /** The parsed source and addressee tell the caller which station history to look up. */
    record IsMessage(String source, String destination, String addressee, String info) {}

    static Optional<IsMessage> parseIsMessage(byte[] packetWithoutDelimiter) {
        if (packetWithoutDelimiter.length > APRS_IS_LIMIT - 2) return Optional.empty();
        String line = new String(packetWithoutDelimiter, StandardCharsets.ISO_8859_1);
        int separator = line.indexOf(':');
        int sourceEnd = line.indexOf('>');
        if (!singleLine(line) || sourceEnd <= 0 || separator <= sourceEnd || separator + 12 >= line.length()) return Optional.empty();
        String source = line.substring(0, sourceEnd).toUpperCase(Locale.ROOT);
        String[] header = line.substring(sourceEnd + 1, separator).split(",", -1);
        String destination = header[0].toUpperCase(Locale.ROOT);
        if (!address(source) || !address(destination) || blockedOnRf(source) || blockedOnRf(destination)) return Optional.empty();
        for (int i = 1; i < header.length; i++) {
            String hop = header[i].endsWith("*") ? header[i].substring(0, header[i].length() - 1) : header[i];
            if (!address(hop.toUpperCase(Locale.ROOT)) || blockedOnRf(hop)) return Optional.empty();
        }
        String info = line.substring(separator + 1);
        if (info.charAt(0) != ':' || info.charAt(10) != ':') return Optional.empty();
        String addressee = info.substring(1, 10).trim().toUpperCase(Locale.ROOT);
        if (!address(addressee) || blockedOnRf(addressee)) return Optional.empty();
        return Optional.of(new IsMessage(source, destination, addressee, info));
    }

    static Optional<AprsUiFrame> toRf(IsMessage message, AprsUiFrame.Address gate, List<AprsUiFrame.Address> path,
                                       boolean enabled, StationEvidence evidence) {
        if (!enabled || !evidence.recipientRecentlyHeardWithinRfCoverage() || evidence.originRecentlyHeardOnRf()
                || evidence.recipientRecentlyHeardOnInternet() || message.source().equals(gate.text())
                || message.addressee().equals(gate.text()) || rfPathMarker(gate.text())) return Optional.empty();
        var rfPath = new ArrayList<AprsUiFrame.Address>();
        for (var hop : path) {
            if (rfPathMarker(hop.text()) || hop.repeated()) return Optional.empty();
            rfPath.add(hop);
        }
        String wrapped = "}" + message.source() + ">" + message.destination() + ",TCPIP," + gate.text() + "*:" + message.info();
        try { return Optional.of(new AprsUiFrame(OUTER_DESTINATION, gate, rfPath, wrapped.getBytes(StandardCharsets.ISO_8859_1))); }
        catch (IllegalArgumentException ex) { return Optional.empty(); } // The RF frame must fit without truncation.
    }

    private static boolean address(String call) { return call.matches("[A-Z0-9]{1,6}(?:-[A-Z0-9]{1,2})?"); }

    private static boolean singleLine(String text) {
        return !text.isEmpty() && text.indexOf('\r') < 0 && text.indexOf('\n') < 0 && text.indexOf('\0') < 0;
    }

    private static boolean rfPathMarker(String path) {
        String name = path.split("-", 2)[0].toUpperCase(Locale.ROOT);
        return blockedOnRf(name) || name.equals("TCPIP") || name.equals("I") || name.matches("QA[A-Z]");
    }

    private static boolean blockedOnRf(String path) {
        return switch (path.split("-", 2)[0].toUpperCase(Locale.ROOT)) {
            case "TCPXX", "NOGATE", "RFONLY" -> true;
            default -> false;
        };
    }
}
