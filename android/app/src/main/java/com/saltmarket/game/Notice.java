package com.saltmarket.game;

import android.app.Activity;
import android.widget.Toast;

// Shows a plain message from native code on the interface thread. Used when the phone cannot run the game.
public final class Notice {
    private Notice() {}

    public static void show(final Activity activity, final String text) {
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Toast.makeText(activity, text, Toast.LENGTH_LONG).show();
            }
        });
    }
}
