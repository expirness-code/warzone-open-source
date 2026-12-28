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
            "uniform mat4 uMVPMatrix;\n" +
            "uniform vec3 uColor;\n" +
            "varying vec3 vColor;\n" +
            "void main() {\n" +
            "    vColor = uColor;\n" +
            "    gl_Position = uMVPMatrix * vec4(aPosition, 1.0);\n" +
            "}\n";

    private static final String FRAGMENT_SHADER =
            "precision mediump float;\n" +
            "varying vec3 vColor;\n" +
            "void main() {\n" +
            "    gl_FragColor = vec4(vColor, 1.0);\n" +
            "}\n";

    private static final String SKY_VERTEX_SHADER =
            "attribute vec2 aPosition;\n" +
            "varying vec2 vPos;\n" +
            "void main() {\n" +
            "    vPos = aPosition;\n" +
            "    gl_Position = vec4(aPosition, 0.0, 1.0);\n" +
            "}\n";

    private static final String SKY_FRAGMENT_SHADER =
            "precision mediump float;\n" +
            "varying vec2 vPos;\n" +
            "void main() {\n" +
            "    float t = clamp(vPos.y * 0.5 + 0.5, 0.0, 1.0);\n" +
            "    vec3 bottom = vec3(0.75, 0.85, 1.0);\n" +
            "    vec3 top = vec3(0.2, 0.5, 1.0);\n" +
            "    gl_FragColor = vec4(mix(bottom, top, t), 1.0);\n" +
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
    private final float[][] npcBases = {
            {4.0f, 0.0f},
            {-4.0f, 0.0f},
            {0.0f, -3.0f},
            {3.0f, 3.0f},
            {-3.0f, 3.0f},
    };
    private final float[][] npcColors = {
            {0.8f, 0.2f, 0.2f},
            {0.2f, 0.4f, 0.8f},
            {0.8f, 0.8f, 0.2f},
            {0.6f, 0.2f, 0.8f},
            {0.2f, 0.8f, 0.6f},
    };
    private final float[] projectionMatrix = new float[16];
    private final float[] viewMatrix = new float[16];
    private final float[] viewProjectionMatrix = new float[16];
    private final float[] modelMatrix = new float[16];
    private final float[] mvpMatrix = new float[16];

    private FloatBuffer positionBuffer;
    private ShortBuffer indexBuffer;
    private FloatBuffer skyBuffer;
    private int worldProgram;
    private int skyProgram;
    private int positionHandle;
    private int colorHandle;
    private int mvpHandle;
    private int skyPositionHandle;
    private float cameraX = 0.0f;
    private float cameraY = 1.0f;
    private float cameraZ = 5.0f;
    private float yaw = 0.0f;
    private float moveForward = 0.0f;
    private float moveRight = 0.0f;
    private float velocityX = 0.0f;
    private float velocityZ = 0.0f;
    private float walkPhase = 0.0f;
    private float rotation = 0.0f;
    private float npcTime = 0.0f;
    private float fov = 60.0f;
    private float aspectRatio = 16.0f / 9.0f;
    private long lastFrameTimeNanos = 0L;
    private int score = 0;
    private int remaining = 5;

    public GameRenderer(ScoreListener listener) {
        this.listener = listener;
        resetGame();
    }

    public synchronized void setMoveInput(float forward, float right) {
        moveForward = forward;
        moveRight = right;
    }

    public synchronized void rotateCamera(float deltaYaw) {
        yaw += deltaYaw;
    }

    public synchronized void adjustFov(float delta) {
        fov = clamp(fov + delta, 30.0f, 90.0f);
        updateProjection();
    }

    public synchronized float getFov() {
        return fov;
    }

    public synchronized void resetGame() {
        for (int i = 0; i < collected.length; ++i) {
            collected[i] = false;
        }
        cameraX = 0.0f;
        cameraY = 1.0f;
        cameraZ = 5.0f;
        yaw = 0.0f;
        moveForward = 0.0f;
        moveRight = 0.0f;
        velocityX = 0.0f;
        velocityZ = 0.0f;
        walkPhase = 0.0f;
        npcTime = 0.0f;
        lastFrameTimeNanos = 0L;
        score = 0;
        remaining = cubePositions.length;
        notifyScoreChanged();
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        worldProgram = createProgram(VERTEX_SHADER, FRAGMENT_SHADER);
        positionHandle = GLES20.glGetAttribLocation(worldProgram, "aPosition");
        colorHandle = GLES20.glGetUniformLocation(worldProgram, "uColor");
        mvpHandle = GLES20.glGetUniformLocation(worldProgram, "uMVPMatrix");
        skyProgram = createProgram(SKY_VERTEX_SHADER, SKY_FRAGMENT_SHADER);
        skyPositionHandle = GLES20.glGetAttribLocation(skyProgram, "aPosition");
        createBuffers();
        createSkyBuffer();
        updateProjection();
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
        GLES20.glClearColor(0.4f, 0.7f, 1.0f, 1.0f);
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        GLES20.glViewport(0, 0, width, height);
        aspectRatio = (float) width / (float) height;
        updateProjection();
    }

    @Override
    public synchronized void onDrawFrame(GL10 gl) {
        long now = System.nanoTime();
        float deltaTime = lastFrameTimeNanos == 0L ? 0.016f : (now - lastFrameTimeNanos) / 1_000_000_000.0f;
        lastFrameTimeNanos = now;
        if (deltaTime > 0.1f) {
            deltaTime = 0.1f;
        }

        updateMovement(deltaTime);
        updateNpcs(deltaTime);
        updateCollection();
        rotation += deltaTime * 30.0f;
        if (rotation >= 360.0f) {
            rotation -= 360.0f;
        }

        drawSky();
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
        GLES20.glUseProgram(worldProgram);
        positionBuffer.position(0);
        indexBuffer.position(0);
        GLES20.glEnableVertexAttribArray(positionHandle);
        GLES20.glVertexAttribPointer(positionHandle, 3, GLES20.GL_FLOAT, false, 0, positionBuffer);

        float cameraDistance = 4.0f;
        float renderX = cameraX - (float) Math.sin(yaw) * cameraDistance;
        float renderZ = cameraZ + (float) Math.cos(yaw) * cameraDistance;
        Matrix.setLookAtM(
                viewMatrix, 0,
                renderX, 2.5f, renderZ,
                cameraX, 1.2f, cameraZ,
                0.0f, 1.0f, 0.0f);
        Matrix.multiplyMM(viewProjectionMatrix, 0, projectionMatrix, 0, viewMatrix, 0);

        drawWorld();
        drawCharacters();
        drawCollectibles();
    }

    private void updateProjection() {
        Matrix.perspectiveM(projectionMatrix, 0, fov, aspectRatio, 0.1f, 100.0f);
    }

    private void updateMovement(float deltaTime) {
        float forwardX = (float) Math.sin(yaw);
        float forwardZ = -(float) Math.cos(yaw);
        float rightX = (float) Math.cos(yaw);
        float rightZ = (float) Math.sin(yaw);
        float targetVelocityX = (forwardX * moveForward + rightX * moveRight) * 3.0f;
        float targetVelocityZ = (forwardZ * moveForward + rightZ * moveRight) * 3.0f;
        float smoothing = 1.0f - (float) Math.exp(-10.0f * deltaTime);
        velocityX += (targetVelocityX - velocityX) * smoothing;
        velocityZ += (targetVelocityZ - velocityZ) * smoothing;

        float newX = clamp(cameraX + velocityX * deltaTime, -6.0f, 6.0f);
        float newZ = clamp(cameraZ + velocityZ * deltaTime, -6.0f, 6.0f);
        newX = resolveCollisions(newX, newZ, true);
        newZ = resolveCollisions(newX, newZ, false);
        cameraX = newX;
        cameraZ = newZ;

        float speed = (float) Math.sqrt(velocityX * velocityX + velocityZ * velocityZ);
        if (speed > 0.1f) {
            walkPhase += deltaTime * 10.0f * speed / 3.0f;
            cameraY = 1.0f + (float) Math.sin(walkPhase) * 0.05f * (speed / 3.0f);
        } else {
            cameraY = 1.0f;
        }
    }

    private float resolveCollisions(float x, float z, boolean useX) {
        float[] obstacleX = {-4.0f, 4.0f, -5.0f, 5.0f, 2.0f, -2.0f, 5.0f};
        float[] obstacleZ = {-3.0f, -4.0f, 3.0f, 2.0f, 3.0f, -4.0f, -1.0f};
        float[] radii = {0.7f, 0.7f, 0.7f, 0.7f, 0.5f, 0.5f, 0.5f};
        float result = useX ? x : z;
        for (int i = 0; i < obstacleX.length; ++i) {
            float dx = x - obstacleX[i];
            float dz = z - obstacleZ[i];
            float distanceSquared = dx * dx + dz * dz;
            float radius = radii[i];
            if (distanceSquared < radius * radius) {
                float distance = (float) Math.sqrt(Math.max(distanceSquared, 0.0001f));
                float push = (radius - distance) / distance;
                if (useX) {
                    result = x + dx * push;
                } else {
                    result = z + dz * push;
                }
            }
        }
        return clamp(result, -6.0f, 6.0f);
    }

    private void updateNpcs(float deltaTime) {
        npcTime += deltaTime;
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

    private void drawSky() {
        GLES20.glDisable(GLES20.GL_DEPTH_TEST);
        GLES20.glDepthMask(false);
        GLES20.glUseProgram(skyProgram);
        skyBuffer.position(0);
        GLES20.glEnableVertexAttribArray(skyPositionHandle);
        GLES20.glVertexAttribPointer(skyPositionHandle, 2, GLES20.GL_FLOAT, false, 0, skyBuffer);
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
        GLES20.glDisableVertexAttribArray(skyPositionHandle);
        GLES20.glDepthMask(true);
    }

    private void drawWorld() {
        drawCube(0.0f, -0.1f, 0.0f, 20.0f, 0.2f, 20.0f, 0.0f, 0.25f, 0.55f, 0.2f);
        drawCube(0.0f, 0.02f, 0.0f, 2.0f, 0.04f, 12.0f, 0.0f, 0.45f, 0.45f, 0.45f);

        drawTree(-4.0f, -3.0f);
        drawTree(4.0f, -4.0f);
        drawTree(-5.0f, 3.0f);
        drawTree(5.0f, 2.0f);
        drawRock(2.0f, 3.0f);
        drawRock(-2.0f, -4.0f);
        drawRock(5.0f, -1.0f);

        for (int i = -6; i <= 6; i += 2) {
            drawCube(i, 0.4f, -6.0f, 0.15f, 0.8f, 0.15f, 0.0f, 0.6f, 0.4f, 0.2f);
            drawCube(i, 0.4f, 6.0f, 0.15f, 0.8f, 0.15f, 0.0f, 0.6f, 0.4f, 0.2f);
        }

        drawCube(8.0f, 8.0f, -10.0f, 1.5f, 1.5f, 1.5f, 0.0f, 1.0f, 0.9f, 0.2f);
        drawCube(-5.0f, 6.0f, -12.0f, 3.0f, 0.5f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f);
        drawCube(5.0f, 7.0f, -15.0f, 4.0f, 0.6f, 1.2f, 0.0f, 1.0f, 1.0f, 1.0f);
    }

    private void drawTree(float x, float z) {
        drawCube(x, 0.6f, z, 0.3f, 1.2f, 0.3f, 0.0f, 0.4f, 0.25f, 0.1f);
        drawCube(x, 1.5f, z, 1.2f, 1.0f, 1.2f, rotation * 0.2f, 0.1f, 0.5f, 0.1f);
    }

    private void drawRock(float x, float z) {
        drawCube(x, 0.2f, z, 0.6f, 0.4f, 0.5f, rotation * 0.1f, 0.5f, 0.5f, 0.5f);
    }

    private void drawCharacters() {
        drawCharacter(cameraX, cameraZ, 0.2f, 0.4f, 1.0f, walkPhase, (float) Math.toDegrees(yaw));
        for (int i = 0; i < npcBases.length; ++i) {
            float phase = npcTime * 2.0f + i * 1.7f;
            float x = npcBases[i][0] + (float) Math.sin(npcTime * 0.4f + i) * 1.2f;
            float z = npcBases[i][1] + (float) Math.cos(npcTime * 0.3f + i * 1.3f) * 1.2f;
            drawCharacter(x, z, npcColors[i][0], npcColors[i][1], npcColors[i][2], phase, rotation * 0.5f);
        }
    }

    private void drawCharacter(float x, float z, float r, float g, float b, float phase, float angle) {
        float bob = (float) Math.sin(phase * 2.0f) * 0.05f;
        float legSwing = (float) Math.sin(phase) * 0.4f;
        float armSwing = -legSwing;
        drawCube(x, 0.9f + bob, z, 0.6f, 0.8f, 0.4f, angle, r, g, b);
        drawCube(x, 1.5f + bob, z, 0.4f, 0.4f, 0.4f, angle, 1.0f, 0.8f, 0.6f);
        drawCube(x - 0.18f, 0.25f, z + legSwing * 0.2f, 0.2f, 0.5f, 0.2f, angle + legSwing, 0.2f, 0.2f, 0.3f);
        drawCube(x + 0.18f, 0.25f, z - legSwing * 0.2f, 0.2f, 0.5f, 0.2f, angle - legSwing, 0.2f, 0.2f, 0.3f);
        drawCube(x - 0.4f, 0.9f + bob, z - armSwing * 0.2f, 0.15f, 0.6f, 0.2f, angle + armSwing, r, g, b);
        drawCube(x + 0.4f, 0.9f + bob, z + armSwing * 0.2f, 0.15f, 0.6f, 0.2f, angle - armSwing, r, g, b);
    }

    private void drawCollectibles() {
        float[][] colors = {
                {1.0f, 0.2f, 0.2f},
                {0.2f, 1.0f, 0.2f},
                {0.2f, 0.4f, 1.0f},
                {1.0f, 1.0f, 0.2f},
                {1.0f, 0.2f, 1.0f},
        };
        for (int i = 0; i < cubePositions.length; ++i) {
            if (!collected[i]) {
                drawCube(
                        cubePositions[i][0], cubePositions[i][1], cubePositions[i][2],
                        0.6f, 0.6f, 0.6f, rotation,
                        colors[i][0], colors[i][1], colors[i][2]);
            }
        }
    }

    private void drawCube(
            float x, float y, float z,
            float sx, float sy, float sz,
            float angle,
            float r, float g, float b) {
        Matrix.setIdentityM(modelMatrix, 0);
        Matrix.translateM(modelMatrix, 0, x, y, z);
        Matrix.rotateM(modelMatrix, 0, angle, 0.0f, 1.0f, 0.0f);
        Matrix.scaleM(modelMatrix, 0, sx, sy, sz);
        Matrix.multiplyMM(mvpMatrix, 0, viewProjectionMatrix, 0, modelMatrix, 0);
        GLES20.glUniformMatrix4fv(mvpHandle, 1, false, mvpMatrix, 0);
        GLES20.glUniform3f(colorHandle, r, g, b);
        GLES20.glDrawElements(GLES20.GL_TRIANGLES, 36, GLES20.GL_UNSIGNED_SHORT, indexBuffer);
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
        indexBuffer = ByteBuffer.allocateDirect(indices.length * 2).order(ByteOrder.nativeOrder()).asShortBuffer();
        indexBuffer.put(indices);
        indexBuffer.position(0);
    }

    private void createSkyBuffer() {
        float[] skyPositions = {
                -1.0f, -1.0f,
                1.0f, -1.0f,
                -1.0f, 1.0f,
                1.0f, 1.0f,
        };
        skyBuffer = ByteBuffer.allocateDirect(skyPositions.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
        skyBuffer.put(skyPositions);
        skyBuffer.position(0);
    }

    private static int createProgram(String vertexSource, String fragmentSource) {
        int vertexShader = loadShader(GLES20.GL_VERTEX_SHADER, vertexSource);
        int fragmentShader = loadShader(GLES20.GL_FRAGMENT_SHADER, fragmentSource);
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
