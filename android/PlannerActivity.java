package in.kubre.houseplanner;

import android.app.NativeActivity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.view.View;
import android.view.WindowInsets;
import android.widget.Toast;

public final class PlannerActivity extends NativeActivity {
    private static final int OPEN_PLAN = 1;
    private volatile Uri selectedPlan;
    private final int[] location = new int[2];

    @Override public void onGlobalLayout() {
        View decor = getWindow().getDecorView();
        View content = findViewById(android.R.id.content);
        WindowInsets bars = decor.getRootWindowInsets();
        if (bars != null && content != null) {
            int left, top, right, bottom;
            if (Build.VERSION.SDK_INT >= 30) {
                Insets safe = bars.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                left = safe.left;
                top = safe.top;
                right = safe.right;
                bottom = safe.bottom;
            } else {
                left = bars.getSystemWindowInsetLeft();
                top = bars.getSystemWindowInsetTop();
                right = bars.getSystemWindowInsetRight();
                bottom = bars.getSystemWindowInsetBottom();
            }
            content.getLocationInWindow(location);
            content.setPadding(Math.max(0, left - location[0]), Math.max(0, top - location[1]),
                Math.max(0, right - (decor.getWidth() - location[0] - content.getWidth())),
                Math.max(0, bottom - (decor.getHeight() - location[1] - content.getHeight())));
        }
        super.onGlobalLayout();
    }

    public void choosePlan() {
        runOnUiThread(() -> {
            Intent picker = new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
            try {
                startActivityForResult(picker, OPEN_PLAN);
            } catch (ActivityNotFoundException error) {
                Toast.makeText(this, "Open Files and share a .house file with House Planner.", Toast.LENGTH_LONG).show();
            }
        });
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == OPEN_PLAN && result == RESULT_OK && data != null) selectedPlan = data.getData();
    }

    public void pulse(int effect) {
        runOnUiThread(() -> getWindow().getDecorView().performHapticFeedback(effect));
    }

    public Uri takePlan() {
        Uri plan = selectedPlan;
        selectedPlan = null;
        return plan;
    }
}
