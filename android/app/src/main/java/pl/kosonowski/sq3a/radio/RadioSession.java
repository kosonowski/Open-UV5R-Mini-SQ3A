package pl.kosonowski.sq3a.radio;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.function.Consumer;

/** Interpreter for the line protocol of src/app/monitor.c. One worker owns commands. */
final class RadioSession implements AutoCloseable {
    interface Link extends AutoCloseable {
        void write(byte[] bytes) throws IOException;
        @Override void close();
    }

    static final class Refusal extends IOException {
        Refusal(String reason) { super(reason); }
    }

    private final Link link;
    private final Consumer<String> pictures;
    private final ByteArrayOutputStream input = new ByteArrayOutputStream();
    private final List<String> rows = new ArrayList<>();
    private CompletableFuture<List<String>> response;
    private boolean closed;
    private boolean overflowing;
    private Consumer<byte[]> raw;

    RadioSession(Link link, Consumer<String> pictures) {
        this.link = link;
        this.pictures = pictures;
    }

    List<String> command(String command) throws IOException {
        if (command.isEmpty() || command.length() > 190 || !command.chars().allMatch(c -> c >= 32 && c <= 126)) {
            throw new IllegalArgumentException("Invalid monitor command");
        }
        var pending = new CompletableFuture<List<String>>();
        synchronized (this) {
            if (closed || response != null || raw != null) throw new IOException("Radio link unavailable");
            response = pending;
            rows.clear();
        }
        try {
            link.write(("!" + command + "\r\n").getBytes(StandardCharsets.US_ASCII));
            return pending.get(5, TimeUnit.SECONDS);
        } catch (ExecutionException ex) {
            if (ex.getCause() instanceof Refusal refusal) throw refusal;
            close();
            throw new IOException(ex.getCause());
        } catch (InterruptedException ex) {
            Thread.currentThread().interrupt();
            close();
            throw new IOException(ex);
        } catch (TimeoutException | IOException ex) {
            // A late @ok has no request ID. Close rather than associate it with the next command.
            close();
            throw new IOException(ex);
        }
    }

    synchronized void receive(byte[] bytes) {
        if (closed) return;
        if (raw != null) {
            raw.accept(bytes);
            return;
        }
        for (byte b : bytes) {
            if (b == '\r' || b == '\n') {
                if (!overflowing && input.size() > 0) line(new String(input.toByteArray(), StandardCharsets.US_ASCII));
                overflowing = false;
                input.reset();
            } else if (input.size() == 512) {
                overflowing = true;
            } else if (!overflowing) {
                input.write(b);
            }
        }
    }

    synchronized boolean lend(Consumer<byte[]> consumer) {
        if (closed || response != null || raw != null) return false;
        raw = consumer;
        input.reset();
        overflowing = false;
        return true;
    }

    synchronized void release() {
        raw = null;
        input.reset();
        overflowing = false;
    }

    void writeRaw(byte[] bytes) throws IOException {
        synchronized (this) {
            if (closed || raw == null) throw new IOException("Radio link unavailable");
        }
        link.write(bytes);
    }

    private void line(String line) {
        if (line.charAt(0) == '~') {
            pictures.accept(line.substring(1));
        } else if (response != null && line.charAt(0) == '@') {
            if (line.equals("@ok")) {
                response.complete(List.copyOf(rows));
                response = null;
            } else if (line.equals("@err") || line.startsWith("@err ")) {
                response.completeExceptionally(new Refusal(line.substring(4).trim()));
                response = null;
            } else if (rows.size() < 256) {
                rows.add(line.substring(1));
            }
        }
    }

    @Override public void close() {
        synchronized (this) {
            if (closed) return;
            closed = true;
            raw = null;
            if (response != null) response.completeExceptionally(new IOException("Radio disconnected"));
            response = null;
        }
        link.close();
    }
}
