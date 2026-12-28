package com.warzone.game;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.Arrays;

public final class GltfLoader {
    public static final class ModelData {
        public final float[] vertices;
        public final short[] indices;

        ModelData(float[] vertices, short[] indices) {
            this.vertices = vertices;
            this.indices = indices;
        }
    }

    private GltfLoader() {
    }

    public static ModelData load(File file) throws IOException {
        byte[] data = readAll(file);
        if (data.length < 20 || getInt(data, 0) != 0x46546C67) {
            throw new IOException("Not a GLB file");
        }

        int jsonLength = getInt(data, 12);
        int jsonType = getInt(data, 16);
        if (jsonType != 0x4E4F534A || 20 + jsonLength + 8 > data.length) {
            throw new IOException("Invalid GLB JSON chunk");
        }

        JSONObject gltf;
        try {
            gltf = new JSONObject(new String(data, 20, jsonLength, "UTF-8"));
        } catch (Exception error) {
            throw new IOException("Cannot parse GLB JSON", error);
        }

        int binHeader = 20 + jsonLength;
        int binLength = getInt(data, binHeader);
        int binType = getInt(data, binHeader + 4);
        if (binType != 0x004E4942 || binHeader + 8 + binLength > data.length) {
            throw new IOException("Invalid GLB binary chunk");
        }
        byte[] bin = Arrays.copyOfRange(data, binHeader + 8, binHeader + 8 + binLength);

        JSONObject primitive;
        try {
            primitive = gltf.getJSONArray("meshes").getJSONObject(0)
                    .getJSONArray("primitives").getJSONObject(0);
        } catch (Exception error) {
            throw new IOException("GLB has no mesh primitives", error);
        }

        int positionAccessor;
        int indicesAccessor;
        try {
            positionAccessor = primitive.getJSONObject("attributes").getInt("POSITION");
            indicesAccessor = primitive.getInt("indices");
        } catch (Exception error) {
            throw new IOException("GLB primitive has no position or indices", error);
        }
        float[] vertices = readFloatAccessor(gltf, bin, positionAccessor, 3);
        short[] indices = readIndexAccessor(gltf, bin, indicesAccessor);
        return new ModelData(vertices, indices);
    }

    private static float[] readFloatAccessor(JSONObject gltf, byte[] bin, int accessorIndex, int components) throws IOException {
        try {
            JSONObject accessor = gltf.getJSONArray("accessors").getJSONObject(accessorIndex);
            JSONObject view = gltf.getJSONArray("bufferViews").getJSONObject(accessor.getInt("bufferView"));
            if (accessor.getInt("componentType") != 5126) {
                throw new IOException("Only float accessors are supported");
            }
            int count = accessor.getInt("count");
            int offset = accessor.optInt("byteOffset", 0) + view.optInt("byteOffset", 0);
            int stride = view.optInt("byteStride", components * 4);
            if (stride <= 0) {
                stride = components * 4;
            }
            ByteBuffer buffer = ByteBuffer.wrap(bin).order(ByteOrder.LITTLE_ENDIAN);
            float[] result = new float[count * components];
            for (int i = 0; i < count; ++i) {
                int base = offset + i * stride;
                for (int j = 0; j < components; ++j) {
                    result[i * components + j] = buffer.getFloat(base + j * 4);
                }
            }
            return result;
        } catch (Exception error) {
            throw new IOException("Cannot read float accessor", error);
        }
    }

    private static short[] readIndexAccessor(JSONObject gltf, byte[] bin, int accessorIndex) throws IOException {
        try {
            JSONObject accessor = gltf.getJSONArray("accessors").getJSONObject(accessorIndex);
            JSONObject view = gltf.getJSONArray("bufferViews").getJSONObject(accessor.getInt("bufferView"));
            int componentType = accessor.getInt("componentType");
            int itemSize;
            if (componentType == 5123) {
                itemSize = 2;
            } else if (componentType == 5125) {
                itemSize = 4;
            } else {
                throw new IOException("Only unsigned short/int indices are supported");
            }
            int count = accessor.getInt("count");
            int offset = accessor.optInt("byteOffset", 0) + view.optInt("byteOffset", 0);
            int stride = view.optInt("byteStride", itemSize);
            if (stride <= 0) {
                stride = itemSize;
            }
            ByteBuffer buffer = ByteBuffer.wrap(bin).order(ByteOrder.LITTLE_ENDIAN);
            short[] result = new short[count];
            for (int i = 0; i < count; ++i) {
                int base = offset + i * stride;
                if (componentType == 5123) {
                    result[i] = buffer.getShort(base);
                } else {
                    result[i] = (short) buffer.getInt(base);
                }
            }
            return result;
        } catch (Exception error) {
            throw new IOException("Cannot read index accessor", error);
        }
    }

    private static byte[] readAll(File file) throws IOException {
        InputStream input = new FileInputStream(file);
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        int read;
        while ((read = input.read(buffer)) != -1) {
            output.write(buffer, 0, read);
        }
        input.close();
        return output.toByteArray();
    }

    private static int getInt(byte[] data, int offset) {
        return (data[offset] & 0xFF)
                | ((data[offset + 1] & 0xFF) << 8)
                | ((data[offset + 2] & 0xFF) << 16)
                | ((data[offset + 3] & 0xFF) << 24);
    }
}
