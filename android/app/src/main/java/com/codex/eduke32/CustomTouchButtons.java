package com.codex.eduke32;

import android.content.Context;
import android.util.AtomicFile;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

final class CustomTouchButtons {
    static final int LIMIT = 12;
    static final int QUICK_SAVE = 19, QUICK_LOAD = 20, SCREENSHOT = 21;

    static void draw(android.graphics.Canvas canvas, android.graphics.Paint paint, ControlArtwork artwork, Button button,
                     float x, float y, float radius, boolean pressed) {
        if (button.binding == null && button.action == 1
                || "Alt_Fire".equalsIgnoreCase(button.binding)) {
            artwork.button(canvas, x, y, radius, ControlArtwork.ALTERNATE_FIRE, pressed);
            return;
        }
        int icon = button.action == SCREENSHOT && button.binding == null ? ControlArtwork.CAMERA
                : (button.binding == null && button.action == 8 || "Previous_Weapon".equalsIgnoreCase(button.binding))
                    ? ControlArtwork.PREVIOUS_WEAPON
                : (button.binding == null && button.action == QUICK_SAVE || "Quick_Save".equalsIgnoreCase(button.binding))
                    ? ControlArtwork.QUICK_SAVE
                : (button.binding == null && button.action == QUICK_LOAD || "Quick_Load".equalsIgnoreCase(button.binding))
                    ? ControlArtwork.QUICK_LOAD : -1;
        if (icon >= 0) {
            artwork.button(canvas, x, y, radius, icon, pressed);
            return;
        }
        int oldColor = paint.getColor();
        float oldSize = paint.getTextSize();
        android.graphics.Paint.Style oldStyle = paint.getStyle();
        android.graphics.Paint.Align oldAlign = paint.getTextAlign();
        paint.setStyle(android.graphics.Paint.Style.FILL);
        paint.setColor(pressed ? 0xCC2967A0 : 0x990D1520);
        canvas.drawCircle(x, y, radius, paint);
        paint.setColor(0xFFF4F6F8);
        paint.setTextAlign(android.graphics.Paint.Align.CENTER);
        paint.setTextSize(radius * .48f);
        String label = button.label();
        float width = paint.measureText(label);
        if (width > radius * 1.7f) paint.setTextSize(paint.getTextSize() * radius * 1.7f / width);
        canvas.drawText(label, x, y - (paint.ascent() + paint.descent()) * .5f, paint);
        paint.setColor(oldColor);
        paint.setTextSize(oldSize);
        paint.setStyle(oldStyle);
        paint.setTextAlign(oldAlign);
    }
    // Order must match the nativeCustomAction table.
    static final String[] LABELS = {
        "Fire", "Alternate fire", "Jump", "Crouch", "Use", "Run", "Kick",
        "Next weapon", "Previous weapon", "Last weapon", "Inventory", "Previous item", "Next item",
        "Medkit", "Jetpack", "Night vision", "Steroids", "Holo Duke", "Map", "Quick save", "Quick load", "Screenshot"
    };

    static final class Button {
        int action;
        String binding;
        float x = .5f, y = .5f, size = 1f;
        Button(int action) { this.action = action; }
        String label() { return binding == null ? (action>=0 && action<LABELS.length ? LABELS[action] : "Unknown") : binding.replace('_', ' '); }
        int resolve(String[] functions) {
            if (binding == null) return action;
            if (functions != null) {
                for (int i = 0; i < functions.length; i++)
                    if (binding.equalsIgnoreCase(functions[i])) return 256 + i;
                String alias = "";
                switch (binding.toLowerCase(java.util.Locale.ROOT)) {
                    case "weapon_fire": alias = "Fire"; break;
                    case "weapon_special_fire": alias = "Alt_Fire"; break;
                    case "inventory_use": alias = "Inventory"; break;
                    case "map_toggle": alias = "Map"; break;
                    default: break;
                }
                if (!alias.isEmpty())
                    for (int i = 0; i < functions.length; i++)
                        if (alias.equalsIgnoreCase(functions[i])) return 256 + i;
            }
            return -1;
        }
    }

    // Exhumed saves campaign progress, not an arbitrary quick-save state.
    // Filter only the runtime overlay; retain the user's global layout.
    static void filterForGame(ArrayList<Button> buttons, GamePreset game) {
        if (game == GamePreset.EXHUMED)
            buttons.removeIf(button -> button.binding == null ? button.action == QUICK_SAVE
                    : "Quick_Save".equalsIgnoreCase(button.binding));
    }

    private static AtomicFile file(Context context) {
        return new AtomicFile(new File(context.getFilesDir(), "custom-touch-buttons.json"));
    }

    static boolean hasSavedLayout(Context context) {
        File base=file(context).getBaseFile();
        return base.isFile()||new File(base.getPath()+".bak").isFile();
    }

    static ArrayList<Button> defaults() {
        ArrayList<Button> buttons = new ArrayList<>();
        Button first = new Button(1);
        first.x = .18124035f;
        first.y = .51296294f;
        first.size = 1f;
        buttons.add(first);
        Button second = new Button(8);
        second.x = .85299003f;
        second.y = .082629636f;
        second.size = 1f;
        buttons.add(second);
        Button quickSave = new Button(QUICK_SAVE);
        quickSave.x = .22155316f;
        quickSave.y = .078f;
        quickSave.size = .79999995f;
        buttons.add(quickSave);
        Button quickLoad = new Button(QUICK_LOAD);
        quickLoad.x = .27974784f;
        quickLoad.y = .078f;
        quickLoad.size = .79999995f;
        buttons.add(quickLoad);
        Button screenshot = new Button(SCREENSHOT);
        screenshot.x = .4179817f;
        screenshot.y = .078f;
        screenshot.size = .79999995f;
        buttons.add(screenshot);
        return buttons;
    }

    static ArrayList<Button> load(Context context) {
        ArrayList<Button> result = new ArrayList<>();
        try {
            JSONArray data = new JSONArray(new String(file(context).readFully(), StandardCharsets.UTF_8));
            for (int i = 0; i < data.length() && result.size() < LIMIT; i++) {
                JSONObject item = data.optJSONObject(i);
                if(item==null) continue;
                int action = item.optInt("action", -1);
                String binding = item.optString("binding", "");
                if (action < 0 || action >= LABELS.length) { if(binding.isEmpty()) continue; action=0; }
                Button button = new Button(action);
                button.binding = binding.isEmpty() ? null : binding;
                button.x = clamp(item.optDouble("x", .5), 0f, 1f, .5f);
                button.y = clamp(item.optDouble("y", .5), 0f, 1f, .5f);
                button.size = clamp(item.optDouble("size", 1), .65f, 1.5f, 1f);
                result.add(button);
            }
        } catch (FileNotFoundException ignored) {
            return defaults();
        } catch (IOException | JSONException error) {
            android.util.Log.w("EDuke32", "Could not read custom touch buttons", error);
        }
        return result;
    }

    private static float clamp(double value, float min, float max, float fallback) {
        return Double.isFinite(value) ? (float)Math.max(min, Math.min(max, value)) : fallback;
    }

    static boolean save(Context context, ArrayList<Button> buttons) {
        AtomicFile file = file(context);
        FileOutputStream output = null;
        try {
            JSONArray data = new JSONArray();
            for (Button button : buttons) {
                data.put(new JSONObject().put("action", button.action).put("binding", button.binding)
                        .put("x", button.x).put("y", button.y).put("size", button.size));
            }
            output = file.startWrite();
            output.write(data.toString().getBytes(StandardCharsets.UTF_8));
            file.finishWrite(output);
            return true;
        } catch (IOException | JSONException error) {
            if (output != null) file.failWrite(output);
            android.util.Log.w("EDuke32", "Could not save custom touch buttons", error);
            return false;
        }
    }
}
