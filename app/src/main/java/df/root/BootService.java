package df.root;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Intent;
import android.os.Build;
import android.os.IBinder;

/**
 * Minimal foreground keep-alive for the boot autorun.
 *
 * <p>BootReceiver starts the exploit on a background thread; once onReceive returns, the
 * process has no active component left and drops to cached/empty oom_adj (915). On low-memory
 * devices the post-boot LMK burst (right when the user unlocks and BOOT_COMPLETED arrives) then
 * kills df.root mid-exploit - observed as an lmkd killinfo for df.root a few seconds after the
 * run started, leaving the boot unrooted with only the attempt marker recorded. Running this
 * service in the foreground for the duration of the exploit keeps the process at foreground
 * oom_adj so the run can finish; BootReceiver stops it when the run settles.
 */
public class BootService extends Service {
    private static final String CHANNEL_ID = "dfroot_autorun";
    private static final int NOTIF_ID = 0xdf01;

    @Override
    public void onCreate() {
        super.onCreate();
        NotificationManager nm = getSystemService(NotificationManager.class);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && nm != null) {
            NotificationChannel ch = new NotificationChannel(CHANNEL_ID,
                    "Autorun", NotificationManager.IMPORTANCE_LOW);
            ch.setShowBadge(false);
            nm.createNotificationChannel(ch);
        }
        Notification n = new Notification.Builder(this, CHANNEL_ID)
                .setSmallIcon(R.mipmap.ic_launcher)
                .setContentTitle("DirtyFrag")
                .setContentText("Autorun exploit running")
                .setOngoing(true)
                .build();
        startForeground(NOTIF_ID, n);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        return START_NOT_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
