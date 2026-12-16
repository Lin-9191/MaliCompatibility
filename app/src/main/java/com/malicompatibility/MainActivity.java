package com.malicompatibility;

import android.app.Activity;
import android.os.Bundle;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

public class MainActivity extends Activity {

    static {
        System.loadLibrary("mali_diagnostics");
    }

    public native String getGpuInfo();
    public native boolean nativeStartPresentation(Surface surface);
    public native boolean nativeRenderFrame();
    public native void nativeStopPresentation();

    private boolean presentationStarted = false;
    private String diagnosticResult = "";
    private int presentationWidth = -1;
    private int presentationHeight = -1;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);

        SurfaceView surfaceView = new SurfaceView(this);

        int surfaceHeight = (int) (280 * getResources()
                .getDisplayMetrics().density);

        layout.addView(
            surfaceView,
            new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                surfaceHeight
            )
        );

        TextView textView = new TextView(this);
        textView.setTextSize(18);
        textView.setPadding(32, 32, 32, 32);
        textView.setTextIsSelectable(true);

        try {
            diagnosticResult = getGpuInfo();
            textView.setText(diagnosticResult);
        } catch (Exception e) {
            diagnosticResult = "GPU detection error: " + e.getMessage();
            textView.setText(diagnosticResult);
        }

        ScrollView scrollView = new ScrollView(this);
        scrollView.addView(textView);

        layout.addView(
            scrollView,
            new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                0,
                1
            )
        );

        setContentView(layout);

        surfaceView.getHolder().addCallback(
            new SurfaceHolder.Callback() {
                @Override
                public void surfaceCreated(SurfaceHolder holder) {
                }

                @Override
                public void surfaceChanged(
                    SurfaceHolder holder,
                    int format,
                    int width,
                    int height
                ) {
                    boolean sizeChanged =
                        width != presentationWidth ||
                        height != presentationHeight;

                    if (presentationStarted && sizeChanged) {
                        nativeStopPresentation();
                        presentationStarted = false;
                    }

                    if (!presentationStarted) {
                        presentationStarted =
                            nativeStartPresentation(holder.getSurface());
                    }

                    presentationWidth = width;
                    presentationHeight = height;

                    textView.setText(
                        diagnosticResult
                        + "\n\n[VULKAN PRESENTATION TEST]\n"
                        + (presentationStarted
                            ? "Surface Presentation: PASS"
                            : "Surface Presentation: FAIL")
                    );
                }

                @Override
                public void surfaceDestroyed(SurfaceHolder holder) {
                    if (presentationStarted) {
                        nativeStopPresentation();
                        presentationStarted = false;
                    }

                    presentationWidth = -1;
                    presentationHeight = -1;
                }
            }
        );
    }
}
