package org.hiigara.android;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.lang.ref.WeakReference;

/** A compact, keyboard/mouse-friendly Homeworld-style game-data launcher. */
public final class LauncherActivity extends Activity {
    private static final int PICK_GAME_FOLDER = 2;

    private static final int BLACK = Color.BLACK;
    private static final int GOLD = Color.rgb(226, 195, 76);
    private static final int PALE_GOLD = Color.rgb(255, 225, 142);
    private static final int PALE_BLUE = Color.rgb(191, 216, 232);
    private static final int ERROR = Color.rgb(255, 173, 157);

    // Importing survives launcher recreation while the document provider is open.
    private static volatile boolean importing;
    private static volatile String importError;
    private static WeakReference<LauncherActivity> visible = new WeakReference<>(null);

    private Button primaryButton;
    private TextView status;
    private boolean gameStarting;

    private int dp(float amount) {
        return Math.round(amount * getResources().getDisplayMetrics().density);
    }

    private static GradientDrawable bluePanel(int strokeWidth, int strokeColor) {
        GradientDrawable background = new GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{Color.rgb(12, 48, 88), Color.rgb(5, 23, 48)});
        background.setCornerRadius(0);
        background.setStroke(strokeWidth, strokeColor);
        return background;
    }

    private TextView text(String value, int sizeSp, int color, boolean heavy) {
        TextView label = new TextView(this);
        label.setText(value);
        label.setTextColor(color);
        label.setTextSize(TypedValue.COMPLEX_UNIT_SP, sizeSp);
        label.setTypeface(Typeface.create("sans-serif-condensed", heavy ? Typeface.BOLD : Typeface.NORMAL));
        label.setGravity(Gravity.CENTER);
        return label;
    }

    @SuppressLint("SetTextI18n")
    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        FrameLayout outer = new FrameLayout(this);
        outer.setBackgroundColor(BLACK);

        ScrollView scroller = new ScrollView(this);
        scroller.setFillViewport(true);
        scroller.setVerticalScrollBarEnabled(false);
        outer.addView(scroller, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));

        LinearLayout stage = new LinearLayout(this);
        stage.setOrientation(LinearLayout.VERTICAL);
        stage.setGravity(Gravity.CENTER);
        stage.setPadding(dp(18), dp(18), dp(18), dp(18));
        scroller.addView(stage, new ScrollView.LayoutParams(
                ScrollView.LayoutParams.MATCH_PARENT, ScrollView.LayoutParams.MATCH_PARENT));

        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setGravity(Gravity.CENTER_HORIZONTAL);
        panel.setPadding(dp(22), dp(28), dp(22), dp(22));
        panel.setBackground(bluePanel(dp(2), GOLD));
        int availableWidth = getResources().getDisplayMetrics().widthPixels - dp(36);
        int panelWidth = Math.min(dp(620), availableWidth);
        stage.addView(panel, new LinearLayout.LayoutParams(
                panelWidth, LinearLayout.LayoutParams.WRAP_CONTENT));

        TextView title = text("HomeworldSDL: Hiigara", 27, PALE_GOLD, true);
        title.setLetterSpacing(0.035f);
        panel.addView(title, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        View separator = new View(this);
        separator.setBackgroundColor(GOLD);
        LinearLayout.LayoutParams separatorLayout = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(1));
        separatorLayout.topMargin = dp(18);
        separatorLayout.bottomMargin = dp(20);
        panel.addView(separator, separatorLayout);

        TextView guidance = text(
                "Select the folder containing your original game files. " +
                "The Movies folder will be included automatically.",
                15, PALE_BLUE, false);
        guidance.setLineSpacing(dp(2), 1f);
        panel.addView(guidance, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        primaryButton = new Button(this);
        primaryButton.setAllCaps(false);
        primaryButton.setTextColor(PALE_GOLD);
        primaryButton.setTextSize(TypedValue.COMPLEX_UNIT_SP, 17);
        primaryButton.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        primaryButton.setLetterSpacing(0.04f);
        primaryButton.setMinHeight(dp(54));
        primaryButton.setPadding(dp(12), dp(10), dp(12), dp(10));
        // Set the drawable rather than a theme tint so Material cannot recolor it.
        primaryButton.setBackground(bluePanel(dp(1), GOLD));
        primaryButton.setOnClickListener(view -> {
            if (importing) return;
            if (GameData.ready(this)) {
                launchGame();
            } else {
                chooseGameFolder();
            }
        });
        // One visible button: once installed it launches the game; a long press
        // lets players replace the data folder without clearing app storage.
        primaryButton.setOnLongClickListener(view -> {
            if (importing) return true;
            chooseGameFolder();
            return true;
        });
        LinearLayout.LayoutParams buttonLayout = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        buttonLayout.topMargin = dp(24);
        panel.addView(primaryButton, buttonLayout);

        status = text("", 13, PALE_BLUE, false);
        status.setMinHeight(dp(35));
        LinearLayout.LayoutParams statusLayout = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        statusLayout.topMargin = dp(14);
        panel.addView(status, statusLayout);

        setContentView(outer);
        updateControls(importError);
    }

    private void chooseGameFolder() {
        // A SAF tree grant provides access to sibling Movies/ as well as the
        // archives. Individual-file picker URIs cannot enumerate siblings.
        Intent picker = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        startActivityForResult(picker, PICK_GAME_FOLDER);
    }

    private void launchGame() {
        if (gameStarting || importing || !GameData.ready(this)) return;
        gameStarting = true;
        startActivity(new Intent(this, GameActivity.class)
                .putExtra(GameActivity.EXTRA_GAME_DATA,
                        GameData.activeDirectory(this).getAbsolutePath()));
    }

    @Override
    protected void onResume() {
        super.onResume();
        visible = new WeakReference<>(this);
        gameStarting = false;
        updateControls(importError);
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (visible.get() == this) visible.clear();
    }

    @Override
    protected void onActivityResult(int request, int result, Intent selection) {
        super.onActivityResult(request, result, selection);
        if (request != PICK_GAME_FOLDER || result != RESULT_OK || selection == null
                || selection.getData() == null || importing) return;

        Uri folder = selection.getData();
        importError = null;
        importing = true;
        updateControls(null);

        android.content.Context app = getApplicationContext();
        new Thread(() -> {
            String error = null;
            try {
                GameData.importGameFolder(app, folder);
            } catch (Exception failure) {
                error = failure.getMessage();
                if (error == null) error = "Could not import game files.";
            }
            String outcome = error;
            runOnUiThread(() -> {
                importing = false;
                importError = outcome;
                LauncherActivity current = visible.get();
                if (current != null) {
                    current.updateControls(outcome);
                    if (outcome == null) current.launchGame();
                }
            });
        }, "Hiigara data import").start();
    }

    @SuppressLint("SetTextI18n")
    private void updateControls(String error) {
        if (primaryButton == null || status == null) return;
        boolean ready = GameData.ready(this);
        primaryButton.setEnabled(!importing);
        primaryButton.setAlpha(importing ? 0.60f : 1f);
        primaryButton.setText(ready ? "Launch Hiigara" : "Choose game data location");
        primaryButton.setContentDescription(ready
                ? "Launch Hiigara. Press and hold to choose a different game data folder."
                : "Choose game data location");
        status.setTextColor(error == null ? PALE_BLUE : ERROR);
        if (importing) {
            status.setText("Importing game data and Movies…");
        } else if (error != null) {
            status.setText("Import failed: " + error);
        } else if (ready) {
            status.setText("Game data ready · Movies: "
                    + (GameData.hasMovies(this) ? "found" : "not found")
                    + ". Hold the button to change data location.");
        } else {
            status.setText("Original Homeworld data files are required.");
        }
    }
}
