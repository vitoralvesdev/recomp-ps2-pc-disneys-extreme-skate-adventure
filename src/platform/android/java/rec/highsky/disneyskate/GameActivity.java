package rec.highsky.disneyskate;

import android.app.NativeActivity;
import android.os.Build;
import android.os.Bundle;
import android.util.DisplayMetrics;
import android.view.DisplayCutout;
import android.view.RoundedCorner;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

/** The game's window: the whole screen, without system bars, and the area where controls are safe to touch. */
public final class GameActivity extends NativeActivity {
    static {
        System.loadLibrary("DisneySkateRuntime");
    }

    /** Margins as fractions of the screen, and the largest control unit as a fraction of its height. */
    private static native void nativeSafeArea(float left, float top, float right, float bottom, float maxUnit);

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        View decor = getWindow().getDecorView();
        hideBars();
        decor.setOnApplyWindowInsetsListener((view, insets) -> {
            report(insets);
            return view.onApplyWindowInsets(insets);
        });
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        // The system shows the bars again after dialogs and app switches.
        if (focused) hideBars();
    }

    @SuppressWarnings("deprecation")
    private void hideBars() {
        View decor = getWindow().getDecorView();
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.systemBars());
                controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            decor.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
        }
    }

    @SuppressWarnings("deprecation")
    private void report(WindowInsets insets) {
        DisplayMetrics screen = new DisplayMetrics();
        getWindowManager().getDefaultDisplay().getRealMetrics(screen);
        int left = 0, top = 0, right = 0, bottom = 0;
        DisplayCutout cutout = insets.getDisplayCutout();
        if (cutout != null) {
            left = cutout.getSafeInsetLeft();
            top = cutout.getSafeInsetTop();
            right = cutout.getSafeInsetRight();
            bottom = cutout.getSafeInsetBottom();
        }
        if (Build.VERSION.SDK_INT >= 31) {
            // 30% of the radius clears the curve at 45 degrees.
            int corner = 0;
            for (int position = 0; position < 4; position++) {
                RoundedCorner found = insets.getRoundedCorner(position);
                if (found != null) corner = Math.max(corner, found.getRadius());
            }
            int margin = corner * 3 / 10;
            left = Math.max(left, margin);
            top = Math.max(top, margin);
            right = Math.max(right, margin);
            bottom = Math.max(bottom, margin);
        }
        // A little air on every side: curved edges and the swipe-in gesture zones.
        int air = (int) (10 * screen.density);
        float width = screen.widthPixels, height = screen.heightPixels;
        // Controls keep a thumb-sized scale on tablets: no more than 2.9 inches of height.
        float unit = 2.9f * screen.densityDpi / height;
        nativeSafeArea(Math.max(left, air) / width, Math.max(top, air) / height,
                Math.max(right, air) / width, Math.max(bottom, air) / height, unit);
    }
}
