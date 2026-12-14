package pl.kosonowski.sq3a.radio;

import android.hardware.usb.UsbManager;

import com.hoho.android.usbserial.driver.UsbSerialPort;
import com.hoho.android.usbserial.util.SerialInputOutputManager;

import java.io.IOException;
import java.util.function.Consumer;

final class UsbRadio implements RadioSession.Link {
    private final UsbSerialPort port;
    private SerialInputOutputManager reader;
    private boolean closed;

    UsbRadio(UsbSerialPort port) { this.port = port; }

    synchronized void open(UsbManager manager, Consumer<byte[]> input, Runnable disconnected) throws IOException {
        if (closed) throw new IOException("USB connection cancelled");
        var connection = manager.openDevice(port.getDriver().getDevice());
        if (connection == null) throw new IOException("USB permission missing");
        try {
            port.open(connection);
            port.setParameters(115200, 8, UsbSerialPort.STOPBITS_1, UsbSerialPort.PARITY_NONE);
            try { port.setDTR(false); port.setRTS(false); } catch (UnsupportedOperationException ignored) {}
            reader = new SerialInputOutputManager(port, new SerialInputOutputManager.Listener() {
                @Override public void onNewData(byte[] data) { input.accept(data); }
                @Override public void onRunError(Exception error) { disconnected.run(); }
            });
            reader.start();
        } catch (IOException | RuntimeException error) {
            connection.close();
            throw error;
        }
    }

    @Override public void write(byte[] bytes) throws IOException { port.write(bytes, 2000); }

    @Override public synchronized void close() {
        if (closed) return;
        closed = true;
        if (reader != null) reader.stop();
        try { if (port.isOpen()) port.close(); } catch (IOException ignored) { /* device already unplugged */ }
    }
}
