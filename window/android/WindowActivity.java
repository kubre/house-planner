package window;

import android.app.NativeActivity;
import android.content.Intent;

public final class WindowActivity extends NativeActivity {
    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (result == RESULT_OK && data != null) setIntent(data);
    }

    @Override protected void onNewIntent(Intent intent) {
        setIntent(intent);
    }
}
