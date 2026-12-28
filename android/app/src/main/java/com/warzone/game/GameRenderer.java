package com.warzone.game;

import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import android.opengl.Matrix;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.nio.ShortBuffer;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class GameRenderer implements GLSurfaceView.Renderer {
    public interface ScoreListener {
        void onScoreChanged(int score, int remaining, boolean finished);
    }

    private static final String VERTEX_SHADER =
            "attribute vec3 aPosition;\n" +
            "attribute vec3 aColor;\n" +
            "uniform mat4 uMVPMatrix;\n" +
            "varying vec3 vColor;\n" +
            "void main() {\n" +
            "    vColor = aColor;\n" +
            "    gl_Position = uMVPMatrix * vec4(aPosition, 1.0);\n" +
            "}\n";

    private static final String FRAGMENT_SHADER =
            "precision mediump float;\n" +
            "varying vec3 vColor;\n" +
            "void main() {\n" +
            "    gl_FragColor = vec4(vColor, 1.0);\n" +
            "}\n";

    private final ScoreListener listener;
    private final float[][] cubePositions = {
            {0.0f, 1.0f, 0.0f},
            {2.0f, 1.0f, -1.0f},
            {-2.0f, 1.0f, -2.0f},
            {3.0f, 1.0f, 2.0f},
            {-3.0f, 1.0f, 1.0f},
    };
    private final boolean[] collected = new boolean[5];
    private final float[] projectionMatrix = new float[16];
    private final float[] viewMatrix = new float[16];
    private final float[] viewProjectionMatrix = new float[16];
    private final float[] modelMatrix = new float[16];
    private final float[] mvpMatrix = new float[16];

    private FloatBuffer positionBuffer;
    private FloatBuffer colorBuffer;
    private ShortBuffer indexBuffer;
    private int program;
    private int positionHandle;
    private int colorHandle;
    private int mvpHandle;
    private float cameraX = 0.0f;
    private float cameraY = 1.0f;
    private float cameraZ = 5.0f;
    private float rotation = 0.0f;
    private int score = 0;
    private int remaining = 5;

    public GameRenderer(ScoreListener listener) {
        this.listener = listener;
        resetGame();
    }

    public synchronized void movePlayer(float dx, float dz) {
        cameraX = clamp(cameraX + dx, -6.0f, 6.0f);
        cameraZ = clamp(cameraZ + dz, -6.0f, 6.0f);
    }

    public synchronized void resetGame() {
        for (int i = 0; i < collected.length; ++i) {
            collected[i] = false;
        }
        cameraX = 0.0f;
        cameraY = 1.0f;
        cameraZ = 5.0f;
        score = 0;
        remaining = cubePositions.length;
        notifyScoreChanged();
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        program = createProgram();
        positionHandle = GLES20.glGetAttribLocation(program, "aPosition");
        colorHandle = GLES20.glGetAttribLocation(program, "aColor");
        mvpHandle = GLES20.glGetUniformLocation(program, "uMVPMatrix");
        createBuffers();
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
        GLES20.glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        GLES20.glViewport(0, 0, width, height);
        float aspect = (float) width / (float) height;
        Matrix.perspectiveM(projectionMatrix, 0, 45.0f, aspect, 0.1f, 100.0f);
    }

    @Override
    public synchronized void onDrawFrame(GL10 gl) {
        updateCollection();
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT | GLES20.GL_DEPTH_BUFFER_BIT);
        Matrix.setLookAtM(viewMatrix, 0, cameraX, cameraY, cameraZ, cameraX, cameraY, cameraZ - 1.0f, 0.0f, 1.0f, 0.0f);
        Matrix.multiplyMM(viewProjectionMatrix, 0, projectionMatrix, 0, viewMatrix, 0);

        GLES20.glUseProgram(program);
        positionBuffer.position(0);
        colorBuffer.position(0);
        indexBuffer.position(0);
        GLES20.glEnableVertexAttribArray(positionHandle);
        GLES20.glVertexAttribPointer(positionHandle, 3, GLES20.GL_FLOAT, false, 0, positionBuffer);
        GLES20.glEnableVertexAttribArray(colorHandle);
        GLES20.glVertexAttribPointer(colorHandle, 3, GLES20.GL_FLOAT, false, 0, colorBuffer);

        rotation += 0.5f;
        if (rotation >= 360.0f) {
            rotation -= 360.0f;
        }

        for (int i = 0; i < cubePositions.length; ++i) {
            if (collected[i]) {
                continue;
            }
            Matrix.setIdentityM(modelMatrix, 0);
            Matrix.translateM(modelMatrix, 0, cubePositions[i][0], cubePositions[i][1], cubePositions[i][2]);
            Matrix.rotateM(modelMatrix, 0, rotation, 0.0f, 1.0f, 0.0f);
            Matrix.multiplyMM(mvpMatrix, 0, viewProjectionMatrix, 0, modelMatrix, 0);
            GLES20.glUniformMatrix4fv(mvpHandle, 1, false, mvpMatrix, 0);
            GLES20.glDrawElements(GLES20.GL_TRIANGLES, 36, GLES20.GL_UNSIGNED_SHORT, indexBuffer);
        }
    }

    private void updateCollection() {
        for (int i = 0; i < cubePositions.length; ++i) {
            if (collected[i]) {
                continue;
            }
            float dx = cubePositions[i][0] - cameraX;
            float dy = cubePositions[i][1] - cameraY;
            float dz = cubePositions[i][2] - cameraZ;
            if (dx * dx + dy * dy + dz * dz < 1.0f) {
                collected[i] = true;
                ++score;
                --remaining;
                notifyScoreChanged();
            }
        }
    }

    private void notifyScoreChanged() {
        if (listener != null) {
            listener.onScoreChanged(score, remaining, remaining == 0);
        }
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }

    private void createBuffers() {
        float[] positions = {
                -0.5f, -0.5f, 0.5f,
                0.5f, -0.5f, 0.5f,
                0.5f, 0.5f, 0.5f,
                -0.5f, 0.5f, 0.5f,
                -0.5f, -0.5f, -0.5f,
                0.5f, -0.5f, -0.5f,
                0.5f, 0.5f, -0.5f,
                -0.5f, 0.5f, -0.5f,
        };
        float[] colors = {
                1.0f, 0.2f, 0.2f,
                0.2f, 1.0f, 0.2f,
                0.2f, 0.4f, 1.0f,
                1.0f, 1.0f, 0.2f,
                1.0f, 0.2f, 1.0f,
                0.2f, 1.0f, 1.0f,
                1.0f, 1.0f, 1.0f,
                0.5f, 0.5f, 0.5f,
        };
        short[] indices = {
                0, 1, 2, 0, 2, 3,
                5, 4, 7, 5, 7, 6,
                4, 0, 3, 4, 3, 7,
                1, 5, 6, 1, 6, 2,
                3, 2, 6, 3, 6, 7,
                4, 5, 1, 4, 1, 0,
        };

        positionBuffer = ByteBuffer.allocateDirect(positions.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
        positionBuffer.put(positions);
        positionBuffer.position(0);
        colorBuffer = ByteBuffer.allocateDirect(colors.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
        colorBuffer.put(colors);
        colorBuffer.position(0);
        indexBuffer = ByteBuffer.allocateDirect(indices.length * 2).order(ByteOrder.nativeOrder()).asShortBuffer();
        indexBuffer.put(indices);
        indexBuffer.position(0);
    }

    private static int createProgram() {
        int vertexShader = loadShader(GLES20.GL_VERTEX_SHADER, VERTEX_SHADER);
        int fragmentShader = loadShader(GLES20.GL_FRAGMENT_SHADER, FRAGMENT_SHADER);
        int program = GLES20.glCreateProgram();
        GLES20.glAttachShader(program, vertexShader);
        GLES20.glAttachShader(program, fragmentShader);
        GLES20.glLinkProgram(program);
        int[] linkStatus = new int[1];
        GLES20.glGetProgramiv(program, GLES20.GL_LINK_STATUS, linkStatus, 0);
        GLES20.glDeleteShader(vertexShader);
        GLES20.glDeleteShader(fragmentShader);
        if (linkStatus[0] == 0) {
            String log = GLES20.glGetProgramInfoLog(program);
            GLES20.glDeleteProgram(program);
            throw new RuntimeException("OpenGL ES link failed: " + log);
        }
        return program;
    }

    private static int loadShader(int type, String source) {
        int shader = GLES20.glCreateShader(type);
        GLES20.glShaderSource(shader, source);
        GLES20.glCompileShader(shader);
        int[] compiled = new int[1];
        GLES20.glGetShaderiv(shader, GLES20.GL_COMPILE_STATUS, compiled, 0);
        if (compiled[0] == 0) {
            String log = GLES20.glGetShaderInfoLog(shader);
            GLES20.glDeleteShader(shader);
            throw new RuntimeException("OpenGL ES shader failed: " + log);
        }
        return shader;
    }
}
