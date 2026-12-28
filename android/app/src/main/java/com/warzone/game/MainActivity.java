package com.warzone.game;

import android.app.Activity;
import android.graphics.Color;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

public class MainActivity extends Activity {
    private GLSurfaceView glSurfaceView;
    private GameRenderer renderer;
    private float lastTouchX;
    private float lastPointerDistance;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        FrameLayout layout = new FrameLayout(this);

        final TextView scoreView = new TextView(this);
        scoreView.setTextColor(Color.WHITE);
        scoreView.setTextSize(20);
        scoreView.setBackgroundColor(Color.argb(128, 0, 0, 0));
        FrameLayout.LayoutParams scoreParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT);
        scoreParams.gravity = Gravity.TOP | Gravity.LEFT;
        scoreParams.setMargins(16, 16, 0, 0);
        scoreView.setLayoutParams(scoreParams);

        final TextView fovView = new TextView(this);
        fovView.setTextColor(Color.WHITE);
        fovView.setTextSize(20);
        fovView.setBackgroundColor(Color.argb(128, 0, 0, 0));
        fovView.setText("FOV: 60");
        FrameLayout.LayoutParams fovParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT);
        fovParams.gravity = Gravity.TOP | Gravity.RIGHT;
        fovParams.setMargins(0, 16, 16, 0);
        fovView.setLayoutParams(fovParams);

        renderer = new GameRenderer(this, new GameRenderer.ScoreListener() {
            @Override
            public void onScoreChanged(int score, int remaining, boolean finished, int wanted) {
                runOnUiThread(() -> scoreView.setText(
                        "Score: " + score + " | Left: " + remaining + " | Wanted: " + wanted + (finished ? " | YOU WIN" : "")));
            }
        });

        glSurfaceView = new GLSurfaceView(this);
        glSurfaceView.setEGLContextClientVersion(2);
        glSurfaceView.setRenderer(renderer);
        glSurfaceView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        glSurfaceView.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    lastTouchX = event.getX();
                    return true;
                case MotionEvent.ACTION_POINTER_DOWN:
                    if (event.getPointerCount() >= 2) {
                        lastPointerDistance = pointerDistance(event);
                    }
                    return true;
                case MotionEvent.ACTION_MOVE:
                    if (event.getPointerCount() >= 2) {
                        float distance = pointerDistance(event);
                        if (lastPointerDistance > 0.0f) {
                            renderer.adjustFov((lastPointerDistance - distance) * 0.1f);
                            fovView.setText("FOV: " + (int) renderer.getFov());
                        }
                        lastPointerDistance = distance;
                    } else {
                        float dx = event.getX() - lastTouchX;
                        lastTouchX = event.getX();
                        renderer.rotateCamera(dx * 0.01f);
                    }
                    return true;
                case MotionEvent.ACTION_POINTER_UP:
                    if (event.getPointerCount() <= 2) {
                        lastPointerDistance = 0.0f;
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                    lastPointerDistance = 0.0f;
                    return true;
                default:
                    return false;
            }
        });
        layout.addView(glSurfaceView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
        layout.addView(scoreView);
        layout.addView(fovView);

        LinearLayout controls = new LinearLayout(this);
        controls.setOrientation(LinearLayout.HORIZONTAL);
        controls.setGravity(Gravity.CENTER);
        controls.addView(createMoveButton("←", 0.0f, -1.0f));
        controls.addView(createMoveButton("↑", 1.0f, 0.0f));
        controls.addView(createMoveButton("↓", -1.0f, 0.0f));
        controls.addView(createMoveButton("→", 0.0f, 1.0f));
        controls.addView(createButton("+", v -> {
            renderer.adjustFov(5.0f);
            fovView.setText("FOV: " + (int) renderer.getFov());
        }));
        controls.addView(createButton("-", v -> {
            renderer.adjustFov(-5.0f);
            fovView.setText("FOV: " + (int) renderer.getFov());
        }));

        FrameLayout.LayoutParams controlsParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM);
        layout.addView(controls, controlsParams);

        LinearLayout sideControls = new LinearLayout(this);
        sideControls.setOrientation(LinearLayout.VERTICAL);
        sideControls.addView(createButton("CAR", v -> renderer.toggleCar()));
        sideControls.addView(createButton("↻", v -> renderer.resetGame()));
        FrameLayout.LayoutParams sideParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.RIGHT | Gravity.CENTER_VERTICAL);
        layout.addView(sideControls, sideParams);
        setContentView(layout);
    }

    private float pointerDistance(MotionEvent event) {
        float dx = event.getX(0) - event.getX(1);
        float dy = event.getY(0) - event.getY(1);
        return (float) Math.sqrt(dx * dx + dy * dy);
    }

    private Button createMoveButton(String text, float forward, float right) {
        Button button = createBaseButton(text);
        button.setOnTouchListener((v, event) -> {
            switch (event.getAction()) {
                case MotionEvent.ACTION_DOWN:
                    renderer.setMoveInput(forward, right);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    renderer.setMoveInput(0.0f, 0.0f);
                    return true;
                default:
                    return false;
            }
        });
        return button;
    }

    private Button createButton(String text, View.OnClickListener listener) {
        Button button = createBaseButton(text);
        button.setOnClickListener(listener);
        return button;
    }

    private Button createBaseButton(String text) {
        Button button = new Button(this);
        button.setText(text);
        button.setTextSize(18);
        button.setLayoutParams(new LinearLayout.LayoutParams(
                0,
                LinearLayout.LayoutParams.WRAP_CONTENT,
                1.0f));
        return button;
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (glSurfaceView != null) {
            glSurfaceView.onResume();
        }
    }

    @Override
    protected void onPause() {
        if (renderer != null) {
            renderer.setMoveInput(0.0f, 0.0f);
        }
        super.onPause();
        if (glSurfaceView != null) {
            glSurfaceView.onPause();
        }
    }
}
