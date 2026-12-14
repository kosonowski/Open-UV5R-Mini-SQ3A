package pl.kosonowski.sq3a.radio;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;

/** An explicit, private target for the USB permission PendingIntent. */
public final class UsbPermissionReceiver extends BroadcastReceiver {
    static final String RESULT = "usbPermissionResult";

    @Override public void onReceive(Context context, Intent intent) {
        Messenger receiver;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) receiver = intent.getParcelableExtra(RESULT, Messenger.class);
        else receiver = intent.getParcelableExtra(RESULT);
        if (receiver != null) {
            try { receiver.send(Message.obtain(null, 0)); } catch (RemoteException ignored) { /* activity closed */ }
        }
    }
}
