package com.codex.eduke32;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;

public final class RendererPreferenceReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        GamePreset preset = GamePreset.fromId(intent.getStringExtra("game_preset"));
        RendererMode mode = RendererMode.fromId(intent.getStringExtra("renderer"));
        SharedPreferences settings = context.getSharedPreferences("launcher_settings", Context.MODE_PRIVATE);
        SharedPreferences.Editor edit = settings.edit().putString(preset.rendererKey + "_mode", mode.id);
        String signature = settings.getString("running_game_signature", "");
        String prefix = preset.id + ":";
        if (signature.startsWith(prefix)) {
            int suffix = signature.indexOf(':', prefix.length());
            if (suffix >= 0) edit.putString("running_game_signature", prefix + mode.id + signature.substring(suffix));
        }
        edit.apply();
    }
}
