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

    private volatile boolean renderLoopRunning = false;
    private volatile boolean presentationStarted = false;
    private volatile boolean activityResumed = false;

    private Thread renderThread;
    private Surface currentSurface;
    private TextView textView;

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

        textView = new TextView(this);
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
                    currentSurface = holder.getSurface();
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

                    if (renderThread != null && sizeChanged) {
                        stopRenderLoop();
                    }

                    currentSurface = holder.getSurface();
                    presentationWidth = width;
                    presentationHeight = height;

                    if (activityResumed && !renderLoopRunning && currentSurface.isValid()) {
                        startRenderLoop(currentSurface);
                    }
                }

                @Override
                public void surfaceDestroyed(SurfaceHolder holder) {
                    stopRenderLoop();

                    currentSurface = null;
                    presentationWidth = -1;
                    presentationHeight = -1;
                }
            }
        );
    }

    private void startRenderLoop(Surface surface) {
        if (renderLoopRunning || surface == null || !surface.isValid()) {
            return;
        }

        renderLoopRunning = true;

        renderThread = new Thread(() -> {
            boolean initialized = false;
            boolean renderFailed = false;

            try {
                initialized = nativeStartPresentation(surface);
                presentationStarted = initialized;
                renderFailed = !initialized;
                final boolean startSucceeded = initialized;

                runOnUiThread(() ->
                    updatePresentationStatus(startSucceeded)
                );

                while (initialized && renderLoopRunning) {
                    if (!nativeRenderFrame()) {
                        initialized = false;
                        presentationStarted = false;
                        renderFailed = true;
                        break;
                    }

                    try {
                        Thread.sleep(16);
                    } catch (InterruptedException e) {
                        Thread.currentThread().interrupt();
                        break;
                    }
                }
            } finally {
                renderLoopRunning = false;
                final boolean finalStatus = !renderFailed && presentationStarted;
                nativeStopPresentation();
                presentationStarted = false;

                runOnUiThread(() ->
                    updatePresentationStatus(finalStatus)
                );

                if (renderThread == Thread.currentThread()) {
                    renderThread = null;
                }
            }
        }, "VulkanRenderThread");

        renderThread.start();
    }

    private void stopRenderLoop() {
        renderLoopRunning = false;

        Thread thread = renderThread;

        if (thread != null && thread != Thread.currentThread()) {
            thread.interrupt();

            try {
                thread.join();
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        }

        renderThread = null;
        presentationStarted = false;
    }

    private void updatePresentationStatus(boolean success) {
        if (textView == null) {
            return;
        }

        textView.setText(
            diagnosticResult
            + "\n\n[VULKAN PRESENTATION TEST]\n"
            + (success
                ? "Surface Presentation: PASS"
                : "Surface Presentation: STOPPED / FAIL")
            + "\nRendering Mode: Continuous Render Loop"
        );
    }

    @Override
    protected void onPause() {
        activityResumed = false;
        stopRenderLoop();
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        activityResumed = true;

        if (currentSurface != null && currentSurface.isValid()) {
            startRenderLoop(currentSurface);
        }
    }

    @Override
    protected void onDestroy() {
        stopRenderLoop();
        super.onDestroy();
    }
}
